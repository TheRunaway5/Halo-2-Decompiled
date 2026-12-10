#pragma once
// Native TU1.5 campaign completion per-player difficulty recorder (193257).
// Loads player profile into a stack buffer via 192A41, compares existing max
// completed difficulty for level_index against ESI, and writes & saves via
// 192AC1 when the new difficulty is higher.
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_completion_record_difficulty {

struct ProfileProgressStackLayout {
    std::uint8_t pad0[0xec];
    std::int32_t level_difficulties[16];
};
static_assert(offsetof(ProfileProgressStackLayout, level_difficulties) == 0xecu);

struct campaign_completion_record_difficulty {
    enum class Access : unsigned {
        arg_slot_read,
        loaded_handle_check_read,
        arg_level_read,
        stored_difficulty_read,
        loaded_handle_push_read,
        stored_difficulty_write,
        arg_slot_push_read,
    };

    enum class Outcome : unsigned {
        invalid_difficulty_skipped,
        profile_unbound,
        already_completed_ge,
        recorded_new_difficulty,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t diff = port.prolog();
        if (!port.check_valid_diff(diff)) {
            port.leave_frame();
            return Outcome::invalid_difficulty_skipped;
        }
        const std::uint32_t slot = memory.load32(arg_slot_read, port.ebp() + 8u);
        port.call_load_profile(slot);
        const std::uint32_t hdl = memory.load32(loaded_handle_check_read, port.ebp() - 4u);
        if (!port.check_handle_valid_and_pop_ebx(hdl)) {
            port.leave_frame();
            return Outcome::profile_unbound;
        }
        const std::uint32_t level = memory.load32(arg_level_read, port.ebp() + 0xcu);
        const std::uint32_t slot_addr = port.compute_level_slot_addr(level);
        const std::uint32_t prev_diff = memory.load32(stored_difficulty_read, slot_addr);
        if (!port.is_higher_difficulty(prev_diff, diff)) {
            port.leave_frame();
            return Outcome::already_completed_ge;
        }
        const std::uint32_t hdl2 = memory.load32(loaded_handle_push_read, port.ebp() - 4u);
        port.push_handle(hdl2);
        memory.store32(stored_difficulty_write, slot_addr, diff);
        port.push_buf_addr();
        const std::uint32_t slot2 = memory.load32(arg_slot_push_read, port.ebp() + 8u);
        port.push_slot_and_save(slot2);
        port.leave_frame();
        return Outcome::recorded_new_difficulty;
    }
};

} // namespace halo2::native_campaign_completion_record_difficulty

#pragma once
// Native TU1.5 MCPX AC97/APU channel slot teardown (38F395).
// Acquires IRQL lock (0x383D70), inspects channel pointer slot [this + index*4],
// and if non-null stops the channel (0x38F1A6), frees it (0x387A9A), and clears
// the slot to 0. Releases IRQL lock (0x383D92) and returns via stdcall RET 4.
#include <cstdint>

namespace halo2::native_sound_channel_slot_teardown {

inline constexpr std::uint32_t irql_raise_target = 0x383d70u;
inline constexpr std::uint32_t channel_stop_target = 0x38f1a6u;
inline constexpr std::uint32_t channel_free_target = 0x387a9au;
inline constexpr std::uint32_t irql_lower_target = 0x383d92u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct sound_channel_slot_teardown {
    enum class Access : unsigned {
        lock_flag_read,
        lock_flag_write,
        index_arg_read,
        slot_ptr_read,
        slot_clear_read,
        slot_clear_write,
    };

    enum class Outcome : unsigned {
        slot_empty,
        slot_torn_down,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t table_this) {
        using enum Access;

        frame.prologue_begin();
        const std::uint32_t old_flag = memory.load32(lock_flag_read, frame.ebp_off(0xfffffffcu));
        memory.store32(lock_flag_write, frame.ebp_off(0xfffffffcu), frame.clear_lock_flag(old_flag));
        frame.save_regs_and_raise(table_this);

        const std::uint32_t idx = memory.load32(index_arg_read, frame.ebp_off(8u));
        const std::uint32_t slot_addr = frame.compute_slot_addr(table_this, idx);
        const std::uint32_t chan_ptr = memory.load32(slot_ptr_read, slot_addr);

        Outcome outcome = Outcome::slot_empty;
        if (frame.test_nonnull(chan_ptr)) {
            frame.call_stop_and_free(chan_ptr);
            const std::uint32_t cur_slot = memory.load32(slot_clear_read, slot_addr);
            memory.store32(slot_clear_write, slot_addr, frame.clear_slot_val(cur_slot));
            outcome = Outcome::slot_torn_down;
        }

        frame.call_irql_lower_and_finish();
        return outcome;
    }
};

} // namespace halo2::native_sound_channel_slot_teardown

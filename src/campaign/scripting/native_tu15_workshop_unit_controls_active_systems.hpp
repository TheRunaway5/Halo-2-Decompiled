#pragma once
// Native TU1.5 workshop unit controls active query builtin (2B2DA0).
// Reads bit 1 of controls->flags (+0x04) via 0x4F9B54, packs the boolean via
// the local stack slot, and publishes it to the script thread via 0x211DA0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_unit_controls_active {

inline constexpr std::uint32_t unit_controls_global = 0x4f9b54u;
inline constexpr std::uint32_t hs_return_target = 0x211da0u;
inline constexpr std::uint32_t active_flag_shift = 1u;
inline constexpr std::uint8_t active_flag_mask = 1u;

struct UnitControlsStateLayout {
    std::byte pad_00[0x04u];
    std::uint32_t flags; // +0x04
};
static_assert(offsetof(UnitControlsStateLayout, flags) == 0x04u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct workshop_unit_controls_active {
    enum class Access : unsigned {
        controls_ptr_read,
        flags_read,
        local_slot_zero,
        local_slot_byte,
        local_slot_read,
        thread_index_arg,
    };

    enum class Outcome : unsigned {
        inactive,
        active,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_local_slot();
        const std::uint32_t controls = memory.load32(controls_ptr_read, unit_controls_global);
        const std::uint32_t fl = memory.load32(
            flags_read, at(controls, offsetof(UnitControlsStateLayout, flags)));
        const std::uint8_t bit = frame.extract_active_bit(fl);
        memory.store32(local_slot_zero, frame.local_slot_addr(), 0u);
        memory.store8(local_slot_byte, frame.local_slot_addr(), bit);
        (void)memory.load32(local_slot_read, frame.local_slot_addr());
        (void)memory.load32(thread_index_arg, frame.thread_index_arg_addr());
        frame.call_hs_return_and_finish();
        return bit ? Outcome::active : Outcome::inactive;
    }
};

} // namespace halo2::native_workshop_unit_controls_active

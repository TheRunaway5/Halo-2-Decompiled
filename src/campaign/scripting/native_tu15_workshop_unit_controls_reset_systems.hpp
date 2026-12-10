#pragma once
// Native TU1.5 workshop unit controls reset script builtin (2B2D80).
// Zeroes controls->flags (+0x04) and controls->data (+0x08) via 0x4F9B54
// and publishes 0 to the script thread via 0x211DA0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_unit_controls_reset {

inline constexpr std::uint32_t unit_controls_global = 0x4f9b54u;
inline constexpr std::uint32_t hs_return_target = 0x211da0u;

struct UnitControlsStateLayout {
    std::byte pad_00[0x04u];
    std::uint32_t flags; // +0x04
    std::uint32_t data;  // +0x08
};
static_assert(offsetof(UnitControlsStateLayout, flags) == 0x04u);
static_assert(offsetof(UnitControlsStateLayout, data) == 0x08u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct workshop_unit_controls_reset {
    enum class Access : unsigned {
        controls_ptr_read,
        flags_zero_write,
        data_zero_write,
        thread_index_arg,
    };

    enum class Outcome : unsigned {
        reset_controls,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;
        const std::uint32_t controls = memory.load32(controls_ptr_read, unit_controls_global);
        const std::uint32_t zero = frame.zero_ecx();
        memory.store32(flags_zero_write, at(controls, offsetof(UnitControlsStateLayout, flags)), zero);
        memory.store32(data_zero_write, at(controls, offsetof(UnitControlsStateLayout, data)), zero);
        (void)memory.load32(thread_index_arg, frame.thread_index_arg_addr());
        frame.call_hs_return_and_finish();
        return Outcome::reset_controls;
    }
};

} // namespace halo2::native_workshop_unit_controls_reset

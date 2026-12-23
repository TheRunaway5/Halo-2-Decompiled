#pragma once
// Pure native logic for controller slot enumeration sequence (0x0019307A).
#include <cstdint>

namespace halo2::native_ui_script_startup_next_controller_slot {

inline constexpr std::uint32_t kNoSlot = 0xffffffffu;
inline constexpr std::uint32_t kSlot0 = 0u;
inline constexpr std::uint32_t kSlot1 = 1u;
inline constexpr std::uint32_t kSlot2 = 2u;

namespace ui_script_startup_next_controller_slot {

enum class Access : unsigned { unused };

enum class Outcome : unsigned {
    from_none_to_zero,
    from_zero_to_one,
    from_one_to_two,
    from_two_to_three,
    from_other_to_none,
};

template<class Memory, class Control>
Outcome run(Memory &, Control &control) {
    const std::uint32_t cur = control.current_slot();
    if (control.compare_is_none(cur)) {
        control.finish_zero();
        return Outcome::from_none_to_zero;
    }
    if (control.test_is_zero(cur)) {
        control.finish_one();
        return Outcome::from_zero_to_one;
    }
    if (control.compare_is_one(cur)) {
        control.finish_two();
        return Outcome::from_one_to_two;
    }
    const bool is_two = control.finish_two_or_none(cur);
    return is_two ? Outcome::from_two_to_three : Outcome::from_other_to_none;
}

} // namespace ui_script_startup_next_controller_slot
} // namespace halo2::native_ui_script_startup_next_controller_slot

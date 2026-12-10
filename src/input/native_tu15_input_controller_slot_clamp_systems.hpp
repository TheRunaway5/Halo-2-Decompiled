#pragma once
// Native TU1.5 input controller slot clamp (193ED6).
// Pure logic: maps controller slot 0..3 to itself and clamps any other value
// to fallback slot 4.
#include <cstdint>

namespace halo2::native_input_controller_slot_clamp {

inline constexpr std::uint32_t fallback_slot = 4u;
inline constexpr std::uint32_t slot_three = 3u;
inline constexpr std::uint32_t slot_two = 2u;

namespace input_controller_slot_clamp {

enum class Outcome : unsigned {
    slot_0,
    slot_1,
    slot_2,
    slot_3,
    slot_fallback,
};

template<class Frame>
Outcome run(Frame &frame) {
    if (frame.sub_zero_is_zero()) {
        frame.finish_slot_0();
        return Outcome::slot_0;
    }
    if (frame.dec_is_zero(0x193edbu)) {
        frame.finish_slot_1();
        return Outcome::slot_1;
    }
    if (frame.dec_is_zero(0x193edeu)) {
        frame.finish_slot_2(slot_two);
        return Outcome::slot_2;
    }
    if (frame.dec_is_zero(0x193ee1u)) {
        frame.finish_slot_3(slot_three);
        return Outcome::slot_3;
    }
    frame.finish_fallback(fallback_slot);
    return Outcome::slot_fallback;
}

} // namespace input_controller_slot_clamp
} // namespace halo2::native_input_controller_slot_clamp

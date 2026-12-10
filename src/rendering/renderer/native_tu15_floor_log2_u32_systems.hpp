#pragma once
// Native TU1.5 integer floor(log2(x)) helper (140E80).
// Returns 0 for x <= 1; otherwise shifts x right until 1 and returns the
// number of shifts (floor(log2(x))).
#include <cstdint>

namespace halo2::native_floor_log2_u32 {

struct floor_log2_u32 {
    enum class Access : unsigned {
        none,
    };

    enum class Outcome : unsigned {
        zero_input,
        one_input,
        shifted_log2,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &, Frame &frame) {
        frame.zero_eax();
        if (frame.is_input_zero()) {
            frame.finish();
            return Outcome::zero_input;
        }
        if (frame.is_input_one()) {
            frame.finish();
            return Outcome::one_input;
        }
        while (!frame.shift_step_reached_one()) {
        }
        frame.finish();
        return Outcome::shifted_log2;
    }
};

} // namespace halo2::native_floor_log2_u32

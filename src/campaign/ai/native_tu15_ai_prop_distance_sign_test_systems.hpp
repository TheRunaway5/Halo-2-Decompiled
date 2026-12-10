#pragma once
// Native game logic for AI prop distance sign test, 2753C0.
// Reads a float from [arg3 + 8] and compares it via ordered scalar comparison
// against the threshold constant at 0x46A0E8. Returns EAX = 1 when the test
// passes (!PF after TEST AH, 0x44) and AX = 0xFFFF otherwise.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_distance_sign_test {

inline constexpr std::uint32_t threshold_global = 0x46a0e8u;
inline constexpr std::uint32_t sahf_parity_mask = 0x44u;
inline constexpr std::uint32_t result_positive = 1u;
inline constexpr std::uint32_t result_negative_word = 0xffffffffu;

struct PropMetricInput {
    std::uint32_t pad_00[2];
    std::uint32_t distance_bits;
};
static_assert(offsetof(PropMetricInput, distance_bits) == 0x08u);

namespace ai_prop_distance_sign_test {

enum class Access : unsigned {
    arg_input_ptr_read,
    input_distance_read,
    threshold_read,
};

enum class Outcome : unsigned {
    positive,
    negative,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    const std::uint32_t input_ptr = memory.load32(Access::arg_input_ptr_read, frame.arg_input_ptr_address());
    (void)memory.load32(Access::input_distance_read, input_ptr + offsetof(PropMetricInput, distance_bits));
    frame.set_negative_sentinel(result_negative_word);
    const std::uint32_t threshold_bits = memory.load32(Access::threshold_read, threshold_global);
    if (!frame.compare_and_test_parity(threshold_bits, sahf_parity_mask)) {
        frame.finish_positive(result_positive);
        return Outcome::positive;
    }
    frame.finish_negative();
    return Outcome::negative;
}

} // namespace ai_prop_distance_sign_test
} // namespace halo2::native_ai_prop_distance_sign_test

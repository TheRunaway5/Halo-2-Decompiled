#pragma once
// Pure native logic for CTF activation constant-true predicate (0x000A6780).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_always_true {

struct CtfActivationPredicateResult {
    std::uint8_t allowed;
    std::uint8_t reserved[3];
};
static_assert(offsetof(CtfActivationPredicateResult, allowed) == 0x0u);
static_assert(sizeof(CtfActivationPredicateResult) == 0x4u);

namespace ctf_activation_always_true {

enum class Outcome : unsigned { returned_true };

template<class Control>
Outcome run(Control &control) {
    CtfActivationPredicateResult result{1u, {0u, 0u, 0u}};
    control.set_result_byte(result.allowed);
    control.finish();
    return Outcome::returned_true;
}

} // namespace ctf_activation_always_true
} // namespace halo2::native_ctf_activation_always_true

#pragma once
// Native TU1.5 profile binding vtable invoke tail-jump thunk (33CE8D).
// Directly tail-jumps to 33C971 without modifying the stack or registers.
#include <cstdint>

namespace halo2::native_profile_binding_vtable_invoke_thunk {

struct profile_binding_vtable_invoke_thunk {
    static constexpr std::uint32_t invoke_target = 0x33c971u;

    enum class Outcome : unsigned {
        tail_jumped,
    };

    template<class Port>
    static Outcome run(Port &port) {
        port.tail_jump_invoke(invoke_target);
        return Outcome::tail_jumped;
    }
};
} // namespace halo2::native_profile_binding_vtable_invoke_thunk

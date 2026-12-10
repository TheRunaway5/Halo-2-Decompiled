#pragma once
// Native TU1.5 receiver request no-op stub (8FDB0).
// Empty stdcall stub taking 2 dwords (RET 8).
#include <cstdint>

namespace halo2::native_receiver_noop_stub {

inline constexpr std::uint32_t stack_cleanup_bytes = 8u;

struct receiver_noop_stub {
    enum class Outcome : unsigned {
        returned,
    };

    template<class Frame>
    static Outcome run(Frame &frame) {
        frame.return_stub(stack_cleanup_bytes);
        return Outcome::returned;
    }
};

} // namespace halo2::native_receiver_noop_stub

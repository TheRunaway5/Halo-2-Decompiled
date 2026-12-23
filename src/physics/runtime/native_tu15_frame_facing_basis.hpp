#pragma once
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_frame_facing_basis {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;

// CDF30 has already pushed CE079. Only its LiveSupport child routes
// through the World. AI has a different direct child and x87 contract.
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*enter)(const void *, State &);
};

inline bool invoke(State &state, Word target, Word site) {
    const auto *provider = Provider::current;
    return site == 0xce074 && target == 0x144bf0 && provider &&
           provider->enter(provider->context, state);
}
} // namespace halo2::native_frame_facing_basis

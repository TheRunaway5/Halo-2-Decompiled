#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_frame_body_rotation {
using State=physics_world_runtime_detail::WorldState;
using Word=std::uint32_t;
using Registers=std::array<Word,8>;
using Flags=physics_contact_runtime_detail::Flags;

// 1D927E. The placement owner still has the current registers locally.
// Do not publish an intermediate ABI or change its stack on a refusal.
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *,State &,Word *,Registers &,Flags &);
};
inline bool convert(State &s,Word *pc,Registers &registers,Flags &flags) {
    const auto *owner=Provider::current;
    return owner && pc && owner->invoke(owner->context,s,pc,registers,flags);
}
} // namespace halo2::native_frame_body_rotation

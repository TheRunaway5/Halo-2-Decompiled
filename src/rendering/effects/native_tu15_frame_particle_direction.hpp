#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_frame_particle_direction {
using Word=std::uint32_t;
using State=physics_world_runtime_detail::WorldState;
using Registers=std::array<Word,8>;
using Flags=physics_contact_runtime_detail::Flags;

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *,State &,Word *,Registers &,Flags &,Word,Word);
};

// The two sites in 252100 both pass the three-word local by reference.
// The outer effect adapter can own this logic inline inside 176A40.
template<class Frame>
bool normalize(Frame &frame,Word pc,Word next) {
    const auto *owner=Provider::current;
    return owner && !frame.trace && frame.cursor &&
           owner->invoke(owner->context,frame.s,frame.cursor,frame.gp,frame.flags,pc,next);
}
} // namespace halo2::native_frame_particle_direction

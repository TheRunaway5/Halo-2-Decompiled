#pragma once

#include "physics/runtime/native_tu15_frame_tick.hpp"

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_display_cache {
using State = physics_world_runtime_detail::WorldState;
using Owner = native_frame_tick::Owner;

// The render and command executors own separate memory banks. The entry
// owner grants access only for its synchronous 12F110 call. Replay and
// standalone callers continue through the original child adapters.
struct Services {
    inline static thread_local const Services* current{};
    Owner owner;
    bool (*cleanup)(const Owner&, State&);
    bool (*pressure)(const Owner&, State&);
    const SourcePhysicsContactRuntimeServices* runtime{};
};
} // namespace halo2::native_display_cache

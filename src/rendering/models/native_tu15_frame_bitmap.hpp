#pragma once

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_bitmap {
using State = physics_world_runtime_detail::WorldState;

// Only a live, unobserved world can bind the direct 171A0A resource check.
// Diagnostics, replay, other images and callback-dependent resources keep
// their original caller and child.
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*run)(const void *, State &);
    static bool peek(State &s) { return current && current->run(current->context, s); }
};
} // namespace halo2::native_frame_bitmap

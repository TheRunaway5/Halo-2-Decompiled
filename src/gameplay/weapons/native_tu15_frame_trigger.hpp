#pragma once

#include <cstdint>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_trigger {
using Word=std::uint32_t;
using State=physics_world_runtime_detail::WorldState;

// Only the live TU1.5 owner supplies this direct call. An observed call,
// an imported invocation or a replay retains its complete child boundary.
struct Provider {
    inline static thread_local const Provider* current{};
    const void* context;
    bool (*run)(const void*,State&,Word);
    static bool release(State& state,Word resume) {
        return current && current->run(current->context,state,resume);
    }
};
}

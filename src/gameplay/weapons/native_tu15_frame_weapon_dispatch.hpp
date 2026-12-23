#pragma once
#include "halo2/physics_world_runtime.hpp"

namespace halo2::native_frame_weapon {
using Word = std::uint32_t;
using Memory = SourcePhysicsContactMemory;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Services = SourcePhysicsWorldRuntimeServices;
using Observer = SourcePhysicsContactRecordObserver;

// An accepted segment ends at an original return or a real service. Never
// retain a pointer to the weapon, stack or effect datum across that service.
enum class Segment { location, object, dispatch, refresh, restarted, refreshed, created, zoom, sounded };
enum class Next { declined, done, refresh, restart, create, sound };

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    Next (*execute)(const void *, Segment, Memory &, Abi &, const Observer &, const Services &);
};
inline Next request(Segment segment, Memory &memory, Abi &abi, const Observer &observer, const Services &services) {
    const auto *provider = Provider::current;
    return provider ? provider->execute(provider->context, segment, memory, abi, observer, services) : Next::declined;
}
} // namespace halo2::native_frame_weapon

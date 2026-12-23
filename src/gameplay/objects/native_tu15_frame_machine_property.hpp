#pragma once

#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_machine_property {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
inline constexpr Word target = 0x11e490u;

// The machine and device callbacks share the 10DE95 call site. Only
// 11E490 has this exact register, stack and 1DB800 child contract.
struct Arguments {
    Word object, name, value, active;
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Arguments);
};

template<class Caller> bool try_query(Caller &s, Arguments args) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        const auto *p = Provider::current;
        return p && p->invoke(p->context, s, args);
    }
    return false;
}
} // namespace halo2::native_frame_machine_property

#pragma once

#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_body_query {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
inline constexpr Word seat = 0x15834d, vehicle = 0xfa436, weapon = 0x1070ab, placement = 0xb99d3, effect = 0x17a45c;
struct Request { Word site, handle, mask; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Request);
};

// CALL has stored the return word by this point. A refusal leaves the
// complete child entry for the original caller-owned dispatch.
template<Word Site, class Caller>
bool after_call(Caller &s, Word handle, Word mask, bool tracing = false) {
    static_assert(Site == seat || Site == vehicle || Site == weapon || Site == placement || Site == effect);
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        const auto *p = Provider::current;
        if (p && !tracing) return p->invoke(p->context, s, {Site, handle, mask});
    }
    return false;
}

template<Word Site, class Port, class Route>
void call(Port &port, Route &route, Word handle, Word mask) {
    static_assert(Site == seat || Site == vehicle);
    port.call(Site, Site + 5, 0xbcdf0u, [&](auto &s) {
        if (!after_call<Site>(s, handle, mask, port.trace != nullptr))
            route(s, 0xbcdf0u, Site);
    });
}
} // namespace halo2::native_frame_body_query

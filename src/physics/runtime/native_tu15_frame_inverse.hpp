#pragma once
#include "physics/runtime/native_tu15_frame_object_updates.hpp"

namespace halo2::native_frame_inverse {
using State = native_frame_object_updates::State;
using Registers = native_frame_object_updates::Registers;
using Word = std::uint32_t;
inline constexpr Word component = 0x1dc362, target = 0x1e13ed, node = 0x1e1411;

struct Request { Word site, source, output; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, const Registers &, Word *, Request);
};

// The two 1E1390 sources are independent. In particular 145560 has
// written a product and returned new registers before the node lookup.
template<Word Site, class Port, class Route>
void call(Port &port, Route &route, Word source, Word output) {
    static_assert(Site == component || Site == target || Site == node);
    port.at(Site);
    if constexpr (std::is_convertible_v<decltype(&port.s), State *>) {
        const auto *p = Provider::current;
        if (p && !port.trace && p->invoke(p->context, port.s, port.gp, port.cursor, {Site, source, output})) {
            port.gp = port.s.gp;
            port.flags = port.s.flags;
            return;
        }
    }
    port.gp[0] = output;
    port.gp[1] = source;
    native_frame_object_updates::saved(port, Site, Site + 5u);
    port.enter(0x144090u, [&](auto &s) { route(s, 0x144090u, Site); });
}
} // namespace halo2::native_frame_inverse

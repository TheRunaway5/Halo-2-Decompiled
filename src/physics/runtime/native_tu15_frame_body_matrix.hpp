#pragma once

#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_body_matrix {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
inline constexpr Word marker = 0x1dc638, row = 0x1dc39b, target = 0x1d8b90;

struct Arguments {
    Word site, index, model, matrix;
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Word *, Arguments);
};

// Keep the caller's PUSH, observer and child boundary. On refusal the
// original owner receives the state after that same PUSH, exactly once.
template<Word Site, class Port, class Route>
void call(Port &frame, Route &route) {
    static_assert(Site == marker || Site == row);
    frame.call(Site, Site + 5u, target, [&](auto &s) {
        if constexpr (std::is_convertible_v<decltype(&s), State *>) {
            const auto *p = Provider::current;
            if (p && !frame.trace && p->invoke(p->context, s, frame.cursor, {Site, s.gp[0], s.gp[1], s.gp[6]}))
                return;
        }
        route(s, target, Site);
    });
}
} // namespace halo2::native_frame_body_matrix

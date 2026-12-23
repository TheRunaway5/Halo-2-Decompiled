#pragma once
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_hud_reserve {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
inline constexpr Word site = 0x10573d, target = 0x1059c0, resume = 0x105742;

struct Arguments { Word index, handle; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Word *, Arguments);
};

template<class Port, class Dispatch>
void query(Port &frame, Dispatch &dispatch) {
    // MOV [ESI+2A],DX occurs between PUSH ECX and CALL. Check the
    // arguments after both that store and the genuine return word.
    frame.call(site, resume, target, [&](auto &s) {
        if constexpr (std::is_convertible_v<decltype(&s), State *>) {
            const auto *p = Provider::current;
            if (p && !frame.trace && p->invoke(p->context, s, frame.cursor, {s.gp[0], s.gp[1]})) return;
        }
        dispatch(s, target, site, false);
    });
}
} // namespace halo2::native_frame_hud_reserve

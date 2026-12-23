#pragma once

#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_wake {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
inline constexpr Word component = 0x1d7003u, pose = 0xc8bffu, target = 0xbda50u;

struct Input {
    Word site, handle;
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Word *, Input);
};

// Both owners have published the original CALL store. EAX remains the
// object argument even if a write observer changed the caller's source.
template<class Caller>
bool complete(Caller &s, Word *cursor, Word site) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        if (const auto *p = Provider::current)
            return p->invoke(p->context, s, cursor, {site, s.gp[0]});
    }
    return false;
}
} // namespace halo2::native_frame_wake

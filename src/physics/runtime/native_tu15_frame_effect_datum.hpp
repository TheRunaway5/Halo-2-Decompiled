#pragma once

#include <cstdint>
#include <optional>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_effect_datum {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
struct Request { Word site, pool; };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    std::optional<Word> (*invoke)(const void *, State &, Request);
};

// The caller has performed the real CALL push and published its registers.
// A rejected offer continues at that boundary, without another stack write.
template<class Caller, class Dispatch>
Word allocate(Caller &s, Request request, Dispatch &dispatch, bool traced) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        if (const auto *p = Provider::current; p && !traced)
            if (auto handle = p->invoke(p->context, s, request)) return *handle;
    }
    dispatch(s, 0x16e6a0u, request.site);
    return s.gp[0];
}
} // namespace halo2::native_frame_effect_datum

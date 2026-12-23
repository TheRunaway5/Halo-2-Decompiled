#pragma once

#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_fixed_queries {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Word *, Word site, Word target);
};

// Called inside the caller's child boundary, after the actual slot lookup
// and CALL store. A refusal continues with the same target and stack.
template<class Caller>
bool complete(Caller &s, Word *cursor, Word site, Word target) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        const auto *p = Provider::current;
        return p && p->invoke(p->context, s, cursor, site, target);
    }
    return false;
}
} // namespace halo2::native_frame_fixed_queries

#pragma once

#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_motion_vector {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;

// The caller has just reloaded the live motion and its virtual table.
// Both the argument and the return address still belong to the caller.
struct Request {
    Word site, stack, motion, table, vector;
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, const Word *, const Request &);
    bool (*center)(const void *, State &, const Word *, Word vector, Word quaternion);
    bool (*angle)(const void *, State &, const Word *, Word magnitude);
};

template<class Caller>
bool measure(Caller &state, const Word *cursor, Word magnitude) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        const auto *p = Provider::current;
        return p && p->angle && p->angle(p->context,state,cursor,magnitude);
    }
    return false;
}

template<class Caller>
bool rotate(Caller &state, const Word *cursor, Word vector, Word quaternion) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        const auto *p = Provider::current;
        return p && p->center && p->center(p->context,state,cursor,vector,quaternion);
    }
    return false;
}

template<class Caller>
bool complete(Caller &state, const Word *cursor, const Request &request) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        const auto *p = Provider::current;
        return p && p->invoke(p->context,state,cursor,request);
    }
    return false;
}
} // namespace halo2::native_frame_motion_vector

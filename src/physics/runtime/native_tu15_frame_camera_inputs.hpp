#pragma once
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail {
struct WorldState;
}

namespace halo2::native_frame_camera_inputs {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
enum class Operation { basis, inverse };
struct Request {
    Operation op;
    Word source, output;
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*deliver)(const void *, State &, Word *, Request);
};

template <class Caller> bool prepare(Caller &state, Word *cursor, Request request) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        const auto *p = Provider::current;
        return p && p->deliver(p->context, state, cursor, request);
    }
    return false;
}
} // namespace halo2::native_frame_camera_inputs

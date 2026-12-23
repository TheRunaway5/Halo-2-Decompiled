#pragma once
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_light_model {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *,State &,Word *,Word,Word);
};

// Only 118222 supplies the selected light owner. The CALL and its stack
// word already exist. A refusal continues with the original dispatch.
template<class Caller>
bool complete(Caller &s,Word *pc,Word handle,Word object) {
    if constexpr (std::is_convertible_v<Caller *,State *>) {
        const auto *p=Provider::current;
        return p && p->invoke(p->context,s,pc,handle,object);
    }
    return false;
}
} // namespace halo2::native_frame_light_model

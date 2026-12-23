#pragma once
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }
namespace halo2::native_frame_item_detach {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*try_detach)(const void *, State &, Word *, Word);
};

// 1D9F37 has pushed the return address. The item is the live ECX value.
// Refusals leave the complete register packet with its original owner.
template<class Caller>
bool complete(Caller &s, Word *cursor, Word item) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        const auto *p = Provider::current;
        return p && p->try_detach(p->context, s, cursor, item);
    }
    return false;
}
} // namespace halo2::native_frame_item_detach

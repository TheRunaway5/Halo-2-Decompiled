#pragma once
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_contact_material {
using State = physics_world_runtime_detail::WorldState;
using Word = std::uint32_t;
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Word *);
};

// Enter after the real CALL store. A declined transfer still has the exact
// return address, registers and flags for ordinary required dispatch.
template<class Caller>
bool complete(Caller &s, Word *cursor, Word site, Word target) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        const auto *p = Provider::current;
        return p && site == 0x18557eu && target == 0x1f66d0u && p->invoke(p->context, s, cursor);
    }
    return false;
}
} // namespace halo2::native_frame_contact_material

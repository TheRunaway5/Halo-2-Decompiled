#pragma once
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_frame_contact_key {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Word *);
};

// The checked World also accepts disc PCs and phantom observation maps.
// Only its selected TU1.5 entry owns this direct 22DF44 call.
template<class Frame>
bool apply(Frame &frame) {
    if constexpr (requires { frame.s.selected_observation_pcs; }) {
        const auto *p = Provider::current;
        return p && frame.s.selected_observation_pcs && !frame.remapped && frame.child &&
               frame.first == 0x22def0 && frame.last == 0x22dff9 && frame.delta == 0x4900 &&
               p->invoke(p->context, frame.s, frame.cursor);
    }
    return false;
}
} // namespace halo2::native_frame_contact_key

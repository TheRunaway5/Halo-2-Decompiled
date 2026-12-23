#pragma once
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_record_step {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;

// Only 1D3FB6 uses this handoff. The argument registers and the saved
// return address are already published when the World checks the call.
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*step)(const void *, State &, Word *);
};

template<class S> bool advance(S &s, Word *cursor) {
    if constexpr (std::is_convertible_v<S *, State *>) {
        const auto *p = Provider::current;
        return p && p->step(p->context, s, cursor);
    }
    return false;
}

using Entry = void (*)(State &);
void enter(State &);
} // namespace halo2::native_frame_record_step

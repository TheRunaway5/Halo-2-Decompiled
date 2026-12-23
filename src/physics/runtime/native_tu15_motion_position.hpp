#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <type_traits>

namespace halo2::native_motion_position {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
struct Position {
    Word point, basis, destination;
};
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Word *, Position);
};

// 323B5C already published the full child state and returned all registers.
// Keep that result until either this call commits or the usual PUSHes start.
template<class Frame>
bool transform(Frame &frame, Position position) {
    if constexpr (std::is_base_of_v<State, std::remove_cvref_t<decltype(frame.s)>>) {
        const auto *provider = Provider::current;
        if (provider && !frame.trace && frame.cursor &&
            provider->invoke(provider->context, frame.s, frame.cursor, position)) {
            frame.gp = frame.s.gp;
            frame.flags = frame.s.flags;
            return true;
        }
    }
    return false;
}
} // namespace halo2::native_motion_position

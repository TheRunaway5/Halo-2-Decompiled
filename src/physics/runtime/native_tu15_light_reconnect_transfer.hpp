#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <array>
#include <cstdint>
#include <type_traits>

namespace halo2::native_light_reconnect_transfer {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Flags = physics_contact_runtime_detail::Flags;
using Registers = std::array<Word, 8>;

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*call)(const void *, State &, Word *, const Registers &, const Flags &, Word);
};

// C5250 may have changed the node's light, its services, or the stack.
// The C100C value must come from the real reload immediately before this
// invocation. The provider acquires permission anew for each individual pair.
template<bool Published = false, class Frame>
bool reconnect(Frame &frame, Word light) {
    if constexpr (std::is_base_of_v<State, std::remove_cvref_t<decltype(frame.s)>>) {
        const auto *binding = Provider::current;
        if (!binding || frame.trace || frame.s.observe) return false;
        auto *cursor = frame.cursor;
        if constexpr (Published) {
            // The literal LiveSupport owner publishes registers in place.
            // It has no frame-local cursor. Reacquire the one that actually
            // delivered C100C, including any policy change during C5250.
            const auto *live = frame.s.live_instruction_cursor();
            if (!live || !frame.s.literal_service_sites || !frame.s.has_literal_service_sites(*live) ||
                (live->first_trace && *live->first_trace) || (live->second_trace && *live->second_trace))
                return false;
            cursor = live->position;
        }
        if (cursor) return binding->call(binding->context, frame.s, cursor, frame.gp, frame.flags, light);
    }
    return false;
}
} // namespace halo2::native_light_reconnect_transfer

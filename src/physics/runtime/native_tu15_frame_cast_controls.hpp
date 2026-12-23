#pragma once
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_frame_cast_controls {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using Registers = std::array<Word, 8>;
using Flags = physics_contact_runtime_detail::Flags;
enum class Phase { mask, restore };

struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Word *, Registers &, Flags &, Phase);
};

// The pre-cast and post-cast sites have different stack contents. Never
// retain a lease or an input across the intervening 315190 broadphase.
template<class Frame>
bool apply(Frame &frame, Phase phase) {
    const auto *p = Provider::current;
    return p && !frame.trace && frame.cursor &&
           p->invoke(p->context, frame.s, frame.cursor, frame.gp, frame.flags, phase);
}
} // namespace halo2::native_frame_cast_controls

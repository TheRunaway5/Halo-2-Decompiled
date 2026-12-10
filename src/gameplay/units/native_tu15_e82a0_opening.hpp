#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_e82a0_opening {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t continuation = 0xe82bcu;
struct Resume { std::uint32_t site; };

class Opening {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t site) {
        if (provider_returned && !quiet())
            throw Resume{site};
        provider_returned = false;
        if (position)
            *position = site;
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state, site, value);
        provider_returned = true;
    }

public:
    explicit Opening(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t run() {
        at(0xe82a0u);
        gp[esp] = state.flags.minus(gp[esp], 0xc8u, 4);
        push(0xe82a6u, gp[ebx]);
        push(0xe82a7u, gp[ebp]);
        push(0xe82a8u, gp[esi]);
        push(0xe82a9u, gp[edi]);

        // Save the object datum across construction of the two outgoing addresses.
        at(0xe82aau);
        gp[edi] = gp[eax];
        at(0xe82acu);
        gp[eax] = gp[esp] + 0x54u;
        push(0xe82b0u, gp[eax]);
        at(0xe82b1u);
        gp[ecx] = gp[esp] + 0x54u;
        push(0xe82b5u, gp[ecx]);
        at(0xe82b6u);
        gp[ecx] = gp[esp] + 0x4cu;
        at(0xe82bau);
        gp[eax] = gp[edi];
        return continuation;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_OPENING");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Opening opening(state);
    if (!opening.quiet())
        return 0;
    try {
        return opening.run();
    } catch (Resume next) {
        return next.site;
    }
}

template<class Invoke>
bool invoke_transform(WorldState &state, Invoke&& invoke) {
    static const bool reference = [] {
        const auto* value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_OPENING_TRANSFORM");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;
    state.instruction_literal(0xe82bcu);
    native_two_bone_solve::push_word(state, 0xe82bcu, 0xe82c1u);
    invoke();
    return true;
}
} // namespace halo2::native_e82a0_opening

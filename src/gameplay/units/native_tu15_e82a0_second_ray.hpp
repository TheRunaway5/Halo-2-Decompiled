#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_e82a0_second_ray {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;

inline bool enabled(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_SECOND_RAY");
        return value && *value;
    }();
    return !reference && state.image == SourcePhysicsContactImage::TitleUpdate15 && !state.active_mmx;
}

struct Resume { std::uint32_t site; };

class RayArguments {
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
    explicit RayArguments(WorldState &s) : state(s) {}

    bool quiet() const {
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t run() {
        // The source takes these addresses as the argument stack grows.
        at(0xe84cau);
        gp[ecx] = gp[esp] + 0x7cu;
        push(0xe84ceu, gp[ecx]);
        push(0xe84cfu, 0xffffffffu);
        push(0xe84d1u, 0xffffffffu);
        at(0xe84d3u);
        gp[edx] = gp[esp] + 0x28u;
        push(0xe84d7u, gp[edx]);
        at(0xe84d8u);
        gp[eax] = gp[esp] + 0x44u;
        push(0xe84dcu, gp[eax]);
        push(0xe84ddu, 0x4808c2du);
        return 0xe84e2u;
    }
};

inline std::uint32_t arguments(WorldState &state) {
    if (!enabled(state))
        return 0;
    RayArguments ray(state);
    if (!ray.quiet())
        return 0;
    try {
        return ray.run();
    } catch (Resume next) {
        return next.site;
    }
}

template<class Cast>
std::uint32_t cast_second_ray(WorldState &state, Cast cast) {
    if (!enabled(state))
        return 0;

    state.instruction_literal(0xe84e2u);
    native_two_bone_solve::push_word(state, 0xe84e2u, 0xe84e7u);
    cast();
    state.instruction_literal(0xe84e7u);
    state.flags.logic(state.reg(0, 1, 0), 1);
    state.instruction_literal(0xe84e9u);
    return state.flags.zf ? 0xe85dbu : 0xe84efu;
}
} // namespace halo2::native_e82a0_second_ray

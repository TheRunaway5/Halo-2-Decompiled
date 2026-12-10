#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_followup_ray_arguments {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;

constexpr std::uint32_t continuation = 0xdf31fu;
struct Resume { std::uint32_t site; };

class FollowupRayArguments {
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
    explicit FollowupRayArguments(WorldState &s) : state(s) {}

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
        at(0xdf304u);
        gp[ecx] = gp[esp] + 0xb0u;
        push(0xdf30bu, gp[ecx]);
        push(0xdf30cu, 0xffffffffu);
        push(0xdf30eu, 0xffffffffu);
        at(0xdf310u);
        gp[edx] = gp[esp] + 0x70u;
        push(0xdf314u, gp[edx]);
        at(0xdf315u);
        gp[eax] = gp[esp] + 0x64u;
        push(0xdf319u, gp[eax]);
        push(0xdf31au, 0x4808c2du);
        return continuation;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_FOLLOWUP_RAY_ARGUMENTS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    FollowupRayArguments arguments(state);
    if (!arguments.quiet())
        return 0;
    try {
        return arguments.run();
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_followup_ray_arguments

#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_contact_arguments {
using physics_world_runtime_detail::WorldState;
constexpr std::uint32_t continuation = 0xdf05cu;

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_CONTACT_ARGUMENTS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    const auto *cursor = state.live_instruction_cursor();
    auto *position = cursor ? cursor->position : nullptr;
    const auto quiet = [&] {
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    };
    if (!quiet())
        return 0;
    const auto at = [&](std::uint32_t site) {
        if (position)
            *position = site;
    };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state, site, value);
    };
    const auto read = [&](std::uint32_t site, std::uint32_t address) {
        at(site);
        return physics_step_detail::r(state.memory, address);
    };
    auto &gp = state.gp;
    at(0xdf03du);
    gp[2] = gp[4] + 0x14u;
    push(0xdf041u, gp[2]);
    if (!quiet())
        return 0xdf042u;
    gp[2] = read(0xdf042u, gp[4] + 0x28u);
    if (!quiet())
        return 0xdf046u;
    at(0xdf046u);
    gp[0] = gp[4] + 0x30u;
    push(0xdf04au, gp[0]);
    if (!quiet())
        return 0xdf04bu;
    gp[0] = read(0xdf04bu, gp[3] + 0xb4u);
    if (!quiet())
        return 0xdf051u;
    at(0xdf051u);
    gp[1] = gp[4] + 0x5cu;
    push(0xdf055u, gp[1]);
    if (!quiet())
        return 0xdf056u;
    gp[1] = read(0xdf056u, gp[2] + 0xb4u);
    return continuation;
}
} // namespace halo2::native_deae0_contact_arguments

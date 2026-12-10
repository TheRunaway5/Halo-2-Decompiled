#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_attachment_source {
using physics_world_runtime_detail::WorldState;
constexpr std::uint32_t continuation = 0xded79u;

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_ATTACHMENT_SOURCE");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    auto &gp = state.gp;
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
    const auto at = [&](std::uint32_t pc) {
        if (position)
            *position = pc;
    };
    const auto read = [&](std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return physics_step_detail::r(state.memory, address);
    };

    gp[1] = read(0xded37u, gp[3] + 0x148u);
    if (!quiet())
        return 0xded3du;
    at(0xded3du);
    state.flags.logic(state.reg(1, 1, 0) & 1u, 1);
    at(0xded40u);
    if (!state.flags.zf)
        return continuation;

    gp[2] = read(0xded42u, gp[3] + 0x134u);
    if (!quiet())
        return 0xded48u;
    at(0xded48u);
    gp[2] = state.flags.right(gp[2], 23u, 4, false);
    at(0xded4bu);
    state.set(2, state.flags.logic(state.reg(2, 1, 0) & 1u, 1), 1, 0);
    at(0xded4eu);
    physics_step_detail::w(state.memory, state.observe, 0xded4eu, gp[4] + 0x13u, 1, state.reg(2, 1, 0));
    if (!quiet())
        return 0xded52u;
    at(0xded52u);
    if (state.flags.zf)
        return continuation;

    gp[0] = read(0xded54u, gp[6] + 0x28cu);
    if (!quiet())
        return 0xded5au;
    at(0xded5au);
    state.flags.logic(gp[0], 4);
    at(0xded5cu);
    if (state.flags.zf) {
        gp[0] = read(0xded69u, gp[6] + 0x298u);
        if (!quiet())
            return 0xded6fu;
        at(0xded6fu);
        gp[0] = state.flags.plus(gp[0], 0x30u, 4);
    } else {
        gp[0] = read(0xded5eu, gp[6] + 0x290u);
        if (!quiet())
            return 0xded64u;
        at(0xded64u);
        gp[0] = state.flags.plus(gp[0], 0x20u, 4);
        at(0xded67u);
    }
    at(0xded72u);
    physics_step_detail::w(state.memory, state.observe, 0xded72u, gp[4] + 0x9cu, 4, gp[0]);
    return continuation;
}
} // namespace halo2::native_deae0_attachment_source

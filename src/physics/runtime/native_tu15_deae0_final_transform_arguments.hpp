#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_final_transform_arguments {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t call_site = 0xdf589u;
constexpr std::uint32_t continuation = 0xdf58eu;

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_FINAL_TRANSFORM_ARGUMENTS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;

    const auto *cursor = state.live_instruction_cursor();
    auto *position = cursor ? cursor->position : nullptr;
    const auto quiet = [&] {
        if (state.active_mmx)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    };
    if (!quiet())
        return 0;

    const auto at = [position](std::uint32_t pc) {
        if (position)
            *position = pc;
    };
    auto &gp = state.gp;
    at(0xdf571u);
    const auto offset = std::uint16_t(physics_step_detail::r(state.memory, gp[ebx] + 0x12au, 2));
    gp[ebp] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(offset)));
    if (!quiet())
        return 0xdf578u;

    at(0xdf578u);
    gp[eax] = physics_step_detail::r(state.memory, gp[esp] + 0x110u, 4);
    if (!quiet())
        return 0xdf57fu;

    at(0xdf57fu);
    gp[ebp] = state.flags.plus(gp[ebp], gp[ebx], 4);
    at(0xdf581u);
    gp[ebx] = gp[esp] + 0x3cu;
    at(0xdf585u);
    gp[esi] = gp[esp] + 0x74u;
    at(call_site);
    native_two_bone_solve::push_word(state, call_site, continuation);
    invoke(0xe7f30u, call_site, false);
    return continuation;
}
} // namespace halo2::native_deae0_final_transform_arguments

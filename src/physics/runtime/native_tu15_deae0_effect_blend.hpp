#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_effect_blend {
using physics_world_runtime_detail::WorldState;
constexpr std::uint32_t continuation = 0xdedadu;

template <class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EFFECT_BLEND");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    const auto *cursor = state.live_instruction_cursor();
    auto *position = cursor ? cursor->position : nullptr;
    const auto quiet = [&] {
        if (state.active_mmx || (_mm_getcsr() & 0x1f80u) != 0x1f80u)
            return false;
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
    auto &gp = state.gp;
    auto &xmm = state.xmm;
    const auto publish = [&](std::uint32_t pc, __m128 value) {
        at(pc);
        const auto bits = static_cast<std::uint32_t>(_mm_cvtsi128_si32(_mm_castps_si128(value)));
        physics_step_detail::w(state.memory, state.observe, pc, gp[4] + 0x98u, 4, bits);
    };

    at(0xded79u);
    state.flags.logic(state.reg(1, 1, 8) & 8u, 1);
    at(0xded7cu);
    if (state.flags.zf) {
        publish(0xdeda4u, xmm[6]);
        return continuation;
    }

    at(0xded7eu);
    gp[0] = gp[7];
    at(0xded80u);
    native_two_bone_solve::push_word(state, 0xded80u, 0xded85u);
    invoke();
    if (!quiet())
        return 0xded85u;
    at(0xded85u);
    const auto definition = physics_step_detail::r(state.memory, gp[6] + 0x1d0u);
    xmm[1] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(definition)));
    if (!quiet())
        return 0xded8du;
    at(0xded8du);
    xmm[1] = native_tu15_leaves::ordered_difference_ss(xmm[1], xmm[6]);
    at(0xded91u);
    xmm[0] = native_tu15_leaves::ordered_mul_ss(xmm[0], xmm[1]);
    at(0xded95u);
    xmm[0] = native_world_leaves_detail::ordered_add_ss(xmm[0], xmm[6]);
    publish(0xded99u, xmm[0]);
    if (!quiet())
        return 0xdeda2u;
    at(0xdeda2u);
    return continuation;
}
} // namespace halo2::native_deae0_effect_blend

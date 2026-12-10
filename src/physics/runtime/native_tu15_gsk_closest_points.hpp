#pragma once

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

#include <cstdlib>

namespace halo2::native_gsk_closest_points {

template<class State>
bool enabled(const State &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_GSK_CLOSEST_POINTS");
        return value && *value && *value != '0';
    }();
    return !reference && state.selected_observation_pcs && state.image == SourcePhysicsContactImage::TitleUpdate15;
}

template<class State>
void run(State &state) {
    using namespace native_world_leaves_detail;
    using native_tu15_leaves::aligned_v;
    using native_tu15_leaves::aligned_vw;
    using native_tu15_leaves::ordered_add_ps;
    using native_tu15_leaves::ordered_mul_ps;
    using physics_step_detail::f;
    using physics_step_detail::r;
    using physics_step_detail::w;

    auto &g = state.gp;
    auto &x = state.xmm;
    auto &flags = state.flags;
    auto &memory = state.memory;
    const auto at = [&](std::uint32_t pc) {
        if (state.services.instruction) state.services.instruction(pc);
    };
    const auto finish = [&](std::uint32_t pc) {
        at(pc);
        g[esi] = state.pop();
        at(pc+1u);
        g[esp] = g[ebp];
        at(pc+3u);
        g[ebp] = state.pop();
        at(pc+4u);
        state.pop();
        g[esp] += 12u;
    };

    at(0x30d350u);
    native_two_bone_solve::push_word(state,0x30d350u,g[ebp]);
    at(0x30d351u);
    g[ebp] = g[esp];
    at(0x30d353u);
    g[esp] = flags.logic(g[esp]&0xfffffff0u,4);
    at(0x30d356u);
    g[esp] = flags.minus(g[esp],12u,4);
    at(0x30d359u);
    g[edx] = r(memory,g[ebp]+0xcu);
    at(0x30d35cu);
    g[eax] = r(memory,g[ebp]+0x10u);
    at(0x30d35fu);
    native_two_bone_solve::push_word(state,0x30d35fu,g[esi]);
    at(0x30d360u);
    g[esi] = r(memory,g[edx]+0xcu);
    at(0x30d363u);
    w(memory,state.observe,0x30d363u,g[eax]+0x20u,4,g[esi]);
    at(0x30d366u);
    x[0] = aligned_v(memory,0x461960u);
    at(0x30d36du);
    x[1] = aligned_v(memory,g[edx]);
    at(0x30d370u);
    x[1] = _mm_xor_ps(x[1],x[0]);
    at(0x30d373u);
    aligned_vw(memory,state.observe,0x30d373u,g[eax],x[1]);
    at(0x30d376u);
    flags.minus(r(memory,g[ecx]),1u,4);
    at(0x30d379u);
    if (flags.zf) {
        at(0x30d37bu);
        x[0] = aligned_v(memory,g[ecx]+0x20u);
        at(0x30d37fu);
        w(memory,state.observe,0x30d37fu,g[eax]+0x24u,4,0x3f800000u);
        at(0x30d386u);
        aligned_vw(memory,state.observe,0x30d386u,g[eax]+0x10u,x[0]);
        finish(0x30d38au);
        return;
    }

    at(0x30d391u);
    flags.minus(r(memory,g[ecx]+4u),1u,4);
    at(0x30d395u);
    if (flags.zf) {
        at(0x30d397u);
        g[edx] = r(memory,g[edx]+0xcu);
        at(0x30d39au);
        w(memory,state.observe,0x30d39au,g[esp]+0xcu,4,g[edx]);
        at(0x30d39eu);
        x[0] = _mm_set_ss(f(r(memory,g[esp]+0xcu)));
        at(0x30d3a4u);
        x[2] = x[0];
        at(0x30d3a7u);
        x[2] = _mm_shuffle_ps(x[2],x[0],0);
        at(0x30d3abu);
        x[0] = aligned_v(memory,g[ecx]+0xa0u);
        at(0x30d3b2u);
        x[2] = ordered_mul_ps(x[2],x[1]);
        at(0x30d3b5u);
        x[0] = ordered_add_ps(x[0],x[2]);
        at(0x30d3b8u);
        w(memory,state.observe,0x30d3b8u,g[eax]+0x24u,4,0u);
        at(0x30d3bfu);
        aligned_vw(memory,state.observe,0x30d3bfu,g[eax]+0x10u,x[0]);
        finish(0x30d3c3u);
        return;
    }

    at(0x30d3cau);
    x[0] = aligned_v(memory,g[ecx]+0x130u);
    at(0x30d3d1u);
    w(memory,state.observe,0x30d3d1u,g[eax]+0x24u,4,0x3f000000u);
    at(0x30d3d8u);
    aligned_vw(memory,state.observe,0x30d3d8u,g[eax]+0x10u,x[0]);
    finish(0x30d3dcu);
}
} // namespace halo2::native_gsk_closest_points

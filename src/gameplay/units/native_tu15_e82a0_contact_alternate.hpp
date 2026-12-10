#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"
#include <cstdlib>

namespace halo2::native_e82a0_contact_alternate {
using physics_world_runtime_detail::WorldState;
using native_tu15_weapon_reload::Frame;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

inline bool enabled(const WorldState& state) {
    static const bool reference = [] {
        const auto* value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_CONTACT_ALTERNATE");
        return value && *value;
    }();
    return !reference && state.image == SourcePhysicsContactImage::TitleUpdate15 && !state.active_mmx;
}

template<class State, class Fallback>
void finish(Frame<State>& frame, Fallback&& fallback) {
    auto& gp = frame.gp;
    const auto& stack = gp[esp];
    frame.at(0xe867du);
    const auto hit = frame.flags.logic(frame.state.reg(eax, 1, 0), 1);
    frame.at(0xe867fu);
    if (hit) {
        gp[edx] = frame.read(0xe8681u, stack + 0x4cu);
        gp[ecx] = frame.read(0xe8685u, stack + 0x44u);
        gp[eax] = frame.read(0xe8689u, stack + 0x48u);
        frame.store(0xe868du, stack + 0x3cu, 4, gp[edx]);
        frame.at(0xe8691u);
    } else {
        frame.at(0xe8693u);
        gp[esi] = stack + 0x34u;
        frame.at(0xe8697u);
        gp[eax] = gp[ebp];
        frame.child(0xe8699u, 0xe869eu, fallback);
        gp[eax] = frame.read(0xe869eu, stack + 0x38u);
        gp[ecx] = frame.read(0xe86a2u, stack + 0x34u);
        gp[edx] = frame.read(0xe86a6u, stack + 0x3cu);
    }

    auto& xmm = frame.state.xmm;
    frame.at(0xe86aau);
    xmm[2] = _mm_setzero_ps();
    frame.at(0xe86adu);
    xmm[3] = xmm[2];
    frame.at(0xe86b0u);
    xmm[5] = xmm[2];
}

template<class State, class Query, class Fallback>
void run(State& state, Query&& query, Fallback&& fallback) {
    Frame frame{state};
    auto& gp = frame.gp;
    const auto& stack = gp[esp];
    gp[eax] = frame.read(0xe8652u, gp[edi] + 0x44u);
    gp[esi] = frame.read(0xe8655u, gp[eax] + gp[esi] + 8u);
    gp[ebx] = frame.read(0xe8659u, gp[eax] + gp[ebx] + 8u);

    // Each push changes the base for the next output address.
    frame.at(0xe865du);
    gp[edx] = stack + 0x50u;
    frame.push(0xe8661u, gp[edx]);
    frame.at(0xe8662u);
    gp[eax] = stack + 0x48u;
    frame.push(0xe8666u, gp[eax]);
    gp[eax] = frame.read(0xe8667u, gp[ebx] + 0xb4u);
    frame.at(0xe866du);
    gp[ecx] = stack + 0x3cu;
    frame.push(0xe8671u, gp[ecx]);
    gp[ecx] = frame.read(0xe8672u, gp[esi] + 0xb4u);
    frame.child(0xe8678u, 0xe867du, query);
    finish(frame, fallback);
}
} // namespace halo2::native_e82a0_contact_alternate

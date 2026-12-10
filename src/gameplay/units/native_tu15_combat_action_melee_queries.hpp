#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <cstdlib>

namespace halo2::native_combat_action_melee_queries {
using native_tu15_weapon_reload::Frame;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

enum class Continuation { original, compare, rejected, returned };

template<class State, class Action, class Predicate>
Continuation run(State &state, Action action, Predicate predicate) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_MELEE_QUERIES_E8110");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return Continuation::original;

    Frame frame{state};
    auto &gp = frame.gp;
    auto &flags = frame.flags;
    const auto stack = [&](std::uint32_t offset) { return gp[esp] + offset; };
    flags.minus(frame.read(0xe8187u, stack(0x2cu)), 0xffffffffu, 4);
    frame.at(0xe818cu);
    if (flags.zf) {
        frame.at(0xe818eu);
        gp[eax] = stack(0x18u);
        frame.push(0xe8192u, gp[eax]);
        frame.at(0xe8193u);
        gp[ecx] = flags.plus(gp[ecx], 0x168u, 4);
        frame.push(0xe8199u, gp[ecx]);
        frame.push(0xe819au, gp[ebp]);
        frame.at(0xe819bu);
        gp[eax] = gp[edi];
        frame.child(0xe819du, 0xe81a2u, action);
        frame.at(0xe81a2u);
        state.set(edx, state.reg(ebx, 1, 0), 1, 0);
        frame.at(0xe81a4u);
        gp[ecx] = stack(0x18u);
        frame.child(0xe81a8u, 0xe81adu, predicate);
        frame.at(0xe81adu);
        flags.logic(state.reg(eax, 1, 0), 1);
        frame.at(0xe81afu);
        if (flags.zf)
            return Continuation::rejected;

        frame.pop(0xe81b5u, esi);
        frame.store(0xe81b6u, stack(0x24u), 4, gp[ebp]);
        frame.at(0xe81bau);
        gp[eax] = gp[ebp];
        frame.pop(0xe81bcu, ebp);
        frame.pop(0xe81bdu, ebx);
        frame.at(0xe81beu);
        gp[esp] = flags.plus(gp[esp], 0x18u, 4);
        frame.finish(0xe81c1u, 8);
        return Continuation::returned;
    }

    frame.at(0xe81c4u);
    gp[esi] = gp[ecx] + 0x168u;
    frame.at(0xe81cau);
    gp[ecx] = stack(0xcu);
    frame.push(0xe81ceu, gp[ecx]);
    frame.push(0xe81cfu, gp[esi]);
    frame.push(0xe81d0u, gp[ebp]);
    frame.at(0xe81d1u);
    gp[eax] = gp[edi];
    frame.child(0xe81d3u, 0xe81d8u, action);

    frame.at(0xe81d8u);
    gp[edx] = stack(0x18u);
    frame.push(0xe81dcu, gp[edx]);
    frame.push(0xe81ddu, gp[esi]);
    gp[esi] = frame.read(0xe81deu, stack(0x34u));
    frame.push(0xe81e2u, gp[esi]);
    frame.at(0xe81e3u);
    gp[eax] = gp[edi];
    frame.child(0xe81e5u, 0xe81eau, action);
    frame.at(0xe81eau);
    state.set(edx, state.reg(ebx, 1, 0), 1, 0);
    frame.at(0xe81ecu);
    gp[ecx] = stack(0xcu);
    frame.child(0xe81f0u, 0xe81f5u, predicate);
    frame.at(0xe81f5u);
    gp[ecx] = stack(0x18u);
    frame.store(0xe81f9u, stack(0x2cu), 1, state.reg(eax, 1, 0));
    frame.child(0xe81fdu, 0xe8202u, predicate);
    return Continuation::compare;
}
} // namespace halo2::native_combat_action_melee_queries

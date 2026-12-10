#pragma once

#include "gameplay/units/native_tu15_e82a0_effect_attachment.hpp"
#include "physics/runtime/native_tu15_combat_action_1864e0_contact_query.hpp"

namespace halo2::native_tu15_combat_action_1864e0_pair_cleanup {
using native_tu15_combat_action_1864e0_contact_query::at;
using native_tu15_combat_action_1864e0_contact_query::eax;
using native_tu15_combat_action_1864e0_contact_query::ebx;
using native_tu15_combat_action_1864e0_contact_query::ecx;
using native_tu15_combat_action_1864e0_contact_query::edi;
using native_tu15_combat_action_1864e0_contact_query::edx;
using native_tu15_combat_action_1864e0_contact_query::esi;
using native_tu15_combat_action_1864e0_contact_query::esp;
using native_two_bone_solve::push_word;
using physics_step_detail::r;
using physics_step_detail::w;

inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_1864E0_PAIR_CLEANUP");
        return value && *value;
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

template<class State, class Dispatch>
bool finish_pair(State &state, Dispatch dispatch) {
    auto &g = state.gp;
    auto &flags = state.flags;
    const auto local = [&](std::uint32_t offset) { return g[esp] + offset; };
    const auto read = [&](std::uint32_t site, std::uint32_t address) {
        at(state, site);
        return r(state.memory, address, 4);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t value) {
        at(state, site);
        w(state.memory, state.observe, site, local(offset), 4, value);
    };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        at(state, site);
        push_word(state, site, value);
    };

    g[eax] = read(0x1866c6u, local(0x58u));
    at(state, 0x1866cau);
    flags.logic(g[eax], 4);
    store(0x1866ccu, 0x40u, 0x45f8b0u);
    at(state, 0x1866d4u);
    if (!flags.sf) {
        // A nonnegative capacity marks storage obtained from the original thread allocator.
        g[ecx] = read(0x1866d6u, 0x48c938u);
        g[edx] = read(0x1866dcu, g[ecx]);
        at(state, 0x1866deu);
        g[eax] = flags.logic(g[eax] & 0x7fffffffu, 4);
        at(state, 0x1866e3u);
        g[eax] *= 3u;
        push(0x1866e6u, 0x12u);
        at(state, 0x1866e8u);
        g[eax] = native_e82a0_effect_attachment::index_shift<4>(flags, g[eax]);
        push(0x1866ebu, g[eax]);
        push(0x1866ecu, g[edi]);
        const auto release = read(0x1866edu, g[edx] + 0x14u);
        push_word(state, 0x1866edu, 0x1866f0u);
        dispatch(state, release, 0x1866edu, false);
    }

    g[ecx] = read(0x1866f0u, local(0x18u));
    g[eax] = read(0x1866f4u, local(0x24u));
    g[esi] = read(0x1866f8u, local(0x20u));
    g[edx] = read(0x1866fcu, g[ecx] + 0x74u);
    at(state, 0x1866ffu);
    g[esi] = flags.plus(g[esi], 0x60u, 4);
    at(state, 0x186702u);
    g[eax] = flags.increment(g[eax], 4, false);
    at(state, 0x186703u);
    g[edi] = g[ecx];
    at(state, 0x186705u);
    g[ecx] = flags.logic(0u, 4);
    at(state, 0x186707u);
    flags.minus(g[eax], g[edx], 4);
    store(0x186709u, 0x20u, g[esi]);
    g[esi] = read(0x18670du, local(0x28u));
    store(0x186711u, 0x40u, 0x45f8c8u);
    store(0x186719u, 0x24u, g[eax]);
    at(state, 0x18671du);
    if (flags.sf != flags.of) return true;

    at(state, 0x186723u);
    state.set(ebx, r(state.memory, local(0x13u), 1), 1);
    return false;
}

template<class State>
bool advance_first_shape(State &state) {
    auto &g = state.gp;
    auto &flags = state.flags;
    const auto local = [&](std::uint32_t offset) { return g[esp] + offset; };
    at(state, 0x186727u);
    g[edx] = r(state.memory, local(0x1cu), 4);
    at(state, 0x18672bu);
    g[eax] = r(state.memory, local(0x2cu), 4);
    at(state, 0x18672fu);
    g[edx] = flags.plus(g[edx], 0x60u, 4);
    at(state, 0x186732u);
    g[eax] = flags.increment(g[eax], 4, false);
    at(state, 0x186733u);
    w(state.memory, state.observe, 0x186733u, local(0x1cu), 4, g[edx]);
    at(state, 0x186737u);
    flags.minus(g[eax], r(state.memory, g[esi] + 0x74u, 4), 4);
    at(state, 0x18673au);
    w(state.memory, state.observe, 0x18673au, local(0x2cu), 4, g[eax]);
    at(state, 0x18673eu);
    return flags.sf != flags.of;
}

} // namespace halo2::native_tu15_combat_action_1864e0_pair_cleanup

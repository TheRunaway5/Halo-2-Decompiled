#pragma once

#include "physics/runtime/native_tu15_combat_action_1864e0_contact_query.hpp"

namespace halo2::native_tu15_combat_action_1864e0_contact_controls {
using native_tu15_combat_action_1864e0_contact_query::at;
using native_tu15_combat_action_1864e0_contact_query::eax;
using native_tu15_combat_action_1864e0_contact_query::ebp;
using native_tu15_combat_action_1864e0_contact_query::ecx;
using native_tu15_combat_action_1864e0_contact_query::edx;
using native_tu15_combat_action_1864e0_contact_query::esi;
using native_tu15_combat_action_1864e0_contact_query::esp;
using native_two_bone_solve::push_word;
using physics_step_detail::r;
using physics_step_detail::w;

inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_1864E0_CONTACT_CONTROLS");
        return value && *value;
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

template<class State>
bool initialize_fraction(State &state) {
    auto &g = state.gp;
    auto &flags = state.flags;
    at(state, 0x18657du); g[eax] = r(state.memory, g[ebp] + 0x10u, 4);
    at(state, 0x186580u);
    state.xmm[0] = _mm_set_ss(std::bit_cast<float>(r(state.memory, 0x45695cu, 4)));
    at(state, 0x186588u);
    w(state.memory, state.observe, 0x186588u, g[eax], 4, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(state.xmm[0])));
    at(state, 0x18658cu); g[eax] = r(state.memory, g[esi] + 0x74u, 4);
    at(state, 0x18658fu); g[ecx] = flags.logic(0u, 4);
    at(state, 0x186591u); flags.minus(g[eax], g[ecx], 4);
    at(state, 0x186593u);
    w(state.memory, state.observe, 0x186593u, g[esp] + 0x38u, 4, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(state.xmm[0])));
    at(state, 0x186599u); w(state.memory, state.observe, 0x186599u, g[esp] + 0x2cu, 4, g[ecx]);
    at(state, 0x18659du);
    return flags.zf || flags.sf != flags.of;
}

template<class State, class Dispatch>
void restore_controls(State &state, Dispatch dispatch) {
    auto &g = state.gp;
    auto &flags = state.flags;
    at(state, 0x186744u); w(state.memory, state.observe, 0x186744u, g[esp] + 0x14u, 4, _mm_getcsr());
    at(state, 0x186749u); g[edx] = r(state.memory, g[esp] + 0x14u, 4);
    at(state, 0x18674du); g[edx] = flags.logic(g[edx] & 0xffffffc0u, 4);
    at(state, 0x186750u); w(state.memory, state.observe, 0x186750u, g[esp] + 0x14u, 4, g[edx]);
    at(state, 0x186754u); _mm_setcsr(r(state.memory, g[esp] + 0x14u, 4));

    at(state, 0x186759u); push_word(state, 0x186759u, 0x18675eu);
    dispatch(state, 0x32b3c5u, 0x186759u, false);
    at(state, 0x18675eu); push_word(state, 0x18675eu, 0xfffffu);
    at(state, 0x186763u); push_word(state, 0x186763u, 0x9001fu);
    at(state, 0x186768u); push_word(state, 0x186768u, 0x18676du);
    dispatch(state, 0x32b3d6u, 0x186768u, false);
    at(state, 0x18676du); g[esp] = flags.plus(g[esp], 8u, 4);
}

} // namespace halo2::native_tu15_combat_action_1864e0_contact_controls

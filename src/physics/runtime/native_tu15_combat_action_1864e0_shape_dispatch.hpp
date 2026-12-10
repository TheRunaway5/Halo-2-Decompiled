#pragma once

#include "physics/runtime/native_tu15_combat_action_1864e0_contact_query.hpp"

namespace halo2::native_tu15_combat_action_1864e0_shape_dispatch {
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
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_1864E0_SHAPE_DISPATCH");
        return value && *value;
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

template<class State>
void start_rows(State &state) {
    at(state, 0x1865a3u);
    w(state.memory, state.observe, 0x1865a3u, state.gp[esp] + 0x1cu, 4, state.gp[ecx]);
    at(state, 0x1865a7u);
}

template<class State>
bool has_other_rows(State &state) {
    auto &g = state.gp;
    auto &flags = state.flags;
    at(state, 0x1865b0u); flags.minus(r(state.memory, g[edi] + 0x74u, 4), g[ecx], 4);
    at(state, 0x1865b3u); w(state.memory, state.observe, 0x1865b3u, g[esp] + 0x24u, 4, g[ecx]);
    at(state, 0x1865b7u);
    if (flags.zf || flags.sf != flags.of) return false;
    at(state, 0x1865bdu); w(state.memory, state.observe, 0x1865bdu, g[esp] + 0x20u, 4, g[ecx]);
    return true;
}

template<class State, class Dispatch>
void prepare_pair(State &state, Dispatch dispatch) {
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &x = state.xmm;
    const auto word = [&](std::uint32_t address) { return r(state.memory, address, 4); };
    const auto local = [&](std::uint32_t offset) { return g[esp] + offset; };
    const auto store = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        w(state.memory, state.observe, site, address, 4, value);
    };
    const auto pc = [&](std::uint32_t site) { at(state, site); };

    pc(0x1865c1u); g[eax] = word(g[esi] + 0x70u);
    pc(0x1865c4u); x[0] = _mm_set_ss(std::bit_cast<float>(word(0x45695cu)));
    pc(0x1865ccu); store(0x1865ccu, local(0x54u), g[ecx]);
    pc(0x1865d0u); g[ecx] = word(local(0x1cu));
    pc(0x1865d4u); store(0x1865d4u, local(0x40u), 0x45f8b0u);
    pc(0x1865dcu); store(0x1865dcu, local(0x58u), 0x80000008u);
    pc(0x1865e4u); store(0x1865e4u, local(0x44u), std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[0])));
    pc(0x1865eau); g[edx] = local(0x60u);
    pc(0x1865eeu); store(0x1865eeu, local(0x50u), g[edx]);
    pc(0x1865f2u); g[esi] = word(g[ecx] + g[eax] + 0x40u);
    pc(0x1865f6u); g[edx] = word(g[edi] + 0x70u);
    pc(0x1865f9u); g[eax] = word(local(0x20u));
    pc(0x1865fdu); g[edi] = word(g[eax] + g[edx] + 0x40u);
    pc(0x186601u); g[ecx] = word(g[edi] + 0xcu);
    pc(0x186604u); g[edx] = word(g[ecx]);
    pc(0x186606u); g[ebx] = word(g[esi] + 0xcu);
    pc(0x186609u); g[edi] = flags.plus(g[edi], 0xcu, 4);
    pc(0x18660cu); g[esi] = flags.plus(g[esi], 0xcu, 4);
    pc(0x18660fu);
    const auto other_get_type = word(g[edx] + 0x14u);
    push_word(state, 0x18660fu, 0x186612u);
    dispatch(state, other_get_type, 0x18660fu, false);
    pc(0x186612u); store(0x186612u, local(0x14u), g[eax]);
    pc(0x186616u); g[eax] = word(g[ebx]);
    pc(0x186618u); g[ecx] = g[ebx];
    pc(0x18661au);
    const auto get_type = word(g[eax] + 0x14u);
    push_word(state, 0x18661au, 0x18661du);
    dispatch(state, get_type, 0x18661au, false);

    pc(0x18661du); g[ebx] = word(local(0x14u));
    pc(0x186621u); g[ecx] = local(0x40u);
    pc(0x186625u); push_word(state, 0x186625u, g[ecx]);
    pc(0x186626u); g[ecx] = word(local(0x34u));
    pc(0x18662au); g[edx] = local(0x34u);
    pc(0x18662eu); push_word(state, 0x18662eu, g[edx]);
    pc(0x18662fu); g[eax] = native_tu15_combat_action_1864e0_contact_query::shift_five<false>(state, g[eax]);
    pc(0x186632u); push_word(state, 0x186632u, g[edi]);
    pc(0x186633u); g[eax] = flags.plus(g[eax], g[ebx], 4);
    pc(0x186635u); push_word(state, 0x186635u, g[esi]);
}

} // namespace halo2::native_tu15_combat_action_1864e0_shape_dispatch

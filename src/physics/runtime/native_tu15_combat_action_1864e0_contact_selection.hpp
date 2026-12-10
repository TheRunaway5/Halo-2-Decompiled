#pragma once

#include "physics/runtime/native_tu15_combat_action_1864e0_contact_query.hpp"

namespace halo2::native_tu15_combat_action_1864e0_contact_selection {
using native_tu15_combat_action_1864e0_contact_query::at;
using native_tu15_combat_action_1864e0_contact_query::eax;
using native_tu15_combat_action_1864e0_contact_query::ebp;
using native_tu15_combat_action_1864e0_contact_query::ebx;
using native_tu15_combat_action_1864e0_contact_query::ecx;
using native_tu15_combat_action_1864e0_contact_query::edi;
using native_tu15_combat_action_1864e0_contact_query::edx;
using native_tu15_combat_action_1864e0_contact_query::esi;
using native_tu15_combat_action_1864e0_contact_query::esp;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;

inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_1864E0_CONTACT_SELECTION");
        return value && *value;
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

template<class State>
void run(State &state) {
    auto &g = state.gp;
    auto &x = state.xmm;
    auto &flags = state.flags;
    const auto pc = [&](std::uint32_t site) { at(state, site); };
    const auto load = [&](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address, 4);
    };
    const auto scalar = [&](std::uint32_t address) {
        return _mm_set_ss(std::bit_cast<float>(load(address)));
    };
    const auto store = [&](std::uint32_t site, std::uint32_t address, unsigned width, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, site, address, width, value);
    };
    const auto scalar_store = [&](std::uint32_t site, std::uint32_t address, unsigned reg) {
        store(site, address, 4, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[reg])));
    };

    pc(0x18663du); g[ecx] = load(g[esp] + 0x64u);
    pc(0x186641u); g[edi] = load(g[esp] + 0x60u);
    pc(0x186645u); g[esp] = flags.plus(g[esp], 0x10u, 4);
    pc(0x186648u); flags.logic(g[ecx], 4);
    pc(0x18664au);
    if (flags.zf || flags.sf != flags.of) return;
    pc(0x18664cu); g[eax] = g[edi] + 12u;
    pc(0x18664fu); g[esi] = g[ecx];

    do {
        pc(0x186651u); g[edx] = load(g[ebp] + 0x10u);
        pc(0x186654u); x[0] = scalar(g[edx]);
        pc(0x186658u); flags.scalar_compare(x[0], scalar(g[eax]), false);
        pc(0x18665bu);
        if (!flags.cf && !flags.zf) {
            pc(0x18665du); g[ecx] = load(g[eax]);
            pc(0x18665fu); store(0x18665fu, g[edx], 4, g[ecx]);
            pc(0x186661u); x[0] = scalar(g[eax] - 4u);
            pc(0x186666u); x[1] = scalar(g[eax] - 8u);
            pc(0x18666bu); g[ebx] = load(g[eax] - 12u);
            pc(0x18666eu); g[ecx] = load(g[ebp] + 12u);
            pc(0x186671u); scalar_store(0x186671u, g[ecx] + 8u, 0);
            pc(0x186676u); scalar_store(0x186676u, g[ecx] + 4u, 1);
            pc(0x18667bu); store(0x18667bu, g[ecx], 4, g[ebx]);
            pc(0x18667du); x[3] = scalar(g[edx]);
            pc(0x186681u); x[0] = scalar(g[eax] + 4u);
            pc(0x186686u); x[1] = scalar(g[eax] + 8u);
            pc(0x18668bu); x[2] = scalar(g[eax] + 12u);
            pc(0x186690u); g[edx] = load(g[ebp] + 8u);

            pc(0x186693u); x[0] = ordered_mul_ss(x[0], x[3]);
            pc(0x186697u); x[0] = ordered_add_ss(x[0], scalar(g[ecx]));
            pc(0x18669bu); scalar_store(0x18669bu, g[edx], 0);
            pc(0x18669fu); x[1] = ordered_mul_ss(x[1], x[3]);
            pc(0x1866a3u); x[1] = ordered_add_ss(x[1], scalar(g[ecx] + 4u));
            pc(0x1866a8u); scalar_store(0x1866a8u, g[edx] + 4u, 1);
            pc(0x1866adu); x[2] = ordered_mul_ss(x[2], x[3]);
            pc(0x1866b1u); x[2] = ordered_add_ss(x[2], scalar(g[ecx] + 8u));
            pc(0x1866b6u); scalar_store(0x1866b6u, g[edx] + 8u, 2);
            pc(0x1866bbu); store(0x1866bbu, g[esp] + 0x13u, 1, 1u);
        }
        pc(0x1866c0u); g[eax] = flags.plus(g[eax], 0x30u, 4);
        pc(0x1866c3u); g[esi] = flags.increment(g[esi], 4, true);
        pc(0x1866c4u);
    } while (!flags.zf);
}

} // namespace halo2::native_tu15_combat_action_1864e0_contact_selection

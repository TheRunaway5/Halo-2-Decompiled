#pragma once

#include "physics/runtime/native_tu15_combat_action_1864e0_contact_query.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"

namespace halo2::native_tu15_combat_action_2f6eb0 {

inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_2F6EB0");
        return value && *value;
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

template<class State, class Dispatch>
void run(State &state, Dispatch dispatch) {
    using namespace native_tu15_combat_action_1864e0_contact_query;
    auto &g = state.gp;
    auto &flags = state.flags;
    const auto pc = [&](std::uint32_t site) { at(state, site); };
    const auto local = [&](std::uint32_t offset) { return g[esp] + offset; };
    const auto input = [&](std::uint32_t offset) { return g[ebp] + offset; };
    const auto load = [&](std::uint32_t address) { return physics_step_detail::r(state.memory, address, 4); };
    const auto store = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, site, address, 4, value);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        pc(site);
        native_two_bone_solve::push_word(state, site, g[reg]);
    };
    const auto call = [&](std::uint32_t site, std::uint32_t resume, std::uint32_t target) {
        native_two_bone_solve::push_word(state, site, resume);
        dispatch(state, target, site, false);
    };
    const auto vector = [&](std::uint32_t address) { return native_tu15_leaves::aligned_v(state.memory, address); };
    const auto save_vector = [&](std::uint32_t site, std::uint32_t address) {
        native_tu15_leaves::aligned_vw(state.memory, state.observe, site, address, state.xmm[0]);
    };

    push(0x2f6eb0u, ebp);
    pc(0x2f6eb1u); g[ebp] = g[esp];
    pc(0x2f6eb3u); g[esp] = flags.logic(g[esp] & ~0x0fu, 4);
    pc(0x2f6eb6u); g[esp] = flags.minus(g[esp], 0x78u, 4);
    push(0x2f6eb9u, esi);
    pc(0x2f6ebau); g[esi] = load(input(8u));
    pc(0x2f6ebdu); g[eax] = load(g[esi] + 8u);
    pc(0x2f6ec0u); state.xmm[0] = vector(g[eax]);
    pc(0x2f6ec3u); g[ecx] = load(g[esi] + 8u);
    push(0x2f6ec6u, edi);
    pc(0x2f6ec7u); g[edi] = load(g[esi]);
    pc(0x2f6ec9u); save_vector(0x2f6ec9u, local(0x20u));
    pc(0x2f6eceu); state.xmm[0] = vector(g[eax] + 0x10u);
    pc(0x2f6ed2u); g[eax] = g[edi] + 0x10u;
    pc(0x2f6ed5u); g[ecx] = flags.plus(g[ecx], 0x20u, 4);
    push(0x2f6ed8u, eax);
    push(0x2f6ed9u, ecx);
    pc(0x2f6edau); g[ecx] = local(0x48u);
    pc(0x2f6edeu); save_vector(0x2f6edeu, local(0x38u));
    pc(0x2f6ee3u); call(0x2f6ee3u, 0x2f6ee8u, 0x2e44d0u);

    pc(0x2f6ee8u); store(0x2f6ee8u, local(0x1cu), g[esi]);
    pc(0x2f6eecu); g[edx] = local(0x20u);
    pc(0x2f6ef0u); store(0x2f6ef0u, local(0x18u), g[edx]);
    pc(0x2f6ef4u); g[ecx] = load(g[edi] + 0xcu);
    pc(0x2f6ef7u); g[eax] = load(g[esi] + 4u);
    pc(0x2f6efau); store(0x2f6efau, local(0x14u), g[eax]);
    pc(0x2f6efeu); store(0x2f6efeu, local(0x10u), g[ecx]);
    pc(0x2f6f02u); g[edx] = load(g[ecx]);
    pc(0x2f6f04u); call(0x2f6f04u, 0x2f6f07u, load(g[edx] + 0x14u));
    pc(0x2f6f07u); g[edi] = load(input(0xcu));
    pc(0x2f6f0au); g[ecx] = load(g[edi]);
    pc(0x2f6f0cu); g[esi] = g[eax];
    pc(0x2f6f0eu); g[eax] = load(g[ecx]);
    pc(0x2f6f10u); call(0x2f6f10u, 0x2f6f13u, load(g[eax] + 0x14u));

    pc(0x2f6f13u); g[edx] = load(input(0x14u));
    pc(0x2f6f16u); g[esi] = shift_five<false>(state, g[esi]);
    pc(0x2f6f19u); g[esi] = flags.plus(g[esi], g[eax], 4);
    pc(0x2f6f1bu); g[eax] = load(input(0x10u));
    pc(0x2f6f1eu); g[ecx] = load(g[eax]);
    push(0x2f6f20u, edx);
    push(0x2f6f21u, eax);
    pc(0x2f6f22u); g[eax] = local(0x18u);
    push(0x2f6f26u, edi);
    push(0x2f6f27u, eax);
    pc(0x2f6f28u); call(0x2f6f28u, 0x2f6f2fu, load(g[ecx] + 4u * g[esi] + 0x218cu));

    pc(0x2f6f2fu); g[esp] = flags.plus(g[esp], 0x10u, 4);
    pc(0x2f6f32u); g[edi] = state.pop();
    pc(0x2f6f33u); g[esi] = state.pop();
    pc(0x2f6f34u); g[esp] = g[ebp];
    pc(0x2f6f36u); g[ebp] = state.pop();
    pc(0x2f6f37u); state.pop();
}

} // namespace halo2::native_tu15_combat_action_2f6eb0

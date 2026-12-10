#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"

#include <cstdlib>

namespace halo2::native_gsk_dispatch_flag {

template<class State>
bool enabled(const State &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_GSK_DISPATCH_FLAG");
        return value && *value && *value != '0';
    }();
    return !reference && state.selected_observation_pcs && state.image == SourcePhysicsContactImage::TitleUpdate15;
}

template<class Flags>
std::uint32_t shift_class(Flags &flags, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // The observer runs before ADD overwrites SHL's flags.
    const auto previous = flags.bits();
    auto seed = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
    unsigned overflow{};
    asm volatile("addb $127,%%al;sahf;shll $5,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                 : "+&a"(seed), "=&d"(overflow), "+&r"(value) :: "cc");
    flags.load((seed & 0xd5u) | ((overflow & 1u) << 11u));
    return value;
#else
    return flags.shift(value,5u,4u);
#endif
}

template<class State, class Child>
void run(State &state, Child &&child) {
    using namespace native_world_leaves_detail;
    using physics_step_detail::r;
    using physics_step_detail::w;

    auto &g = state.gp;
    auto &flags = state.flags;
    auto &memory = state.memory;
    const auto at = [&](std::uint32_t pc) {
        if (state.services.instruction) state.services.instruction(pc);
    };
    const auto push = [&](std::uint32_t pc, Register reg) {
        at(pc);
        native_two_bone_solve::push_word(state,pc,g[reg]);
    };

    at(0x2e4f30u);
    g[eax] = r(memory,g[esp]+0xcu);
    at(0x2e4f34u);
    g[ecx] = r(memory,g[esp]+0x10u);
    at(0x2e4f38u);
    g[edx] = r(memory,g[esp]+8u);
    push(0x2e4f3cu,esi);
    at(0x2e4f3du);
    g[esi] = g[eax];
    at(0x2e4f3fu);
    g[esi] = shift_class(flags,g[esi]);
    at(0x2e4f42u);
    g[esi] = flags.plus(g[esi],g[ecx],4u);
    at(0x2e4f44u);
    flags.minus(r(memory,g[edx]+g[esi]*4u+0x18cu),0x2e4eb0u,4u);
    at(0x2e4f4fu);
    if (flags.zf) {
        at(0x2e4f51u);
        g[eax] = r(memory,g[esp]+8u);
        at(0x2e4f55u);
        w(memory,state.observe,0x2e4f55u,g[eax],1,1u);
        at(0x2e4f58u);
        g[esi] = state.pop();
        at(0x2e4f59u);
        state.pop();
        return;
    }

    at(0x2e4f5au);
    g[esi] = r(memory,g[esp]+8u);
    push(0x2e4f5eu,ecx);
    push(0x2e4f5fu,eax);
    push(0x2e4f60u,edx);
    push(0x2e4f61u,esi);
    at(0x2e4f62u);
    native_two_bone_solve::push_word(state,0x2e4f62u,0x2e4f67u);
    child();
    at(0x2e4f67u);
    g[esp] = flags.plus(g[esp],0x10u,4u);
    at(0x2e4f6au);
    g[eax] = g[esi];
    at(0x2e4f6cu);
    g[esi] = state.pop();
    at(0x2e4f6du);
    state.pop();
}
} // namespace halo2::native_gsk_dispatch_flag

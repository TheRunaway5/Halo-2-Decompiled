#pragma once

#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_tu15_gsk_contact_pair_frame {

template<class State, class SelectSite, class Notify>
bool run(State &state, SelectSite select_site, Notify notify) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_GSK_CONTACT_PAIR_FRAME");
        return value && *value;
    }();
    if (reference)
        return false;

    auto &eax = state.gp[0];
    auto &ecx = state.gp[1];
    const auto &esp = state.gp[4];
    const auto native_site = [&](std::uint32_t pc) { notify(select_site(pc)); };
    const auto read = [&](std::uint32_t address) { return physics_step_detail::r(state.memory, address); };

    native_site(0x2ffe20u);
    eax = read(esp + 0xcu);
    native_site(0x2ffe24u);
    ecx = read(esp + 0x10u);
    // The dispatcher slot uses wrapping 32-bit arithmetic. Keep the class
    // loads and the intermediate flags visible at their original boundaries.
    native_site(0x2ffe28u);
    eax = state.flags.shift(eax, 5u, 4u);
    native_site(0x2ffe2bu);
    eax = state.flags.plus(eax, ecx, 4u);
    native_site(0x2ffe2du);
    ecx = read(esp + 8u);
    native_site(0x2ffe31u);
    const auto target = state.image == SourcePhysicsContactImage::TitleUpdate15 ? 0x2f83b0u : 0x2f4950u;
    state.flags.minus(read(ecx + eax*4u + 0x18cu), target, 4u);
    native_site(0x2ffe3cu);
    eax = read(esp + 4u);

    native_site(0x2ffe40u);
    const bool eligible = state.flags.zf;
    const auto write_pc = eligible ? 0x2ffe42u : 0x2ffe46u;
    native_site(write_pc);
    physics_step_detail::w(state.memory, state.observe, select_site(write_pc), eax, 1u, eligible);
    native_site(eligible ? 0x2ffe45u : 0x2ffe49u);
    (void)state.pop();
    return true;
}

template<class State>
bool run_world(State &state) {
    return run(state, [&](std::uint32_t canonical) {
        return state.selected_observation_pcs && state.image == SourcePhysicsContactImage::TitleUpdate15
            ? canonical + 0x3aa0u : canonical;
    }, [&](std::uint32_t site) {
        if (state.services.instruction)
            state.services.instruction(site);
    });
}

template<class State>
bool run_contact(State &state) {
    return run(state, [](std::uint32_t canonical) { return canonical; },
               [&](std::uint32_t site) { state.instruction_literal(site); });
}
} // namespace halo2::native_tu15_gsk_contact_pair_frame

#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_signing_registration_tu15 {

// 21B770 publishes the supplied signing-table image. Its enable byte is
// written only after the complete copy and the signed count check.
template<class State>
void publish_signing_registration(State &state) {
    constexpr std::uint32_t registered_table = 0x52beb0u;
    constexpr std::uint32_t enabled = 0x52d494u;
    auto &gp = state.gp;
    auto &flags = state.flags;
    const auto mark = [&](std::uint32_t address) { state.instruction_literal(address); };
    const auto read = [&](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address);
    };
    const auto positive = [&] { return !flags.zf && flags.sf == flags.of; };

    mark(0x21b770u);
    state.push(0x21b770u, gp[6]);
    mark(0x21b771u);
    gp[6] = gp[0];
    mark(0x21b773u);
    state.set(0, flags.logic(0, 1), 1, 0);
    mark(0x21b775u);
    flags.logic(gp[6], 4);
    mark(0x21b777u);
    if (!flags.zf) {
        mark(0x21b779u);
        flags.minus(read(gp[6]), 0, 4);
        mark(0x21b77cu);
        if (positive()) {
            mark(0x21b77eu);
            state.push(0x21b77eu, gp[7]);
            mark(0x21b77fu);
            gp[1] = 0x579u;
            mark(0x21b784u);
            gp[7] = registered_table;
            mark(0x21b789u);
            const std::uint32_t stride = state.other_flags & 0x400u ? 0xfffffffcu : 4u;
            while (gp[1]) {
                const auto word = read(gp[6]);
                physics_step_detail::w(state.memory, state.observe, 0x21b789u, gp[7], 4, word);
                gp[6] += stride;
                gp[7] += stride;
                --gp[1];
            }
            mark(0x21b78bu);
            gp[1] = read(registered_table);
            mark(0x21b791u);
            gp[0] = 20;
            mark(0x21b796u);
            flags.minus(gp[1], gp[0], 4);
            mark(0x21b798u);
            gp[7] = state.pop();
            mark(0x21b799u);
            if (flags.sf == flags.of) {
                mark(0x21b79bu);
                physics_step_detail::w(state.memory, state.observe, 0x21b79bu, registered_table, 4, gp[0]);
            }
            mark(0x21b7a0u);
            state.set(0, 1, 1, 0);
            mark(0x21b7a2u);
            physics_step_detail::w(state.memory, state.observe, 0x21b7a2u, enabled, 1, gp[0]);
        }
    }
    mark(0x21b7a7u);
    gp[6] = state.pop();
    mark(0x21b7a8u);
    state.pop();
}

} // namespace halo2::native_campaign_cache_signing_registration_tu15

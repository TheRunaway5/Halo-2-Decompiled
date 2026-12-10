#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_kind_capacity_tu15 {

// 1A52F0 takes the cache kind in ECX and returns its byte capacity in EAX.
template<class State>
void cache_kind_capacity(State &state) {
    auto &gp = state.gp;
    auto &flags = state.flags;
    const auto mark = [&](std::uint32_t address) { state.instruction_literal(address); };
    const auto finish = [&](std::uint32_t address) {
        mark(address);
        state.pop();
    };

    mark(0x1a52f0u);
    gp[0] = flags.logic(0, 4);
    mark(0x1a52f2u);
    flags.minus(gp[1], 4, 4);
    mark(0x1a52f5u);
    if (flags.cf || flags.zf) {
        mark(0x1a52f7u);
        switch (gp[1]) {
        case 0:
            mark(0x1a5304u);
            gp[0] = 0x11800000u;
            finish(0x1a5309u);
            return;
        case 1:
        case 2:
            mark(0x1a52feu);
            gp[0] = 0x05000000u;
            finish(0x1a5303u);
            return;
        case 3:
            mark(0x1a530au);
            gp[0] = 0x0b400000u;
            finish(0x1a530fu);
            return;
        case 4:
            mark(0x1a5310u);
            gp[0] = 0x20800000u;
            break;
        }
    }
    finish(0x1a5315u);
}

} // namespace halo2::native_campaign_cache_kind_capacity_tu15

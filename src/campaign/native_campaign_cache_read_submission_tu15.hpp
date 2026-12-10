#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_read_submission_tu15 {

// 1A3B70 resolves the file encoded in the top two offset bits and sends the
// remaining offset and original request outputs to the 1AAB20 queue owner.
template<class State, class Dispatch>
void submit_read(State &state, Dispatch &dispatch) {
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    constexpr Word registry = 0x566ad8u;
    constexpr Word record_size = 0x804u;
    auto &gp = state.gp;
    auto &flags = state.flags;
    const Word entry_stack = gp[esp];
    const auto mark = [&](Word site) { state.instruction_literal(site); };
    const auto read = [&](Word site, Word address) {
        mark(site);
        return physics_step_detail::r(state.memory, address, 4);
    };
    const auto push = [&](Word site, Word value) {
        mark(site);
        state.push(site, value);
    };

    gp[eax] = read(0x1a3b70u, 0x569af0u);
    mark(0x1a3b75u);
    gp[eax] = flags.product(gp[eax], record_size);
    push(0x1a3b7bu, gp[ebx]);
    push(0x1a3b7cu, gp[esi]);
    gp[esi] = read(0x1a3b7du, registry + gp[eax]);

    mark(0x1a3b83u);
    gp[eax] = gp[ecx];
    mark(0x1a3b85u);
    gp[eax] = flags.right(gp[eax], 30u, 4, false);
    mark(0x1a3b88u);
    gp[edx] = flags.logic(0xffffffffu, 4);
    mark(0x1a3b8bu);
    flags.minus(gp[eax], 3u, 4);
    mark(0x1a3b8eu);
    mark(0x1a3b90u);
    switch (gp[eax]) {
    case 0:
        mark(0x1a3b97u);
        gp[edx] = flags.logic(0xffffffffu, 4);
        mark(0x1a3b9au);
        break;
    case 1:
        mark(0x1a3b9cu);
        gp[edx] = flags.logic(0u, 4);
        mark(0x1a3b9eu);
        break;
    case 2:
        mark(0x1a3ba0u);
        gp[edx] = 1u;
        mark(0x1a3ba5u);
        break;
    case 3:
        mark(0x1a3ba7u);
        gp[edx] = 2u;
        break;
    }
    mark(0x1a3bacu);
    gp[edx] = flags.minus(gp[edx], 0u, 4);
    mark(0x1a3bafu);
    if (flags.zf) {
        gp[esi] = read(0x1a3bc7u, registry + 2u * record_size);
    } else {
        mark(0x1a3bb1u);
        gp[edx] = flags.increment(gp[edx], 4, true);
        mark(0x1a3bb2u);
        if (flags.zf) {
            gp[esi] = read(0x1a3bbfu, registry);
            mark(0x1a3bc5u);
        } else {
            mark(0x1a3bb4u);
            gp[edx] = flags.increment(gp[edx], 4, true);
            mark(0x1a3bb5u);
            if (flags.zf) {
                gp[esi] = read(0x1a3bb7u, registry + record_size);
                mark(0x1a3bbdu);
            }
        }
    }

    gp[edx] = read(0x1a3bcdu, entry_stack + 12u); // optional transferred-count word
    gp[eax] = read(0x1a3bd1u, entry_stack + 24u); // priority
    gp[ebx] = read(0x1a3bd5u, entry_stack + 16u); // completion byte
    push(0x1a3bd9u, gp[edx]);
    gp[edx] = read(0x1a3bdau, entry_stack + 20u); // request group
    push(0x1a3bdeu, gp[eax]);
    gp[eax] = read(0x1a3bdfu, entry_stack + 4u); // requested bytes
    push(0x1a3be3u, gp[edx]);
    gp[edx] = read(0x1a3be4u, entry_stack + 8u); // destination
    mark(0x1a3be8u);
    gp[ecx] = flags.logic(gp[ecx] & 0x3fffffffu, 4);
    push(0x1a3beeu, gp[ecx]);
    push(0x1a3befu, gp[eax]);
    push(0x1a3bf0u, gp[esi]);
    push(0x1a3bf1u, 0x1a3bf6u);
    dispatch(state, 0x1aab20u, 0x1a3bf1u);

    mark(0x1a3bf6u);
    gp[esi] = state.pop();
    mark(0x1a3bf7u);
    gp[ebx] = state.pop();
    mark(0x1a3bf8u);
    state.pop();
    gp[esp] += 24u;
}

} // namespace halo2::native_campaign_cache_read_submission_tu15

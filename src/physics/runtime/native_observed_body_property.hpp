#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"

namespace halo2::native_observed_body_property {

// 318A90 / 31C5E0. Search the Havok body's key/value properties, then
// append a missing key through the array's original reserve owner.
template<class State, class Reserve>
void add(State &state, Reserve reserve) {
    using namespace physics_step_detail;
    auto &index = state.gp[0], &body = state.gp[1], &count = state.gp[2];
    auto &key = state.gp[3], &stack = state.gp[4], &entry = state.gp[6], &value = state.gp[7];
    auto &flags = state.flags;
    const bool title = state.image == SourcePhysicsContactImage::TitleUpdate15;
    const auto pc = title && state.selected_observation_pcs ? 0x31c5e0u : 0x318a90u;
    const auto at = [&](unsigned offset) {
        if (state.services.instruction) state.services.instruction(pc + offset);
    };
    const auto read = [&](unsigned offset, std::uint32_t address) {
        at(offset);
        return r(state.memory, address, 4u);
    };
    const auto push = [&](unsigned offset, std::uint32_t word) {
        at(offset);
        native_crt_stack::push(state, pc + offset, word);
    };
    const auto pop = [&](unsigned offset) {
        at(offset);
        return state.pop();
    };
    const auto store = [&](unsigned offset, std::uint32_t address, std::uint32_t word) {
        at(offset);
        w(state.memory, state.observe, pc + offset, address, 4u, word);
    };
    const auto finish = [&] {
        value = pop(0x4fu);
        entry = pop(0x50u);
        key = pop(0x51u);
        pop(0x52u);
        stack += 8u;
    };

    count = read(0x00u, body + 0x34u);
    push(0x03u, key);
    key = read(0x04u, stack + 8u);
    push(0x08u, entry);
    at(0x09u); index = flags.logic(0u, 4u);
    at(0x0bu); flags.logic(count, 4u);
    push(0x0du, value);
    at(0x0eu);
    if (!flags.zf && flags.sf == flags.of) {
        entry = read(0x10u, body + 0x30u);
        do {
            flags.minus(read(0x13u, entry), key, 4u);
            at(0x15u);
            if (flags.zf) {
                finish();
                return;
            }
            at(0x17u); index = flags.increment(index, 4u, false);
            at(0x18u); entry = flags.plus(entry, 8u, 4u);
            at(0x1bu); flags.minus(index, count, 4u);
            at(0x1du);
        } while (flags.sf != flags.of);
    }

    index = read(0x1fu, body + 0x38u);
    value = read(0x22u, stack + 20u);
    at(0x26u); entry = body + 0x30u;
    body = read(0x29u, entry + 4u);
    at(0x2cu); index = flags.logic(index & 0x7fffffffu, 4u);
    at(0x31u); flags.minus(body, index, 4u);
    at(0x33u);
    if (flags.zf) {
        push(0x35u, 8u);
        push(0x37u, entry);
        push(0x38u, title ? 0x31c61du : 0x318acdu);
        reserve(state);
        at(0x3du); stack = flags.plus(stack, 8u, 4u);
    }

    // Reserve and preceding writes can replace the backing or alter its count.
    body = read(0x40u, entry + 4u);
    count = read(0x43u, entry);
    store(0x45u, count + body * 8u, key);
    store(0x48u, count + body * 8u + 4u, value);
    at(0x4cu);
    const auto next = flags.increment(r(state.memory, entry + 4u, 4u), 4u, false);
    w(state.memory, state.observe, pc + 0x4cu, entry + 4u, 4u, next);
    finish();
}

} // namespace halo2::native_observed_body_property

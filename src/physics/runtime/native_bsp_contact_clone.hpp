#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_bsp_contact_clone {

template<class Port, class State>
void update_counter(Port &port, State &state, std::uint32_t pc, std::uint32_t address, bool decrement = false) {
    const auto value = port.read(pc, address, 4u);
    auto after = state.flags;
    const auto updated = after.increment(value, 4u, decrement);
    if (state.observe) {
        const SourcePhysicsContactRecordObserver committed = [&](const auto &record) {
            state.flags = after;
            state.observe(record);
        };
        physics_step_detail::w(state.memory, committed, pc, address, 4u, updated);
    } else {
        physics_step_detail::w(state.memory, state.observe, pc, address, 4u, updated);
        state.flags = after;
    }
}

// Each layer owns 512 contact chains. Insertion publishes the new head only
// after setting its links and updating the previous head's backlink.
template<bool Literal, class State>
void insert_head(State &state) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &registers = state.gp;
    auto &flags = state.flags;
    auto &row = registers[eax];
    auto &previous = registers[ecx];
    auto &data = registers[ebp];
    auto &head = registers[esi];
    const auto signed_word = [](std::uint32_t value) {
        return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(value)));
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        port.at(pc);
        native_crt_stack::push(state, pc, value);
    };

    port.at(0x17fc90u); row = signed_word(registers[edx]);
    port.at(0x17fc93u); row = flags.shift(row, 9u, 4u);
    port.at(0x17fc96u); previous = signed_word(registers[ebx]);
    port.at(0x17fc99u); row = flags.plus(row, previous, 4u);
    previous = port.read(0x17fc9bu, 0x4f721cu, 4u);
    push(0x17fca1u, data);
    data = port.read(0x17fca2u, 0x4f7220u, 4u);
    push(0x17fca8u, head);
    port.at(0x17fca9u); head = previous + 4u * row;
    previous = port.read(0x17fcacu, head, 4u);

    port.at(0x17fcaeu); row = registers[edi];
    port.at(0x17fcb0u); row = flags.logic(row & 0xffffu, 4u);
    port.at(0x17fcb5u); row = flags.shift(row, 6u, 4u);
    row = flags.plus(row, port.read(0x17fcb8u, data + 0x44u, 4u), 4u);
    port.at(0x17fcbbu); flags.minus(previous, 0xffffffffu, 4u);
    port.store(0x17fcbeu, row + 0x30u, 4u, 0xffffffffu);
    port.store(0x17fcc5u, row + 0x34u, 4u, previous);
    port.store(0x17fcc8u, row + 0x0au, 2u, registers[ebx]);
    port.store(0x17fcccu, row + 3u, 1u, registers[edx]);
    port.store(0x17fccfu, row + 8u, 2u, 0xffffu);
    port.at(0x17fcd5u);
    if (!flags.zf) {
        registers[edx] = port.read(0x17fcd7u, data + 0x44u, 4u);
        port.at(0x17fcdau); previous = flags.logic(previous & 0xffffu, 4u);
        port.at(0x17fce0u); previous = flags.shift(previous, 6u, 4u);
        port.store(0x17fce3u, registers[edx] + previous + 0x30u, 4u, registers[edi]);
    }
    port.store(0x17fce7u, head, 4u, registers[edi]);
    head = port.pop(0x17fce9u);
    data = port.pop(0x17fceau);
    port.ret(0x17fcebu, 0u);
}

// 17FF90 duplicates a 64-byte surface contact while retaining the new
// datum's salt. Its two driver counters and insertion use the original pool.
template<bool Literal, class State, class Allocate, class Insert>
void duplicate(State &state, Allocate allocate, Insert insert) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    const auto at = [&](std::uint32_t pc) { port.at(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        return port.read(pc, address, width);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc, value);
    };
    g[edx] = read(0x17ff90u, 0x4f7220u);
    push(0x17ff96u, g[ebp]);
    push(0x17ff97u, 0x17ff9cu);
    allocate(state);
    at(0x17ff9cu); g[ebp] = g[eax];
    at(0x17ff9eu); flags.minus(g[ebp], 0xffffffffu, 4u);
    at(0x17ffa1u);
    if (!flags.zf) {
        g[ecx] = read(0x17ffa3u, g[edx] + 0x44u);
        g[edx] = read(0x17ffa6u, stack + 12u);
        at(0x17ffaau); g[eax] = flags.logic(g[eax] & 0xffffu, 4u);
        at(0x17ffafu); g[edx] = flags.logic(g[edx] & 0xffffu, 4u);
        push(0x17ffb5u, g[ebx]);
        at(0x17ffb6u); g[eax] = flags.shift(g[eax], 6u, 4u);
        state.set(ebx, read(0x17ffb9u, g[eax] + g[ecx], 2u), 2u);
        at(0x17ffbdu); g[eax] = flags.plus(g[eax], g[ecx], 4u);
        push(0x17ffbfu, g[esi]);
        at(0x17ffc0u); g[edx] = flags.shift(g[edx], 6u, 4u);
        at(0x17ffc3u); g[edx] = flags.plus(g[edx], g[ecx], 4u);
        push(0x17ffc5u, g[edi]);
        at(0x17ffc6u); g[edi] = g[eax];
        at(0x17ffc8u); g[ecx] = 16u;
        at(0x17ffcdu); g[esi] = g[edx];
        port.copy_cells(0x17ffcfu, 4u);
        g[ecx] = read(0x17ffd1u, stack + 0x18u);
        port.store(0x17ffd5u, g[eax], 2u, g[ebx]);
        port.store(0x17ffd8u, g[eax] + 0x38u, 4u, g[ecx]);
        port.store(0x17ffdbu, g[eax] + 0x3cu, 4u, 0xffffffffu);
        flags.logic(read(0x17ffe2u, g[edx] + 2u, 1u) & 2u, 1u);
        g[eax] = read(0x17ffe6u, 0x4f721cu);
        at(0x17ffebu);
        if (!flags.zf) update_counter(port, state, 0x17ffedu, g[eax] + 0x3808u);
        flags.logic(read(0x17fff3u, g[edx] + 2u, 1u) & 1u, 1u);
        at(0x17fff7u);
        if (!flags.zf) update_counter(port, state, 0x17fff9u, g[eax] + 0x3804u);
        const auto layer = std::bit_cast<std::int8_t>(std::uint8_t(read(0x17ffffu, g[edx] + 3u, 1u)));
        state.set(edx, std::uint32_t(std::int32_t(layer)), 2u);
        g[ebx] = read(0x180004u, stack + 0x14u);
        at(0x180008u); g[edi] = g[ebp];
        push(0x18000au, 0x18000fu);
        insert(state);
        g[edi] = port.pop(0x18000fu);
        g[esi] = port.pop(0x180010u);
        at(0x180011u); g[eax] = g[ebp];
        g[ebx] = port.pop(0x180013u);
    }
    g[ebp] = port.pop(0x180014u);
    port.ret(0x180015u, 8u);
}

} // namespace halo2::native_bsp_contact_clone

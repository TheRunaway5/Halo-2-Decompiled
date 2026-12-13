#pragma once

#include "physics/runtime/native_bsp_contact_clone.hpp"

namespace halo2::native_bsp_contact_create {

// Creates one contact in the current pool, updates the owning object and
// retention counters, then joins the original layer and bucket chain.
template<bool Literal, class State, class Invoke>
void create(State &state, Invoke invoke) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &record = g[eax];
    auto &offset = g[ecx];
    auto &source = g[esi];
    auto &handle = g[edi];
    const auto at = [&](std::uint32_t pc) { port.at(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        return port.read(pc, address, width);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc, value);
    };
    const auto call = [&](std::uint32_t pc, std::uint32_t resume, std::uint32_t target) {
        push(pc, resume);
        invoke(state, target, pc);
    };
    const auto inc = [&](std::uint32_t pc, std::uint32_t field) {
        native_bsp_contact_clone::update_counter(port, state, pc, source + field);
    };

    push(0x17fe30u, g[ebx]);
    push(0x17fe31u, g[ebp]);
    g[ebp] = read(0x17fe32u, 0x4f7220u);
    push(0x17fe38u, source);
    push(0x17fe39u, handle);
    at(0x17fe3au); g[edx] = g[ebp];
    at(0x17fe3cu); source = record;
    at(0x17fe3eu); g[ebx] = offset;
    call(0x17fe40u, 0x17fe45u, 0x16e6a0u);
    at(0x17fe45u); handle = record;
    at(0x17fe47u); flags.minus(handle, 0xffffffffu, 4u);
    at(0x17fe4au);
    if (flags.zf) {
        at(0x17ff57u); flags.minus(g[ebx], 0xffffffffu, 4u);
        at(0x17ff5au);
        if (!flags.zf) {
            at(0x17ff5cu); g[ebx] = flags.logic(g[ebx] & 0xffffu, 4u);
            at(0x17ff62u);
            bool in_range = true;
            if (flags.sf != flags.of) {
                at(0x17ff64u); record = flags.logic(0u, 4u);
                at(0x17ff66u);
                in_range = false;
            } else {
                at(0x17ff68u); flags.minus(g[ebx], 0x3ffu, 4u);
                at(0x17ff6eu);
                if (!flags.zf && flags.sf == flags.of) {
                    at(0x17ff70u); record = 0x3ffu;
                    in_range = false;
                }
            }
            if (!in_range) {
                at(0x17ff75u); flags.minus(record, g[ebx], 4u);
                at(0x17ff77u);
                in_range = flags.zf;
            }
            if (in_range) port.store(0x17ff79u, 0x4d4fb8u + 4u * g[ebx], 4u, 0xffffffffu);
        }
        at(0x17ff84u); record = handle;
        handle = port.pop(0x17ff86u);
        source = port.pop(0x17ff87u);
        g[ebp] = port.pop(0x17ff88u);
        g[ebx] = port.pop(0x17ff89u);
        port.ret(0x17ff8au, 12u);
        return;
    }

    record = read(0x17fe50u, g[ebp] + 0x44u);
    at(0x17fe53u); offset = handle;
    at(0x17fe55u); offset = flags.logic(offset & 0xffffu, 4u);
    at(0x17fe5bu); offset = flags.shift(offset, 6u, 4u);
    at(0x17fe5eu); record = flags.plus(record, offset, 4u);
    port.store(0x17fe60u, record + 4u, 4u, g[ebx]);
    at(0x17fe63u); state.set(ebx, flags.logic(0u, 1u), 1u);
    at(0x17fe65u); flags.minus(source, 0xffffffffu, 4u);
    at(0x17fe68u);
    if (flags.zf) {
        source = read(0x17fe9fu, 0x4f721cu);
        port.store(0x17fea5u, record + 0x38u, 4u, handle);
        at(0x17fea8u); state.set(ebx, 1u, 1u);
    } else {
        port.store(0x17fe6au, record + 0x38u, 4u, source);
        g[edx] = read(0x17fe6du, g[ebp] + 0x44u);
        at(0x17fe70u); source = flags.logic(source & 0xffffu, 4u);
        at(0x17fe76u); source = flags.shift(source, 6u, 4u);
        flags.logic(read(0x17fe79u, source + g[edx] + 2u, 1u) & 1u, 1u);
        source = read(0x17fe7eu, 0x4f721cu);
        state.set(edx, read(0x17fe84u, record + 2u, 1u), 1u);
        at(0x17fe87u);
        if (flags.zf) {
            at(0x17fe97u); state.set(edx, flags.logic(g[edx] & 0xfeu, 1u), 1u);
            port.store(0x17fe9au, record + 2u, 1u, g[edx]);
            at(0x17fe9du);
        } else {
            at(0x17fe89u); state.set(edx, flags.logic((g[edx] & 0xffu) | 1u, 1u), 1u);
            port.store(0x17fe8cu, record + 2u, 1u, g[edx]);
            inc(0x17fe8fu, 0x3804u);
            at(0x17fe95u);
        }
    }
    port.store(0x17feaau, record + 0x3cu, 4u, 0xffffffffu);
    g[edx] = read(0x17feb1u, g[ebp] + 0x44u);
    at(0x17feb4u); g[edx] = flags.plus(g[edx], offset, 4u);
    flags.minus(read(0x17feb6u, g[edx] + 0x38u), handle, 4u);
    at(0x17feb9u);
    if (flags.zf) {
        offset = read(0x17febbu, g[edx] + 4u);
        at(0x17febeu); offset = flags.logic(offset & 0xffffu, 4u);
        port.store(0x17fec4u, 0x4d4fb8u + 4u * offset, 4u, handle);
    }

    state.set(ecx, read(0x17fecbu, stack + 0x1cu, 1u), 1u);
    at(0x17fecfu); flags.logic(offset & 0xffu, 1u);
    at(0x17fed1u);
    if (!flags.zf) {
        port.store(0x17fed3u, record + 2u, 1u, 2u);
        inc(0x17fed7u, 0x3808u);
        at(0x17feddu);
    } else {
        g[edx] = read(0x17fedfu, 0x4f3cd8u);
        offset = read(0x17fee5u, g[edx] + 4u);
        at(0x17fee8u); offset = flags.product(offset, 0x19660du);
        at(0x17feeeu); offset = flags.plus(offset, 0x3c6ef35fu, 4u);
        port.store(0x17fef4u, g[edx] + 4u, 4u, offset);
        at(0x17fef7u); offset = flags.right(offset, 16u, 4u, false);
        at(0x17fefau); offset = flags.product(offset, 100u);
        at(0x17fefdu); flags.minus(offset, 0x9fff6u, 4u);
        at(0x17ff03u);
        bool retain = flags.sf != flags.of;
        if (retain) {
            at(0x17ff05u); flags.logic(g[ebx] & 0xffu, 1u);
            at(0x17ff07u); retain = !flags.zf;
        }
        if (retain) {
            port.store(0x17ff09u, record + 2u, 1u, 1u);
            inc(0x17ff0du, 0x3804u);
            at(0x17ff13u);
        } else {
            port.store(0x17ff15u, record + 2u, 1u, 0u);
        }
    }

    flags.minus(read(0x17ff19u, source + 0x3804u), 0x100u, 4u);
    at(0x17ff23u);
    if (!flags.zf && flags.sf == flags.of) {
        call(0x17ff25u, 0x17ff2au, 0x17fcf0u);
        at(0x17ff2au); flags.logic(record & 0xffu, 1u);
        at(0x17ff2cu);
        if (flags.zf) {
            at(0x17ff2eu); record = handle;
            at(0x17ff30u); g[edx] = g[ebp];
            call(0x17ff32u, 0x17ff37u, 0x16e8a0u);
            handle = port.pop(0x17ff37u);
            source = port.pop(0x17ff38u);
            g[ebp] = port.pop(0x17ff39u);
            at(0x17ff3au); record = flags.logic(0xffffffffu, 4u);
            g[ebx] = port.pop(0x17ff3du);
            port.ret(0x17ff3eu, 12u);
            return;
        }
    }
    g[edx] = read(0x17ff41u, stack + 0x18u);
    g[ebx] = read(0x17ff45u, stack + 0x14u);
    call(0x17ff49u, 0x17ff4eu, 0x17fc90u);
    at(0x17ff4eu); record = handle;
    handle = port.pop(0x17ff50u);
    source = port.pop(0x17ff51u);
    g[ebp] = port.pop(0x17ff52u);
    g[ebx] = port.pop(0x17ff53u);
    port.ret(0x17ff54u, 12u);
}

} // namespace halo2::native_bsp_contact_create

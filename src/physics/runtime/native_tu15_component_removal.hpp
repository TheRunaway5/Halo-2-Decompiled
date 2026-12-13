#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_component_removal {

// 315D60 / 315DA0 remove a matching listener from two parallel object
// arrays. The original miss route writes the sentinel cell before the array.
template<bool Literal, std::uint32_t Entry, std::uint32_t Array, class State>
void remove_listener(State &state) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &flags = state.flags;
    const auto at = [&](unsigned offset) { port.at(Entry + offset); };
    const auto read = [&](unsigned offset, std::uint32_t address) {
        return port.read(Entry + offset, address, 4u);
    };
    const auto push = [&](unsigned offset, std::uint32_t value) {
        at(offset);
        native_crt_stack::push(state, Entry + offset, value);
    };

    push(0x00u, g[esi]);
    g[esi] = read(0x01u, g[ecx] + Array + 4u);
    at(0x04u); g[eax] = flags.logic(0, 4u);
    at(0x06u); flags.logic(g[esi], 4u);
    push(0x08u, g[edi]);
    at(0x09u);
    if (!flags.zf && flags.sf == flags.of) {
        g[edx] = read(0x0bu, g[ecx] + Array);
        g[edi] = read(0x0eu, g[esp] + 0xcu);
        do {
            flags.minus(read(0x12u, g[edx]), g[edi], 4u);
            at(0x14u);
            if (flags.zf) {
                g[ecx] = read(0x30u, g[ecx] + Array);
                g[edi] = port.pop(Entry + 0x33u);
                g[esi] = port.pop(Entry + 0x34u);
                port.store(Entry + 0x35u, g[ecx] + g[eax] * 4u, 4u, 0);
                port.ret(Entry + 0x3cu, 4u);
                return;
            }
            at(0x16u); g[eax] = flags.increment(g[eax], 4u, false);
            at(0x17u); g[edx] = flags.plus(g[edx], 4u, 4u);
            at(0x1au); flags.minus(g[eax], g[esi], 4u);
            at(0x1cu);
        } while (flags.sf != flags.of);
    }
    g[edx] = read(0x1eu, g[ecx] + Array);
    g[edi] = port.pop(Entry + 0x21u);
    at(0x22u); g[eax] = flags.logic(0xffffffffu, 4u);
    g[esi] = port.pop(Entry + 0x25u);
    port.store(Entry + 0x26u, g[edx] + g[eax] * 4u, 4u, 0);
    port.ret(Entry + 0x2du, 4u);
}

// 1D9510 removes constraints, listeners, references and phantoms from a
// physics component. The callbacks retain the owning World or LiveSupport
// path and each original child return frame.
template<bool Literal, class State, class Child>
void remove(State &state, Child child) {
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    auto &component = g[edi];
    auto &stack = g[esp];
    constexpr std::uint32_t world = 0x52be48u, listener = 0x52d880u, object_headers = 0x4ecbd0u;
    const auto at = [&](std::uint32_t pc) { p.at(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        return p.read(pc, address, width);
    };
    const auto store = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        p.store(pc, address, 4u, value);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc, value);
    };
    const auto invoke = [&](std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        push(pc, next);
        child(state, target, pc);
    };
    const auto call_virtual = [&](std::uint32_t pc, std::uint32_t next, unsigned slot) {
        at(pc);
        const auto target = physics_step_detail::r(state.memory, g[edx] + slot, 4u);
        native_crt_stack::push(state, pc, next);
        child(state, target, pc);
    };
    const auto test = [&](std::uint32_t pc, std::uint32_t value, unsigned width = 4u) {
        at(pc); flags.logic(value, width);
    };
    const auto cmp = [&](std::uint32_t pc, std::uint32_t a, std::uint32_t b) {
        at(pc); flags.minus(a, b, 4u);
    };
    const auto less = [&] { return flags.sf != flags.of; };

    at(0x1d9510u); stack = flags.minus(stack, 12u, 4u);
    push(0x1d9513u, g[ebx]);
    push(0x1d9514u, g[ebp]);
    push(0x1d9515u, g[esi]);
    push(0x1d9516u, component);
    at(0x1d9517u); component = g[ecx];
    g[eax] = read(0x1d9519u, component + 0x80u);
    at(0x1d951fu); g[esi] = flags.logic(0, 4u);
    test(0x1d9521u, g[eax]);
    at(0x1d9523u);
    if (!flags.zf && !less()) {
        at(0x1d9525u); g[ebx] = flags.logic(0, 4u);
        do {
            g[eax] = read(0x1d9527u, component + 0x7cu);
            g[ecx] = read(0x1d952au, g[ebx] + g[eax] + 8u);
            push(0x1d952eu, g[ecx]);
            g[ecx] = read(0x1d952fu, world);
            at(0x1d9535u); g[edx] = stack + 0x16u;
            push(0x1d9539u, g[edx]);
            invoke(0x1d953au, 0x1d953fu, 0x316aa0u);
            g[eax] = read(0x1d953fu, component + 0x80u);
            at(0x1d9545u); g[esi] = flags.increment(g[esi], 4u, false);
            at(0x1d9546u); g[ebx] = flags.plus(g[ebx], 12u, 4u);
            cmp(0x1d9549u, g[esi], g[eax]);
            at(0x1d954bu);
        } while (less());
    }

    g[eax] = read(0x1d954du, component + 0x74u);
    at(0x1d9550u); g[ebx] = flags.logic(0, 4u);
    test(0x1d9552u, g[eax]);
    at(0x1d9554u);
    if (!flags.zf && !less()) {
        at(0x1d9556u); g[ebp] = flags.logic(0, 4u);
        at(0x1d9558u);
        do {
            g[eax] = read(0x1d9560u, component + 0x70u);
            g[ecx] = read(0x1d9563u, listener);
            g[esi] = read(0x1d9569u, g[eax] + g[ebp] + 0x40u);
            push(0x1d956du, g[ecx]);
            at(0x1d956eu); g[ecx] = g[esi];
            invoke(0x1d9570u, 0x1d9575u, 0x315d60u);
            flags.logic(read(0x1d9575u, component + 4u, 1u) & 1u, 1u);
            at(0x1d9579u);
            if (!flags.zf) {
                state.set(eax, read(0x1d957bu, g[esi] + 0x40u, 1u), 1u);
                test(0x1d957eu, g[eax] & 0xffu, 1u);
                at(0x1d9580u);
                if (flags.zf) {
                    g[ecx] = read(0x1d9582u, g[esi] + 0x3cu);
                    g[edx] = read(0x1d9585u, g[ecx]);
                    call_virtual(0x1d9587u, 0x1d958au, 0x18u);
                    cmp(0x1d958au, g[eax], 6u);
                    at(0x1d958du);
                    if (!flags.zf) {
                        g[eax] = read(0x1d958fu, listener);
                        test(0x1d9594u, g[eax]);
                        at(0x1d9596u);
                        if (flags.zf) {
                            at(0x1d959du); g[eax] = flags.logic(0, 4u);
                        } else {
                            at(0x1d9598u); g[eax] = flags.plus(g[eax], 4u, 4u);
                            at(0x1d959bu);
                        }
                        push(0x1d959fu, g[eax]);
                        at(0x1d95a0u); g[ecx] = g[esi];
                        invoke(0x1d95a2u, 0x1d95a7u, 0x315da0u);
                    }
                }
            }
            g[ecx] = read(0x1d95a7u, 0x48b868u);
            at(0x1d95adu); g[ecx] = flags.increment(g[ecx], 4u, true);
            push(0x1d95aeu, g[esi]);
            at(0x1d95afu); g[eax] = stack + 0x17u;
            store(0x1d95b3u, 0x48b868u, g[ecx]);
            g[ecx] = read(0x1d95b9u, world);
            push(0x1d95bfu, g[eax]);
            invoke(0x1d95c0u, 0x1d95c5u, 0x3198a0u);
            invoke(0x1d95c5u, 0x1d95cau, 0x282c10u);
            g[eax] = read(0x1d95cau, component + 0x74u);
            at(0x1d95cdu); g[ebx] = flags.increment(g[ebx], 4u, false);
            at(0x1d95ceu); g[ebp] = flags.plus(g[ebp], 0x60u, 4u);
            cmp(0x1d95d1u, g[ebx], g[eax]);
            at(0x1d95d3u);
        } while (less());
    }

    g[ecx] = read(0x1d95d5u, component + 0x94u);
    test(0x1d95dbu, g[ecx]);
    at(0x1d95ddu);
    if (!flags.zf) {
        g[eax] = read(0x1d95e3u, component + 8u);
        g[ebx] = read(0x1d95e6u, object_headers);
        g[ecx] = read(0x1d95ecu, g[ecx] + 4u);
        at(0x1d95efu); g[eax] = flags.logic(g[eax] & 0xffffu, 4u);
        at(0x1d95f4u); g[edx] = g[eax] * 3u;
        g[eax] = read(0x1d95f7u, g[ebx] + 0x44u);
        g[edx] = read(0x1d95fau, g[eax] + g[edx] * 4u + 8u);
        g[edx] = read(0x1d95feu, g[edx]);
        g[eax] = read(0x1d9600u, 0x4f0414u);
        const auto tag_data = [&](std::uint32_t index, std::uint32_t scale, std::uint32_t lookup) {
            at(index); g[edx] = flags.logic(g[edx] & 0xffffu, 4u);
            at(scale); g[edx] = flags.shift(g[edx], 4u, 4u);
            g[edx] = read(lookup, g[eax] + g[edx] + 8u);
        };
        tag_data(0x1d9605u, 0x1d960bu, 0x1d960eu);
        g[edx] = read(0x1d9612u, g[edx] + 0x38u);
        tag_data(0x1d9615u, 0x1d961bu, 0x1d961eu);
        g[edx] = read(0x1d9622u, g[edx] + 0x24u);
        tag_data(0x1d9625u, 0x1d962bu, 0x1d962eu);
        at(0x1d9632u); g[ecx] = flags.increment(g[ecx], 4u, true);
        store(0x1d9633u, stack + 0x18u, g[edx]);
        store(0x1d9637u, stack + 0x14u, g[ecx]);
        at(0x1d963bu);
        if (!flags.sf) {
            at(0x1d9641u);
            for (;;) {
                g[eax] = read(0x1d9650u, component + 0x94u);
                g[eax] = read(0x1d9656u, g[eax]);
                at(0x1d9658u); g[ebp] = g[eax] + g[ecx] * 8u;
                g[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(read(0x1d965bu, g[ebp], 1u)))));
                at(0x1d965fu); g[ecx] = g[eax] * 3u;
                g[eax] = read(0x1d9662u, g[edx] + 0x44u);
                g[esi] = sx16(read(0x1d9665u, g[eax] + g[ecx] * 4u + 8u, 2u));
                g[ecx] = read(0x1d966au, g[edx] + 0x2cu);
                at(0x1d966du); g[esi] = flags.product(g[esi], 0x68u);
                g[edx] = read(0x1d9670u, g[ebp] + 4u);
                at(0x1d9673u); g[esi] = flags.plus(g[esi], g[ecx], 4u);
                cmp(0x1d9675u, g[edx], 0xffffffffu);
                at(0x1d9678u);
                if (!flags.zf) {
                    const auto wake = [&] {
                        g[eax] = read(0x1d967eu, g[ebx] + 0x38u);
                        at(0x1d9681u); g[ecx] = g[edx];
                        at(0x1d9683u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4u);
                        cmp(0x1d9689u, g[ecx], g[eax]);
                        at(0x1d968bu);
                        if (!less()) return;
                        g[eax] = read(0x1d9691u, g[ebx] + 0x24u);
                        at(0x1d9694u); g[eax] = flags.product(g[eax], g[ecx]);
                        g[eax] = flags.plus(g[eax], read(0x1d9697u, g[ebx] + 0x44u), 4u);
                        state.set(ecx, read(0x1d969au, g[eax], 2u), 2u);
                        test(0x1d969du, g[ecx] & 0xffffu, 2u);
                        at(0x1d96a0u);
                        if (flags.zf) return;
                        at(0x1d96a2u); g[ebx] = g[edx];
                        at(0x1d96a4u); g[ecx] = sx16(g[ecx]);
                        at(0x1d96a7u); g[ebx] = flags.right(g[ebx], 16u, 4u, true);
                        cmp(0x1d96aau, g[ecx], g[ebx]);
                        at(0x1d96acu);
                        if (!flags.zf) return;
                        state.set(ecx, read(0x1d96aeu, g[eax] + 3u, 1u), 1u);
                        at(0x1d96b1u); g[ebx] = 1u;
                        at(0x1d96b6u); g[ebx] = flags.shift(g[ebx], g[ecx] & 0xffu, 4u);
                        test(0x1d96b8u, g[ebx]);
                        at(0x1d96bau);
                        if (flags.zf) return;
                        g[ecx] = read(0x1d96bcu, g[eax] + 8u);
                        test(0x1d96bfu, g[ecx]);
                        at(0x1d96c1u);
                        if (flags.zf) return;
                        push(0x1d96c3u, g[edx]);
                        at(0x1d96c4u); state.set(edx, flags.logic(0, 1u), 1u);
                        invoke(0x1d96c6u, 0x1d96cbu, 0xbbbc0u);
                        flags.logic(read(0x1d96cbu, g[esi]) & 0x1000000u, 4u);
                        at(0x1d96d1u);
                        if (flags.zf) return;
                        g[eax] = read(0x1d96d3u, g[ebp] + 4u);
                        at(0x1d96d6u); g[eax] = flags.logic(g[eax] & 0xffffu, 4u);
                        at(0x1d96dbu); g[edx] = g[eax] * 3u;
                        g[eax] = read(0x1d96deu, object_headers);
                        g[ecx] = read(0x1d96e3u, g[eax] + 0x44u);
                        at(0x1d96e6u); g[eax] = g[ecx] + g[edx] * 4u;
                        state.set(ecx, read(0x1d96e9u, g[eax] + 3u, 1u), 1u);
                        at(0x1d96ecu); g[edx] = 1u;
                        at(0x1d96f1u); g[edx] = flags.shift(g[edx], g[ecx] & 0xffu, 4u);
                        test(0x1d96f3u, g[edx] & 1u, 1u);
                        at(0x1d96f6u);
                        if (flags.zf) return;
                        g[eax] = read(0x1d96f8u, g[eax] + 8u);
                        flags.minus(read(0x1d96fbu, g[eax] + 0x3dcu, 1u), 1u, 1u);
                        at(0x1d9702u);
                        if (!flags.zf) return;
                        g[ecx] = read(0x1d9704u, g[eax] + 0x3e4u);
                        flags.minus(g[ecx], read(0x1d970au, component + 8u), 4u);
                        at(0x1d970du);
                        if (flags.zf) store(0x1d970fu, g[eax] + 0x3e4u, 0xffffffffu);
                    };
                    wake();
                }
                g[ecx] = read(0x1d9719u, stack + 0x14u);
                at(0x1d971du); g[ecx] = flags.increment(g[ecx], 4u, true);
                store(0x1d971eu, stack + 0x14u, g[ecx]);
                at(0x1d9722u);
                if (flags.sf) break;
                g[ebx] = read(0x1d9643u, object_headers);
                g[edx] = read(0x1d9649u, stack + 0x18u);
                at(0x1d964du);
            }
        }
        g[edx] = read(0x1d9728u, component + 0x94u);
        store(0x1d972eu, g[edx] + 4u, 0);
    }

    flags.logic(read(0x1d9735u, component + 4u, 1u) & 1u, 1u);
    at(0x1d9739u);
    if (!flags.zf) {
        at(0x1d973bu);
        for (;;) {
            g[eax] = read(0x1d9740u, component + 0x20u);
            cmp(0x1d9743u, g[eax], 0xffffffffu);
            at(0x1d9746u);
            if (flags.zf) break;
            g[ecx] = read(0x1d9748u, 0x52d690u);
            g[edx] = read(0x1d974eu, g[ecx] + 0x44u);
            at(0x1d9751u); g[eax] = flags.logic(g[eax] & 0xffffu, 4u);
            at(0x1d9756u); g[eax] = flags.shift(g[eax], 6u, 4u);
            g[ecx] = sx16(read(0x1d9759u, g[eax] + g[edx] + 2u, 2u));
            at(0x1d975eu); g[eax] = flags.plus(g[eax], g[edx], 4u);
            test(0x1d9760u, g[ecx]);
            at(0x1d9762u);
            if (flags.zf) break;
            g[eax] = read(0x1d9764u, g[eax] + 4u);
            push(0x1d9767u, g[eax]);
            invoke(0x1d9768u, 0x1d976du, 0x22d0a0u);
            at(0x1d976du);
        }
        g[eax] = read(0x1d976fu, component + 0x90u);
        test(0x1d9775u, g[eax]);
        at(0x1d9777u);
        if (!flags.sf) {
            g[ecx] = read(0x1d9779u, 0x48c938u);
            g[edx] = read(0x1d977fu, g[ecx]);
            at(0x1d9781u); g[eax] = flags.logic(g[eax] & 0x7fffffffu, 4u);
            at(0x1d9786u); g[eax] *= 9u;
            push(0x1d9789u, 0x12u);
            at(0x1d978bu); g[eax] = flags.shift(g[eax], 3u, 4u);
            push(0x1d978eu, g[eax]);
            g[eax] = read(0x1d978fu, component + 0x88u);
            push(0x1d9795u, g[eax]);
            call_virtual(0x1d9796u, 0x1d9799u, 0x14u);
        }
        store(0x1d9799u, component + 0x88u, 0);
        store(0x1d97a3u, component + 0x8cu, 0);
        store(0x1d97adu, component + 0x90u, 0x80000000u);
    }
    const auto remove_phantom = [&](unsigned offset, std::uint32_t get, std::uint32_t test_pc, std::uint32_t branch,
                                    std::uint32_t get_world, std::uint32_t arg, std::uint32_t call,
                                    std::uint32_t resume) {
        g[eax] = read(get, component + offset);
        test(test_pc, g[eax]);
        at(branch);
        if (flags.zf) return;
        g[ecx] = read(get_world, world);
        push(arg, g[eax]);
        invoke(call, resume, 0x318680u);
    };
    remove_phantom(0x98u, 0x1d97b7u, 0x1d97bdu, 0x1d97bfu, 0x1d97c1u, 0x1d97c7u, 0x1d97c8u, 0x1d97cdu);
    remove_phantom(0x9cu, 0x1d97cdu, 0x1d97d3u, 0x1d97d5u, 0x1d97d7u, 0x1d97ddu, 0x1d97deu, 0x1d97e3u);
    constexpr auto flag_site = 0x1d97e3u;
    const auto address = component + 4u;
    auto after = flags;
    const auto value = after.logic(read(flag_site, address) & ~0x20u, 4u);
    if (state.observe) {
        const SourcePhysicsContactRecordObserver committed = [&](const auto &record) {
            flags = after;
            state.observe(record);
        };
        physics_step_detail::w(state.memory, committed, flag_site, address, 4u, value);
    } else {
        physics_step_detail::w(state.memory, state.observe, flag_site, address, 4u, value);
        flags = after;
    }
    component = p.pop(0x1d97e7u);
    g[esi] = p.pop(0x1d97e8u);
    g[ebp] = p.pop(0x1d97e9u);
    g[ebx] = p.pop(0x1d97eau);
    at(0x1d97ebu); stack = flags.plus(stack, 12u, 4u);
    p.ret(0x1d97eeu, 0u);
}

} // namespace halo2::native_tu15_component_removal

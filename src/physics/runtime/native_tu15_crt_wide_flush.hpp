#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_crt_descriptor_mode.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

template<bool Literal, SourcePhysicsContactImage Image, class State, class Route>
void flush_wide_character(State& state, Route route) {
    using namespace native_object_tick_detail::boundary;
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto stdout_stream = Address::data(0x46e680u, 0x4695c0u);
    constexpr auto stderr_stream = Address::data(0x46e6a0u, 0x4695e0u);
    constexpr auto descriptor_table = Address::data(0x573740u, 0x56b820u);
    constexpr auto invalid_descriptor = Address::data(0x46ea60u, 0x4699a0u);
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto load = [&](std::uint32_t site, unsigned reg, unsigned base, std::uint32_t offset) {
        at(site);
        g[reg] = read(g[base] + offset);
    };
    const auto store = [&](std::uint32_t site, unsigned base, std::uint32_t offset, unsigned reg,
                           unsigned width = 4) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, pc(site), g[base] + offset, width, g[reg]);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        at(site);
        native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto push_two = [&](std::uint32_t site) {
        at(site);
        native_crt_stack::push(state, pc(site), 2u);
    };
    const auto call = [&](std::uint32_t site, std::uint32_t continuation, std::uint32_t target) {
        at(site);
        native_crt_stack::push(state, pc(site), pc(continuation));
        port.enter(pc(target), [&](auto& current) { route(current, pc(target), pc(site)); });
    };
    const auto finish = [&] {
        g[esi] = port.pop(pc(0x3305b5u));
        g[ebx] = port.pop(pc(0x3305b6u));
        at(0x3305b7u);
        const auto frame = g[ebp];
        g[ebp] = read(frame);
        g[esp] = frame + 4u;
        port.ret(pc(0x3305b8u), 0u);
    };
    const auto reject = [&] {
        at(0x3305aau); g[eax] = flags.logic(g[eax] | 0x20u, 4);
        store(0x3305adu, esi, 0xcu, eax);
        at(0x3305b0u); g[eax] = 0xffffu;
        finish();
    };

    push(0x330491u, ebp);
    at(0x330492u); g[ebp] = g[esp];
    push(0x330494u, ecx);
    push(0x330495u, ebx);
    push(0x330496u, esi);
    load(0x330497u, esi, ebp, 0xcu);
    load(0x33049au, eax, esi, 0xcu);
    at(0x33049du); flags.logic(g[eax] & 0x82u, 1);
    load(0x33049fu, ecx, esi, 0x10u);
    store(0x3304a2u, ebp, 0xfffffffcu, ecx);
    at(0x3304a5u);
    if (flags.zf) {
        reject();
        return;
    }
    at(0x3304abu); flags.logic(g[eax] & 0x40u, 1);
    at(0x3304adu);
    if (!flags.zf) {
        reject();
        return;
    }
    at(0x3304b3u); g[ebx] = flags.logic(0u, 4);
    at(0x3304b5u); flags.logic(g[eax] & 1u, 1);
    at(0x3304b7u);
    if (!flags.zf) {
        at(0x3304b9u); flags.logic(g[eax] & 0x10u, 1);
        store(0x3304bbu, esi, 4u, ebx);
        at(0x3304beu);
        if (flags.zf) {
            reject();
            return;
        }
        load(0x3304c4u, edx, esi, 8u);
        at(0x3304c7u); g[eax] = flags.logic(g[eax] & ~1u, 4);
        store(0x3304cau, esi, 0u, edx);
        store(0x3304ccu, esi, 0xcu, eax);
    }

    load(0x3304cfu, eax, esi, 0xcu);
    at(0x3304d2u); g[eax] = flags.logic(g[eax] & ~0x10u, 4);
    at(0x3304d5u); g[eax] = flags.logic(g[eax] | 2u, 4);
    at(0x3304d8u); flags.logic(g[eax] & 0x10cu, 2);
    store(0x3304dcu, esi, 0xcu, eax);
    store(0x3304dfu, esi, 4u, ebx);
    store(0x3304e2u, ebp, 0xcu, ebx);
    at(0x3304e5u);
    if (flags.zf) {
        at(0x3304e7u); flags.minus(g[esi], stdout_stream, 4);
        at(0x3304edu);
        bool standard_stream = flags.zf;
        if (!standard_stream) {
            at(0x3304efu); flags.minus(g[esi], stderr_stream, 4);
            at(0x3304f5u); standard_stream = flags.zf;
        }
        bool need_buffer = true;
        if (standard_stream) {
            push(0x3304f7u, ecx);
            call(0x3304f8u, 0x3304fdu, 0x332274u);
            at(0x3304fdu); flags.logic(g[eax], 4);
            g[ecx] = port.pop(pc(0x3304ffu));
            at(0x330500u); need_buffer = flags.zf;
        }
        if (need_buffer) {
            push(0x330502u, esi);
            call(0x330503u, 0x330508u, 0x3305e4u);
            g[ecx] = port.pop(pc(0x330508u));
        }
        load(0x330509u, ecx, ebp, 0xfffffffcu);
    }

    at(0x33050cu); flags.logic(read(g[esi] + 0xcu, 2) & 0x108u, 2);
    push(0x330512u, edi);
    at(0x330513u);
    if (flags.zf) {
        load(0x33057au, ebx, ebp, 8u);
        push_two(0x33057du);
        g[edi] = port.pop(pc(0x33057fu));
        push(0x330580u, edi);
        at(0x330581u); g[eax] = g[ebp] + 0xcu;
        push(0x330584u, eax);
        push(0x330585u, ecx);
        store(0x330586u, ebp, 0xcu, ebx, 2);
        call(0x33058au, 0x33058fu, 0x330ac1u);
        at(0x33058fu); g[esp] = flags.plus(g[esp], 0xcu, 4);
        store(0x330592u, ebp, 0xcu, eax);
    } else {
        load(0x330515u, eax, esi, 8u);
        load(0x330518u, edi, esi, 0u);
        at(0x33051au); g[edx] = g[eax] + 2u;
        store(0x33051du, esi, 0u, edx);
        load(0x33051fu, edx, esi, 0x18u);
        at(0x330522u); g[edi] = flags.minus(g[edi], g[eax], 4);
        at(0x330524u); g[edx] = flags.increment(g[edx], 4, true);
        at(0x330525u); g[edx] = flags.increment(g[edx], 4, true);
        at(0x330526u); flags.minus(g[edi], g[ebx], 4);
        store(0x330528u, esi, 4u, edx);
        at(0x33052bu);
        bool clear_arguments = false;
        if (!flags.zf && flags.sf == flags.of) {
            push(0x33052du, edi);
            push(0x33052eu, eax);
            push(0x33052fu, ecx);
            call(0x330530u, 0x330535u, 0x330ac1u);
            store(0x330535u, ebp, 0xcu, eax);
            at(0x330538u); clear_arguments = true;
        } else {
            at(0x33053au); flags.minus(g[ecx], 0xffffffffu, 4);
            at(0x33053du);
            if (flags.zf) {
                at(0x330558u); g[eax] = invalid_descriptor;
            } else {
                at(0x33053fu); g[edx] = g[ecx];
                at(0x330541u);
                g[edx] = native_tu15_crt_descriptor::descriptor_mode_detail::index_shift<true>(flags, g[edx]);
                at(0x330544u); g[edx] = read(descriptor_table + 4u * g[edx]);
                at(0x33054bu); g[eax] = g[ecx];
                at(0x33054du); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
                at(0x330550u); g[eax] *= 5u;
                at(0x330553u); g[eax] = g[edx] + 8u * g[eax];
                at(0x330556u);
            }
            at(0x33055du); flags.logic(read(g[eax] + 4u, 1) & 0x20u, 1);
            at(0x330561u);
            if (!flags.zf) {
                push_two(0x330563u);
                push(0x330565u, ebx);
                push(0x330566u, ecx);
                call(0x330567u, 0x33056cu, 0x331900u);
                clear_arguments = true;
            }
        }
        if (clear_arguments) {
            at(0x33056cu); g[esp] = flags.plus(g[esp], 0xcu, 4);
        }
        load(0x33056fu, eax, esi, 8u);
        load(0x330572u, ebx, ebp, 8u);
        store(0x330575u, eax, 0u, ebx, 2);
        at(0x330578u);
    }

    at(0x330595u); flags.minus(read(g[ebp] + 0xcu), g[edi], 4);
    g[edi] = port.pop(pc(0x330598u));
    at(0x330599u);
    if (flags.zf) {
        at(0x3305a1u); g[eax] = g[ebx];
        at(0x3305a3u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0x3305a8u);
    } else {
        at(0x33059bu);
        const auto address = g[esi] + 0xcu;
        auto completed = flags;
        const auto value = completed.logic(read(address) | 0x20u, 4);
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
                flags = completed;
                state.observe(record);
            };
            physics_step_detail::w(state.memory, commit, pc(0x33059bu), address, 4, value);
        } else {
            physics_step_detail::w(state.memory, {}, pc(0x33059bu), address, 4, value);
            flags = completed;
        }
        at(0x33059fu);
        at(0x3305b0u); g[eax] = 0xffffu;
    }
    finish();
}

} // namespace halo2::native_tu15_crt_stdio

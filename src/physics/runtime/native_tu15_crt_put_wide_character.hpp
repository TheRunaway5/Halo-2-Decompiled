#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_crt_descriptor_mode.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

template<bool Literal, SourcePhysicsContactImage Image, class State, class Route, class FlushWide>
void put_wide_character(State& state, Route route, FlushWide flush_wide) {
    using namespace native_object_tick_detail::boundary;
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto descriptor_table = Address::data(0x573740u, 0x56b820u);
    constexpr auto invalid_descriptor = Address::data(0x46ea60u, 0x4699a0u);
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t address, unsigned width, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, pc(site), address, width, value);
    };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        native_crt_stack::push(state, pc(site), value);
    };
    const auto call = [&](std::uint32_t site, std::uint32_t continuation, std::uint32_t target, auto&& child) {
        at(site);
        push(site, pc(continuation));
        port.enter(pc(target), child);
    };
    const auto call_owner = [&](std::uint32_t site, std::uint32_t continuation, std::uint32_t target) {
        call(site, continuation, target, [&](auto& local) { route(local, pc(target), pc(site)); });
    };
    const auto adjust_stream_word = [&](std::uint32_t site, std::uint32_t address, auto calculate) {
        auto completed = flags;
        const auto result = calculate(completed, read(address));
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
                flags = completed;
                state.observe(record);
            };
            physics_step_detail::w(state.memory, commit, pc(site), address, 4, result);
        } else {
            physics_step_detail::w(state.memory, {}, pc(site), address, 4, result);
            flags = completed;
        }
    };
    const auto finish = [&] {
        g[edi] = port.pop(pc(0x32bff4u));
        g[esi] = port.pop(pc(0x32bff5u));
        g[ebx] = port.pop(pc(0x32bff6u));
        at(0x32bff7u);
        const auto frame = g[ebp];
        g[ebp] = read(frame);
        g[esp] = frame + 4u;
        port.ret(pc(0x32bff8u), 0u);
    };
    const auto fail = [&] {
        at(0x32bf93u); state.set(eax, flags.logic(0xffffu, 2), 2, 0);
        at(0x32bf97u);
        finish();
    };

    at(0x32bf34u); push(0x32bf34u, g[ebp]);
    at(0x32bf35u); g[ebp] = g[esp];
    at(0x32bf37u); push(0x32bf37u, g[ecx]);
    at(0x32bf38u); push(0x32bf38u, g[ecx]);
    at(0x32bf39u); push(0x32bf39u, g[ebx]);
    at(0x32bf3au); push(0x32bf3au, g[esi]);
    at(0x32bf3bu); g[esi] = read(g[ebp] + 0xcu);
    at(0x32bf3eu); flags.logic(read(g[esi] + 0xcu, 1) & 0x40u, 1);
    at(0x32bf42u); push(0x32bf42u, g[edi]);
    at(0x32bf43u);
    bool write_wide = !flags.zf;
    if (!write_wide) {
        at(0x32bf49u); g[eax] = read(g[esi] + 0x10u);
        at(0x32bf4cu); flags.minus(g[eax], 0xffffffffu, 4);
        at(0x32bf4fu);
        if (flags.zf) {
            at(0x32bf68u); g[eax] = invalid_descriptor;
        } else {
            at(0x32bf51u); g[ecx] = g[eax];
            at(0x32bf53u);
            g[ecx] = native_tu15_crt_descriptor::descriptor_mode_detail::index_shift<true>(flags, g[ecx]);
            at(0x32bf56u); g[ecx] = read(descriptor_table + 4u * g[ecx]);
            at(0x32bf5du); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
            at(0x32bf60u); g[eax] *= 5u;
            at(0x32bf63u); g[eax] = g[ecx] + 8u * g[eax];
            at(0x32bf66u);
        }
        at(0x32bf6du); flags.logic(read(g[eax] + 4u, 1) & 0x80u, 1);
        at(0x32bf71u); write_wide = flags.zf;
    }

    if (write_wide) {
        at(0x32bfd4u);
        adjust_stream_word(0x32bfd4u, g[esi] + 4u, [](auto& f, auto n) { return f.plus(n, 0xfffffffeu, 4); });
        at(0x32bfd8u);
        if (flags.sf) {
            at(0x32bfe7u); g[eax] = read(g[ebp] + 8u, 2);
            at(0x32bfebu); push(0x32bfebu, g[esi]);
            at(0x32bfecu); push(0x32bfecu, g[eax]);
            call(0x32bfedu, 0x32bff2u, 0x330491u, flush_wide);
            g[ecx] = port.pop(pc(0x32bff2u));
            g[ecx] = port.pop(pc(0x32bff3u));
        } else {
            at(0x32bfdau); g[ecx] = read(g[esi]);
            at(0x32bfdcu); g[eax] = read(g[ebp] + 8u);
            at(0x32bfdfu); store(0x32bfdfu, g[ecx], 2, g[eax]);
            at(0x32bfe2u);
            adjust_stream_word(0x32bfe2u, g[esi], [](auto& f, auto n) { return f.plus(n, 2u, 4); });
            at(0x32bfe5u);
        }
        finish();
        return;
    }

    at(0x32bf73u); push(0x32bf73u, read(g[ebp] + 8u));
    at(0x32bf76u); g[eax] = g[ebp] - 8u;
    at(0x32bf79u); push(0x32bf79u, g[eax]);
    call_owner(0x32bf7au, 0x32bf7fu, 0x3305b9u);
    at(0x32bf7fu); g[ebx] = g[eax];
    at(0x32bf81u); flags.minus(g[ebx], 0xffffffffu, 4);
    g[ecx] = port.pop(pc(0x32bf84u));
    g[ecx] = port.pop(pc(0x32bf85u));
    at(0x32bf86u);
    if (flags.zf) {
        call_owner(0x32bf88u, 0x32bf8du, 0x32f1e5u);
        at(0x32bf8du); store(0x32bf8du, g[eax], 4, 0x2au);
        fail();
        return;
    }

    at(0x32bf99u); g[edi] = flags.logic(0u, 4);
    at(0x32bf9bu); flags.logic(g[ebx], 4);
    at(0x32bf9du);
    if (!flags.zf && flags.sf == flags.of) {
        do {
            at(0x32bf9fu);
            adjust_stream_word(0x32bf9fu, g[esi] + 4u, [](auto& f, auto n) { return f.increment(n, 4, true); });
            at(0x32bfa2u);
            if (flags.sf) {
                at(0x32bfb6u);
                const auto value = static_cast<std::uint8_t>(read(g[ebp] - 8u + g[edi], 1));
                g[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(value)));
                at(0x32bfbbu); push(0x32bfbbu, g[esi]);
                at(0x32bfbcu); push(0x32bfbcu, g[eax]);
                call_owner(0x32bfbdu, 0x32bfc2u, 0x32d0b1u);
                g[ecx] = port.pop(pc(0x32bfc2u));
                g[ecx] = port.pop(pc(0x32bfc3u));
            } else {
                at(0x32bfa4u); g[eax] = read(g[esi]);
                at(0x32bfa6u); state.set(ecx, read(g[ebp] - 8u + g[edi], 1), 1, 0);
                at(0x32bfaau); store(0x32bfaau, g[eax], 1, g[ecx]);
                at(0x32bfacu); g[ecx] = read(g[esi]);
                at(0x32bfaeu); g[eax] = read(g[ecx], 1);
                at(0x32bfb1u); g[ecx] = flags.increment(g[ecx], 4, false);
                at(0x32bfb2u); store(0x32bfb2u, g[esi], 4, g[ecx]);
                at(0x32bfb4u);
            }
            at(0x32bfc4u); flags.minus(g[eax], 0xffffffffu, 4);
            at(0x32bfc7u);
            if (flags.zf) {
                fail();
                return;
            }
            at(0x32bfc9u); g[edi] = flags.increment(g[edi], 4, false);
            at(0x32bfcau); flags.minus(g[edi], g[ebx], 4);
            at(0x32bfccu);
        } while (flags.sf != flags.of);
    }
    at(0x32bfceu); state.set(eax, read(g[ebp] + 8u, 2), 2, 0);
    at(0x32bfd2u);
    finish();
}

} // namespace halo2::native_tu15_crt_stdio

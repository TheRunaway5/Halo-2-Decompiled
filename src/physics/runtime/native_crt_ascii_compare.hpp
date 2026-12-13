#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_crt_ascii_compare {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
void compare_bounded(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto byte = [&](unsigned reg, unsigned shift = 0) {
        return (g[reg] >> shift) & 0xffu;
    };
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        port.at(pc(site));
        native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto finish = [&] {
        port.at(pc(0x32da3au)); g[eax] = g[ecx];
        g[ebx] = port.pop(pc(0x32da3cu));
        g[esi] = port.pop(pc(0x32da3du));
        g[edi] = port.pop(pc(0x32da3eu));
        port.at(pc(0x32da3fu));
        const auto caller_frame = read(g[ebp]);
        g[esp] = g[ebp] + 4u;
        g[ebp] = caller_frame;
        port.ret(pc(0x32da40u), 0);
    };
    const auto unequal = [&] {
        port.at(pc(0x32da31u)); g[ecx] = 0xffffffffu;
        port.at(pc(0x32da36u));
        if (!flags.cf) {
            port.at(pc(0x32da38u)); g[ecx] = flags.minus(0u, g[ecx], 4);
        }
        finish();
    };
    const auto fold_letter = [&](unsigned shift, std::uint32_t lower, std::uint32_t below,
                                 std::uint32_t upper, std::uint32_t above, std::uint32_t fold) {
        port.at(pc(lower)); flags.minus(byte(eax, shift), byte(ebx, 8), 1);
        port.at(pc(below));
        if (flags.cf) return;
        port.at(pc(upper)); flags.minus(byte(eax, shift), byte(ebx), 1);
        port.at(pc(above));
        if (!flags.cf && !flags.zf) return;
        port.at(pc(fold)); state.set(eax, flags.plus(byte(eax, shift), byte(edx, 8), 1), 1, shift);
    };

    push(0x32d9e0u, ebp);
    port.at(pc(0x32d9e1u)); g[ebp] = g[esp];
    push(0x32d9e3u, edi);
    push(0x32d9e4u, esi);
    push(0x32d9e5u, ebx);
    port.at(pc(0x32d9e6u)); g[ecx] = read(g[ebp] + 0x10u);
    port.at(pc(0x32d9e9u)); flags.logic(g[ecx], 4);
    port.at(pc(0x32d9ebu));
    if (flags.zf) {
        finish();
        return;
    }

    port.at(pc(0x32d9edu)); g[esi] = read(g[ebp] + 8u);
    port.at(pc(0x32d9f0u)); g[edi] = read(g[ebp] + 0xcu);
    port.at(pc(0x32d9f3u)); state.set(ebx, 'A', 1, 8);
    port.at(pc(0x32d9f5u)); state.set(ebx, 'Z', 1, 0);
    port.at(pc(0x32d9f7u)); state.set(edx, 'a' - 'A', 1, 8);
    port.at(pc(0x32d9f9u));
    for (;;) {
        port.at(pc(0x32d9fcu)); state.set(eax, read(g[esi], 1), 1, 8);
        port.at(pc(0x32d9feu)); flags.logic(byte(eax, 8), 1);
        port.at(pc(0x32da00u)); state.set(eax, read(g[edi], 1), 1, 0);
        port.at(pc(0x32da02u));
        if (flags.zf) break;
        port.at(pc(0x32da04u)); flags.logic(byte(eax), 1);
        port.at(pc(0x32da06u));
        if (flags.zf) break;

        port.at(pc(0x32da08u)); g[esi] = flags.plus(g[esi], 1u, 4);
        port.at(pc(0x32da0bu)); g[edi] = flags.plus(g[edi], 1u, 4);
        fold_letter(8, 0x32da0eu, 0x32da10u, 0x32da12u, 0x32da14u, 0x32da16u);
        fold_letter(0, 0x32da18u, 0x32da1au, 0x32da1cu, 0x32da1eu, 0x32da20u);
        port.at(pc(0x32da22u)); flags.minus(byte(eax, 8), byte(eax), 1);
        port.at(pc(0x32da24u));
        if (!flags.zf) {
            unequal();
            return;
        }
        port.at(pc(0x32da26u)); g[ecx] = flags.minus(g[ecx], 1u, 4);
        port.at(pc(0x32da29u));
        if (flags.zf) break;
    }

    port.at(pc(0x32da2bu)); g[ecx] = flags.logic(0u, 4);
    port.at(pc(0x32da2du)); flags.minus(byte(eax, 8), byte(eax), 1);
    port.at(pc(0x32da2fu));
    if (flags.zf) finish();
    else unequal();
}

// A zero locale cell takes the original tail route to the ASCII helper.
// Active locale state invokes its lowercasing owner on each byte.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Ascii, class Lowercase>
void compare_current_locale(State& state, Ascii ascii, Lowercase lowercase) {
    using namespace native_object_tick_detail::boundary;
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto locale = Address::data(0x48d508u, 0x488208u);
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        port.at(pc(site));
        native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto lower = [&](std::uint32_t site, std::uint32_t continuation) {
        port.at(pc(site));
        native_crt_stack::push(state, pc(site), pc(continuation));
        lowercase(state, pc(0x32b98du), pc(site));
    };

    push(0x32a604u, ebp);
    port.at(pc(0x32a605u)); g[ebp] = g[esp];
    port.at(pc(0x32a607u)); flags.minus(read(g[ebp] + 0x10u), 0u, 4);
    port.at(pc(0x32a60bu));
    if (flags.zf) {
        port.at(pc(0x32a655u)); g[eax] = flags.logic(0u, 4);
        g[ebp] = port.pop(pc(0x32a657u));
        port.ret(pc(0x32a658u), 0);
        return;
    }
    port.at(pc(0x32a60du)); flags.minus(read(locale), 0u, 4);
    port.at(pc(0x32a614u));
    if (flags.zf) {
        g[ebp] = port.pop(pc(0x32a616u));
        port.at(pc(0x32a617u));
        ascii(state);
        return;
    }

    push(0x32a61cu, ebx);
    push(0x32a61du, esi);
    port.at(pc(0x32a61eu)); g[esi] = read(g[ebp] + 8u);
    push(0x32a621u, edi);
    port.at(pc(0x32a622u)); g[edi] = read(g[ebp] + 0xcu);
    for (;;) {
        port.at(pc(0x32a625u)); g[eax] = read(g[esi], 1);
        push(0x32a628u, eax);
        lower(0x32a629u, 0x32a62eu);
        port.at(pc(0x32a62eu)); g[ebx] = g[eax];
        port.at(pc(0x32a630u)); g[eax] = read(g[edi], 1);
        push(0x32a633u, eax);
        port.at(pc(0x32a634u)); g[esi] = flags.increment(g[esi], 4, false);
        lower(0x32a635u, 0x32a63au);
        g[ecx] = port.pop(pc(0x32a63au));
        port.at(pc(0x32a63bu)); g[edi] = flags.increment(g[edi], 4, false);
        port.at(pc(0x32a63cu));
        const auto count = g[ebp] + 0x10u;
        const auto remaining = flags.increment(read(count), 4, true);
        physics_step_detail::w(state.memory, state.observe, pc(0x32a63cu), count, 4, remaining);
        g[ecx] = port.pop(pc(0x32a63fu));
        port.at(pc(0x32a640u)); g[ecx] = g[eax];
        port.at(pc(0x32a642u));
        if (flags.zf) break;
        port.at(pc(0x32a644u)); flags.logic(g[ebx], 4);
        port.at(pc(0x32a646u));
        if (flags.zf) break;
        port.at(pc(0x32a648u)); flags.minus(g[ebx], g[ecx], 4);
        port.at(pc(0x32a64au));
        if (!flags.zf) break;
    }
    g[edi] = port.pop(pc(0x32a64cu));
    port.at(pc(0x32a64du)); g[eax] = g[ebx];
    g[esi] = port.pop(pc(0x32a64fu));
    port.at(pc(0x32a650u)); g[eax] = flags.minus(g[eax], g[ecx], 4);
    g[ebx] = port.pop(pc(0x32a652u));
    g[ebp] = port.pop(pc(0x32a653u));
    port.ret(pc(0x32a654u), 0);
}

} // namespace halo2::native_crt_ascii_compare

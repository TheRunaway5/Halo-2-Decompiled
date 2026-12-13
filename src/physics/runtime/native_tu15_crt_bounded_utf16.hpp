#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
void copy_bounded_utf16(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto repeat_store = [&](std::uint32_t site, unsigned width) {
        // The last callback sees ECX zero. Re-evaluate the live direction and
        // accumulator for every store, and advance only after a successful write.
        port.at(site);
        while (g[ecx]) {
            physics_step_detail::w(state.memory, state.observe, site, g[edi], width, g[eax]);
            g[edi] += (state.other_flags & 0x400u) ? 0u - width : width;
            --g[ecx];
            port.at(site);
        }
    };
    const auto halve_for_padding = [&] {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        // SHR declares AF undefined. The original leaves the physical value
        // observable across the REP stores and an interrupted write.
        auto count = g[ecx];
        unsigned arithmetic, overflow;
        asm volatile("shrl $1,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                     : "=&a"(arithmetic), "=&d"(overflow), "+&r"(count) :: "cc");
        flags.load((arithmetic & 0xd5u) | ((overflow & 1u) << 11u));
        g[ecx] = count;
#else
        g[ecx] = flags.right(g[ecx], 1, 4, false);
#endif
    };
    const auto finish = [&] {
        g[edi] = port.pop(pc(0x32a925u));
        port.at(pc(0x32a926u)); g[eax] = g[esi];
        g[esi] = port.pop(pc(0x32a928u));
        port.ret(pc(0x32a929u), 0);
    };

    port.at(pc(0x32a8edu)); g[ecx] = read(g[esp] + 0xcu);
    port.at(pc(0x32a8f1u)); flags.logic(g[ecx], 4);
    port.at(pc(0x32a8f3u)); native_crt_stack::push(state, pc(0x32a8f3u), g[esi]);
    port.at(pc(0x32a8f4u)); native_crt_stack::push(state, pc(0x32a8f4u), g[edi]);
    port.at(pc(0x32a8f5u)); g[edi] = read(g[esp] + 0xcu);
    port.at(pc(0x32a8f9u)); g[esi] = g[edi];
    port.at(pc(0x32a8fbu));
    if (flags.zf) {
        finish();
        return;
    }

    port.at(pc(0x32a8fdu)); g[edx] = read(g[esp] + 0x10u);
    // The original always copies forward, even when the padding stores
    // follow DF. A following read may see an earlier overlapping write.
    do {
        port.at(pc(0x32a901u)); state.set(eax, read(g[edx], 2), 2, 0);
        port.at(pc(0x32a904u));
        physics_step_detail::w(state.memory, state.observe, pc(0x32a904u), g[edi], 2, g[eax]);
        port.at(pc(0x32a907u)); g[edi] = flags.increment(g[edi], 4, false);
        port.at(pc(0x32a908u)); g[edi] = flags.increment(g[edi], 4, false);
        port.at(pc(0x32a909u)); g[edx] = flags.increment(g[edx], 4, false);
        port.at(pc(0x32a90au)); g[edx] = flags.increment(g[edx], 4, false);
        port.at(pc(0x32a90bu)); flags.logic(g[eax], 2);
        port.at(pc(0x32a90eu));
        if (flags.zf) break;
        port.at(pc(0x32a910u)); g[ecx] = flags.increment(g[ecx], 4, true);
        port.at(pc(0x32a911u));
    } while (!flags.zf);

    port.at(pc(0x32a913u)); flags.logic(g[ecx], 4);
    port.at(pc(0x32a915u));
    if (!flags.zf) {
        port.at(pc(0x32a917u)); g[ecx] = flags.increment(g[ecx], 4, true);
        port.at(pc(0x32a918u));
        if (!flags.zf) {
            port.at(pc(0x32a91au)); g[eax] = flags.logic(0u, 4);
            port.at(pc(0x32a91cu)); halve_for_padding();
            repeat_store(pc(0x32a91eu), 4);
            port.at(pc(0x32a920u));
            // ADC ECX,ECX carries the remaining word across REP STOSD.
            const auto count = g[ecx];
            const auto carry = unsigned(flags.cf);
            const auto total = std::uint64_t(count) * 2u + carry;
            g[ecx] = std::uint32_t(total);
            flags.cf = (total >> 32u) != 0;
            flags.of = ((count ^ g[ecx]) & 0x80000000u) != 0;
            flags.af = ((count & 0x0fu) * 2u + carry) > 0x0fu;
            flags.result(g[ecx], 4);
            repeat_store(pc(0x32a922u), 2);
        }
    }
    finish();
}

} // namespace halo2::native_tu15_crt_stdio

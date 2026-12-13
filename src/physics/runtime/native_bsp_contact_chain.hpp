#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

namespace halo2::native_bsp_contact_chain {

// 1839F0 builds a quantized surface contact chain. The traversal computes
// its radius from an x87 square root and returns the source surface IDs.
// The original allocator then publishes up to 512 links.
template<bool Literal, class State, class Child>
void append(State &state, Child child) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    using native_bsp_surface_2d_detail::scalar;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &xmm = state.xmm;
    const auto at = [&](std::uint32_t pc) { port.at(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        return port.read(pc, address, width);
    };
    const auto save = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4u) {
        port.store(pc, address, width, value);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc, value);
    };

    at(0x1839f0u); stack = flags.minus(stack, 0x404u, 4u);
    {
        native_raw_x87_detail::Scope fp{state};
        std::uint32_t squared{};
        fp.io([&] { squared = read(0x1839f6u, stack + 0x40cu); });
        fp.require_capacity(1);
        asm volatile("flds %0"::"m"(squared):"memory","st");
        fp.io([&] { g[edx] = read(0x1839fdu, stack + 0x408u); });
        fp.io([&] { at(0x183a04u); });
        asm volatile("fsqrt":::"memory","st");
        fp.io([&] {
            state.set(ecx, read(0x183a06u, g[edx] + 0x20u, 2u), 2u);
            at(0x183a0au); g[eax] = flags.logic(0, 4u);
            at(0x183a0cu); flags.minus(g[ecx] & 0xffffu, 0xffffu, 2u);
            at(0x183a10u);
        });
        fp.store_single(0x183a10u, stack);
    }

    at(0x183a13u);
    if (!flags.zf) {
        xmm[0] = scalar(read(0x183a15u, stack));
        flags.scalar_compare(xmm[0], scalar(read(0x183a1au, 0x46a0e8u)), false);
        at(0x183a21u);
        if (flags.cf || flags.zf) {
            at(0x183adbu); g[eax] = 1u;
            save(0x183ae0u, stack + 4u, g[ecx], 2u);
            at(0x183ae5u);
        } else {
            constexpr auto site = 0x183a27u, counter = 0x4f3ce4u;
            const auto before = read(site, counter);
            auto updated = flags;
            const auto value = updated.increment(before, 4u, false);
            if (state.observe) {
                const SourcePhysicsContactRecordObserver committed = [&](const auto &record) {
                    flags = updated;
                    state.observe(record);
                };
                physics_step_detail::w(state.memory, committed, site, counter, 4u, value);
            } else {
                physics_step_detail::w(state.memory, state.observe, site, counter, 4u, value);
                flags = updated;
            }
            at(0x183a2du); g[eax] = stack + 4u;
            push(0x183a31u, g[eax]);
            g[eax] = read(0x183a32u, stack + 4u);
            push(0x183a36u, 512u);
            push(0x183a3bu, g[eax]);
            at(0x183a3cu); g[edx] = flags.plus(g[edx], 8u, 4u);
            push(0x183a3fu, g[edx]);
            push(0x183a40u, g[ecx]);
            save(0x183a41u, 0x4f3ce1u, 1u, 1u);
            push(0x183a48u, 0x183a4du);
            child(state, 0x14d0e0u, 0x183a48u);
            at(0x183a4du); flags.minus(g[eax] & 0xffffu, 512u, 2u);
            save(0x183a51u, 0x4f3ce1u, 0u, 1u);
            at(0x183a58u);
            if (!flags.zf && flags.sf == flags.of) {
                at(0x183a5au); g[eax] = 512u;
            }
        }
    }
    push(0x183a5fu, g[ebx]);
    push(0x183a60u, g[ebp]);
    g[ebp] = read(0x183a61u, 0x4f7220u);
    g[ecx] = read(0x183a67u, g[ebp] + 0x44u);
    push(0x183a6au, g[esi]);
    g[esi] = read(0x183a6bu, stack + 0x41cu);
    at(0x183a72u); g[esi] = flags.logic(g[esi] & 0xffffu, 4u);
    at(0x183a78u); g[ebx] = sx16(g[eax]);
    at(0x183a7bu); g[esi] = flags.shift(g[esi], 6u, 4u);
    push(0x183a7eu, g[edi]);
    at(0x183a7fu); g[esi] = flags.plus(g[esi], g[ecx], 4u);
    at(0x183a81u); g[edi] = flags.logic(0, 4u);
    at(0x183a83u); flags.logic(g[ebx], 4u);
    at(0x183a85u);
    if (!flags.zf && flags.sf == flags.of) {
        at(0x183a87u);
        do {
            g[ecx] = read(0x183a90u, stack + 0x418u);
            g[eax] = sx16(read(0x183a97u, stack + 0x14u + g[edi] * 2u, 2u));
            g[edx] = sx16(read(0x183a9cu, g[ecx] + 0x20u, 2u));
            at(0x183aa0u); flags.minus(g[eax], g[edx], 4u);
            at(0x183aa2u);
            if (!flags.zf) {
                g[ecx] = read(0x183aa4u, stack + 0x420u);
                push(0x183aabu, g[ecx]);
                push(0x183aacu, g[eax]);
                push(0x183aadu, 0x183ab2u);
                child(state, 0x17ff90u, 0x183aadu);
                at(0x183ab2u); flags.minus(g[eax], 0xffffffffu, 4u);
                at(0x183ab5u);
                if (flags.zf) break;
                save(0x183ab7u, g[esi] + 0x3cu, g[eax]);
                g[ecx] = read(0x183abau, g[ebp] + 0x44u);
                at(0x183abdu); g[eax] = flags.logic(g[eax] & 0xffffu, 4u);
                at(0x183ac2u); g[eax] = flags.shift(g[eax], 6u, 4u);
                at(0x183ac5u); g[eax] = flags.plus(g[eax], g[ecx], 4u);
                at(0x183ac7u); g[esi] = g[eax];
            }
            at(0x183ac9u); g[edi] = flags.increment(g[edi], 4u, false);
            at(0x183acau); flags.minus(g[edi], g[ebx], 4u);
            at(0x183accu);
        } while (flags.sf != flags.of);
    }
    g[edi] = port.pop(0x183aceu);
    g[esi] = port.pop(0x183acfu);
    g[ebp] = port.pop(0x183ad0u);
    g[ebx] = port.pop(0x183ad1u);
    at(0x183ad2u); stack = flags.plus(stack, 0x404u, 4u);
    port.ret(0x183ad8u, 12u);
#else
    (void)state;
    (void)child;
    throw std::runtime_error("Native BSP contact chain arithmetic backend unavailable");
#endif
}

} // namespace halo2::native_bsp_contact_chain

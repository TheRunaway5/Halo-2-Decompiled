#pragma once

#include "halo2/detail/native_bsp_contact_ring.hpp"
#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

namespace halo2::native_bsp_surface_plane_distance {

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// 180790 chooses each edge's vertex and successor from its face orientation.
// The result retains the minimum plane distance in XMM0, including the
// original unordered comparison and the spill to binary32 before selection.
template<bool Literal, class State>
void run(State &state) {
    using Port = native_object_tick_detail::boundary::Port<State, true, Literal>;
    using native_bsp_contact_ring_detail::follow_edge;
    using native_bsp_contact_ring_detail::walk_ring;
    constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4, ebp = 5, esi = 6, edi = 7;
    constexpr std::uint32_t entry = 0x180790u;
    auto &gp = state.gp;
    auto &flags = state.flags;
    auto &xmm = state.xmm;
    Port port{state, nullptr, nullptr, {}};
    const auto at = [&](auto offset) { port.at(entry + offset); };
    const auto read = [&](auto offset, auto address, unsigned width = 4) {
        return port.read(entry + offset, address, width);
    };
    const auto push = [&](auto offset, auto value) {
        at(offset);
        native_crt_stack::push(state, entry + offset, value);
    };
    const auto bits = [](auto value) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(value)); };
    const auto scalar = [](auto value) { return native_bsp_surface_2d_detail::scalar(value); };

    at(0x00u); gp[esp] = flags.minus(gp[esp], 12u, 4);
    gp[eax] = read(0x03u, gp[edx] + 0x2cu);
    xmm[0] = scalar(read(0x06u, 0x45695cu));
    push(0x0eu, gp[ebx]);
    gp[ebx] = read(0x0fu, gp[edx] + 0x3cu);
    at(0x12u); gp[eax] += gp[edi] * 8u;
    gp[eax] = read(0x15u, gp[eax] + 2u, 2);
    push(0x19u, gp[ebp]);
    gp[ebp] = read(0x1au, gp[edx] + 0x34u);
    push(0x1du, gp[esi]);
    port.store(entry + 0x1eu, gp[esp] + 0x10u, 4, bits(xmm[0]));
    port.store(entry + 0x24u, gp[esp] + 0x14u, 4, gp[eax]);
    at(0x28u);

    native_raw_x87_detail::Scope fp{state};
    const auto fp_at = [&](auto offset) { fp.io([&] { at(offset); }); };
    const auto fp_read = [&](auto offset, auto address, unsigned width = 4) {
        std::uint32_t word{};
        fp.io([&] { word = read(offset, address, width); });
        return word;
    };
    const auto load = [&](auto offset, auto address) {
        const auto word = fp_read(offset, address);
        fp.require_capacity(1);
        asm volatile("flds %0"::"m"(word):"memory","st");
    };
    const auto multiply = [&](auto offset, auto address) {
        const auto word = fp_read(offset, address);
        asm volatile("fmuls %0"::"m"(word):"memory","st");
    };
    const auto sum = [&](auto offset) {
        fp_at(offset);
        asm volatile("faddp %%st,%%st(1)":::"memory","st");
    };
    const auto store_distance = [&] {
        constexpr auto site = entry + 0x6au;
        fp_at(0x6au);
        const auto spill = fp.stage_single(true);
        const auto destination = gp[esp] + 0xcu;
        if (state.observe) {
            SourcePhysicsContactRecordStore event{site, destination, std::vector<std::byte>(4), {}};
            const auto bytes = std::as_bytes(std::span(&spill.bits, 1));
            event.written.assign(bytes.begin(), bytes.end());
            fp.io([&] {
                state.memory.read(destination, event.before);
                state.memory.write(destination, event.written);
            });
            fp.commit(spill);
            fp.io([&] { state.observe(event); });
        } else {
            fp.io([&] { physics_step_detail::w(state.memory, state.observe, site, destination, 4, spill.bits); });
            fp.commit(spill);
        }
    };

    walk_ring(gp[eax], [&](std::uint32_t edge) {
        fp_at(0x30u); gp[edx] = edge * 3u;
        const auto surface = fp_read(0x33u, gp[ebp] + gp[edx] * 4u + 0xau, 2);
        gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(surface))));
        fp_at(0x38u); gp[esi] = gp[ebp] + gp[edx] * 4u;
        fp_at(0x3cu); flags.minus(gp[eax], gp[edi], 4);
        fp_at(0x3eu); state.set(edx, flags.zf, 1);
        fp_at(0x41u); gp[eax] = flags.logic(0, 4);
        fp_at(0x43u); flags.logic(gp[edx] & 0xffu, 1);
        fp_at(0x45u); state.set(eax, flags.zf, 1);
        fp.io([&] { gp[eax] = read(0x48u, gp[esi] + gp[eax] * 2u, 2); });
        fp_at(0x4cu); gp[eax] = flags.shift(gp[eax], 4u, 4);
        fp_at(0x4fu); gp[eax] = flags.plus(gp[eax], gp[ebx], 4);
        load(0x51u, gp[eax] + 8u);
        multiply(0x54u, gp[ecx] + 8u);
        load(0x57u, gp[eax] + 4u);
        multiply(0x5au, gp[ecx] + 4u);
        sum(0x5du);
        load(0x5fu, gp[eax]);
        multiply(0x61u, gp[ecx]);
        sum(0x63u);
        const auto plane_offset = fp_read(0x65u, gp[ecx] + 12u);
        asm volatile("fsubs %0"::"m"(plane_offset):"memory","st");
        fp_at(0x68u);
        asm volatile("fabs":::"memory","st");
        store_distance();
        load(0x6eu, gp[esp] + 0x10u);
        load(0x72u, gp[esp] + 0xcu);
        fp_at(0x76u);
        unsigned char carry, zero, unordered;
        asm volatile("fcomip %%st(1),%%st;setb %0;sete %1;setp %2":"=qm"(carry),"=qm"(zero),"=qm"(unordered)::"cc","memory","st");
        flags.load(unsigned(carry) | (unsigned(zero) << 6u) | (unsigned(unordered) << 2u));
        fp_at(0x78u);
        asm volatile("fstp %%st(0)":::"memory","st");
        fp_at(0x7au);
        if (flags.cf || flags.zf) {
            xmm[0] = scalar(fp_read(0x7cu, gp[esp] + 0xcu));
            fp.io([&] { port.store(entry + 0x82u, gp[esp] + 0x10u, 4, bits(xmm[0])); });
        }
        fp_at(0x88u); gp[edx] &= 0xffu;
        fp.io([&] { gp[eax] = read(0x8bu, gp[esi] + 4u + gp[edx] * 2u, 2); });
        const auto first = fp_read(0x90u, gp[esp] + 0x14u);
        flags.minus(gp[eax], first, 4);
        fp_at(0x94u);
        return follow_edge(gp[eax], first);
    });
    fp.io([&] {
        gp[esi] = port.pop(entry + 0x96u);
        gp[ebp] = port.pop(entry + 0x97u);
        gp[ebx] = port.pop(entry + 0x98u);
        at(0x99u); gp[esp] = flags.plus(gp[esp], 12u, 4);
        port.ret(entry + 0x9cu, 0);
    });
}
#else
template<bool Literal, class State>
void run(State &) {
    throw std::runtime_error("Native BSP surface plane distance arithmetic backend unavailable");
}
#endif

} // namespace halo2::native_bsp_surface_plane_distance

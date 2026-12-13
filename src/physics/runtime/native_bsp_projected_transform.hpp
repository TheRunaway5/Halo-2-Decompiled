#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_bsp_projected_transform {

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// 180830 builds the projected sweep descriptor. It copies the transform,
// selects projection axes using the child, and publishes a projected origin
// and three projected basis points before deriving both edges and their determinant.
template<bool Literal, class State, class SelectAxis>
void run(State &state, SelectAxis select_axis) {
    using namespace native_bsp_surface_2d_detail;
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &xmm = state.xmm;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &out = g[ebp];
    auto &plane = g[esi];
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
    const auto sample = [&](std::uint32_t pc, std::uint32_t address) { return scalar(read(pc, address)); };
    const auto spill = [&](std::uint32_t pc, std::uint32_t address, unsigned lane = 0u) {
        save(pc, address, std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(xmm[lane]))));
    };

    at(0x180830u); stack = flags.minus(stack, 12u, 4u);
    push(0x180833u, out);
    out = read(0x180834u, stack + 0x18u);
    push(0x180838u, plane);
    push(0x180839u, g[edi]);
    at(0x18083au); g[ecx] = 13u;
    at(0x18083fu); plane = g[ebx];
    at(0x180841u); g[edi] = out;
    port.copy_cells(0x180843u, 4u);
    plane = read(0x180845u, stack + 0x1cu);
    at(0x180849u); g[ecx] = plane;
    g[edx] = read(0x18084bu, g[ecx]);
    at(0x18084du); g[eax] = out + 0x34u;
    save(0x180850u, g[eax], g[edx]);
    g[edx] = read(0x180852u, g[ecx] + 4u);
    save(0x180855u, g[eax] + 4u, g[edx]);
    g[edx] = read(0x180858u, g[ecx] + 8u);
    save(0x18085bu, g[eax] + 8u, g[edx]);
    g[ecx] = read(0x18085eu, g[ecx] + 12u);
    save(0x180861u, g[eax] + 12u, g[ecx]);
    at(0x180864u); g[eax] = out + 0x44u;
    at(0x180867u); g[edx] = g[ebx] + 0x1cu;
    g[edi] = read(0x18086au, g[edx]);
    at(0x18086cu); g[ecx] = g[eax];
    save(0x18086eu, g[ecx], g[edi]);
    g[edi] = read(0x180870u, g[edx] + 4u);
    save(0x180873u, g[ecx] + 4u, g[edi]);
    g[edx] = read(0x180876u, g[edx] + 8u);
    save(0x180879u, g[ecx] + 8u, g[edx]);

    const auto basis = [&](std::uint32_t pc, unsigned offset) { return sample(pc, g[ebx] + offset); };
    const auto component = [&](std::uint32_t pc, unsigned offset) { return sample(pc, plane + offset); };
    xmm[0] = sample(0x18087cu, g[eax] + 8u);
    xmm[0] = multiply(xmm[0], basis(0x180881u, 0x30u));
    xmm[1] = sample(0x180886u, g[eax] + 4u);
    xmm[1] = multiply(xmm[1], basis(0x18088bu, 0x2cu));
    at(0x180890u); xmm[0] = add(xmm[0], xmm[1]);
    xmm[1] = sample(0x180894u, g[eax]);
    xmm[1] = multiply(xmm[1], basis(0x180898u, 0x28u));
    at(0x18089du); xmm[0] = add(xmm[0], xmm[1]);
    spill(0x1808a1u, g[eax] + 12u);
    push(0x1808a6u, 0x1808abu);
    select_axis(state);
    at(0x1808abu); xmm[3] = _mm_setzero_ps();
    at(0x1808aeu); g[ecx] = sx16(g[eax]);
    save(0x1808b1u, out + 0x54u, g[eax], 2u);
    xmm[0] = sample(0x1808b5u, out + 0x44u + g[ecx] * 4u);
    at(0x1808bbu); flags.scalar_compare(xmm[0], xmm[3], false);
    at(0x1808beu);
    if (flags.cf || flags.zf) {
        at(0x1808c7u); g[ecx] = flags.logic(0, 4u);
    } else {
        at(0x1808c0u); g[ecx] = 1u;
        at(0x1808c5u);
    }
    save(0x1808c9u, out + 0x56u, g[ecx], 1u);

    // Each coordinate is a weighted pair of transform axes plus translation.
    // Keep the source accumulator and multiplication order for NaN payloads.
    const auto add_translation = [&](std::uint32_t sum_pc, std::uint32_t translate_pc, unsigned coordinate) {
        at(sum_pc); xmm[0] = add(xmm[0], xmm[1]);
        xmm[0] = add(xmm[0], basis(translate_pc, 0x28u + coordinate * 4u));
    };
    xmm[0] = basis(0x1808ccu, 4u);
    xmm[0] = multiply(xmm[0], component(0x1808d1u, 0u));
    xmm[1] = component(0x1808d5u, 8u);
    xmm[1] = multiply(xmm[1], basis(0x1808dau, 0x10u));
    add_translation(0x1808dfu, 0x1808e3u, 0u);
    xmm[1] = basis(0x1808e8u, 8u);
    xmm[1] = multiply(xmm[1], component(0x1808edu, 0u));
    spill(0x1808f1u, stack + 0xcu);
    xmm[0] = basis(0x1808f7u, 0x14u);
    xmm[0] = multiply(xmm[0], component(0x1808fcu, 8u));
    add_translation(0x180901u, 0x180905u, 1u);
    xmm[1] = component(0x18090au, 0u);
    xmm[1] = multiply(xmm[1], basis(0x18090eu, 0xcu));
    spill(0x180913u, stack + 0x10u);
    xmm[0] = component(0x180919u, 8u);
    xmm[0] = multiply(xmm[0], basis(0x18091eu, 0x18u));
    add_translation(0x180923u, 0x180927u, 2u);
    spill(0x18092cu, stack + 0x14u);

    const auto read_axes = [&](std::uint32_t scale, std::uint32_t second, std::uint32_t first) {
        at(scale); g[eax] = flags.shift(g[eax], 1u, 4u);
        g[ecx] = sx16(read(second, 0x44ac8eu + g[eax], 2u));
        g[edx] = sx16(read(first, 0x44ac8cu + g[eax], 2u));
    };
    const auto publish_pair = [&](std::uint32_t get_first, std::uint32_t get_second,
                                  std::uint32_t store_second, std::uint32_t store_first,
                                  unsigned offset) {
        if (get_first < get_second) g[eax] = read(get_first, stack + 0xcu + g[edx] * 4u);
        xmm[0] = sample(get_second, stack + 0xcu + g[ecx] * 4u);
        if (get_second < get_first) g[eax] = read(get_first, stack + 0xcu + g[edx] * 4u);
        spill(store_second, out + offset + 4u);
        save(store_first, out + offset, g[eax]);
    };
    at(0x180932u); g[edx] = sx16(g[eax]);
    at(0x180935u); g[eax] = g[ecx] & 0xffu;
    at(0x180938u); g[eax] += g[edx] * 2u;
    at(0x18093bu); g[eax] *= 3u;
    read_axes(0x18093eu, 0x180940u, 0x180947u);
    publish_pair(0x18094eu, 0x180952u, 0x180958u, 0x18095du, 0x58u);

    state.set(eax, read(0x180960u, out + 0x56u, 1u), 1u);
    xmm[0] = component(0x180963u, 8u);
    xmm[0] = multiply(xmm[0], basis(0x180968u, 0x10u));
    xmm[1] = component(0x18096du, 4u);
    xmm[1] = multiply(xmm[1], basis(0x180972u, 4u));
    g[ecx] = sx16(read(0x180977u, out + 0x54u, 2u));
    add_translation(0x18097bu, 0x18097fu, 0u);
    xmm[1] = basis(0x180984u, 0x14u);
    xmm[1] = multiply(xmm[1], component(0x180989u, 8u));
    spill(0x18098eu, stack + 0xcu);
    xmm[0] = basis(0x180994u, 8u);
    xmm[0] = multiply(xmm[0], component(0x180999u, 4u));
    add_translation(0x18099eu, 0x1809a2u, 1u);
    xmm[1] = component(0x1809a7u, 4u);
    xmm[1] = multiply(xmm[1], basis(0x1809acu, 0xcu));
    spill(0x1809b1u, stack + 0x10u);
    xmm[0] = component(0x1809b7u, 8u);
    xmm[0] = multiply(xmm[0], basis(0x1809bcu, 0x18u));
    at(0x1809c1u); g[edx] = g[eax] & 0xffu;
    add_translation(0x1809c4u, 0x1809c8u, 2u);
    at(0x1809cdu); g[eax] = g[edx] + g[ecx] * 2u;
    spill(0x1809d0u, stack + 0x14u);
    at(0x1809d6u); g[eax] *= 3u;
    read_axes(0x1809d9u, 0x1809dbu, 0x1809e2u);
    publish_pair(0x1809efu, 0x1809e9u, 0x1809f3u, 0x1809f8u, 0x60u);

    xmm[0] = component(0x1809fbu, 4u);
    xmm[0] = multiply(xmm[0], basis(0x180a00u, 4u));
    xmm[1] = basis(0x180a05u, 0x10u);
    xmm[1] = multiply(xmm[1], component(0x180a0au, 0xcu));
    add_translation(0x180a0fu, 0x180a13u, 0u);
    xmm[1] = basis(0x180a18u, 0x14u);
    xmm[1] = multiply(xmm[1], component(0x180a1du, 0xcu));
    spill(0x180a22u, stack + 0xcu);
    xmm[0] = basis(0x180a28u, 8u);
    xmm[0] = multiply(xmm[0], component(0x180a2du, 4u));
    add_translation(0x180a32u, 0x180a36u, 1u);
    spill(0x180a3bu, stack + 0x10u);
    xmm[0] = component(0x180a41u, 4u);
    xmm[0] = multiply(xmm[0], basis(0x180a46u, 0xcu));
    state.set(eax, read(0x180a4bu, out + 0x56u, 1u), 1u);
    g[ecx] = sx16(read(0x180a4eu, out + 0x54u, 2u));
    xmm[1] = component(0x180a52u, 0xcu);
    xmm[1] = multiply(xmm[1], basis(0x180a57u, 0x18u));
    add_translation(0x180a5cu, 0x180a60u, 2u);
    spill(0x180a65u, stack + 0x14u);
    at(0x180a6bu); g[edx] = g[eax] & 0xffu;
    at(0x180a6eu); g[eax] = g[edx] + g[ecx] * 2u;
    at(0x180a71u); g[eax] *= 3u;
    read_axes(0x180a74u, 0x180a76u, 0x180a7du);
    publish_pair(0x180a84u, 0x180a88u, 0x180a8eu, 0x180a93u, 0x68u);

    state.set(eax, read(0x180a96u, out + 0x56u, 1u), 1u);
    xmm[0] = basis(0x180a99u, 4u);
    xmm[0] = multiply(xmm[0], component(0x180a9eu, 0u));
    xmm[1] = basis(0x180aa2u, 0x10u);
    xmm[1] = multiply(xmm[1], component(0x180aa7u, 0xcu));
    g[ecx] = sx16(read(0x180aacu, out + 0x54u, 2u));
    add_translation(0x180ab0u, 0x180ab4u, 0u);
    xmm[1] = basis(0x180ab9u, 8u);
    xmm[1] = multiply(xmm[1], component(0x180abeu, 0u));
    spill(0x180ac2u, stack + 0xcu);
    xmm[0] = basis(0x180ac8u, 0x14u);
    xmm[0] = multiply(xmm[0], component(0x180acdu, 0xcu));
    add_translation(0x180ad2u, 0x180ad6u, 1u);
    xmm[1] = component(0x180adbu, 0u);
    xmm[1] = multiply(xmm[1], basis(0x180adfu, 0xcu));
    spill(0x180ae4u, stack + 0x10u);
    xmm[0] = component(0x180aeau, 0xcu);
    xmm[0] = multiply(xmm[0], basis(0x180aefu, 0x18u));
    at(0x180af4u); g[edx] = g[eax] & 0xffu;
    add_translation(0x180af7u, 0x180afbu, 2u);
    spill(0x180b00u, stack + 0x14u);
    at(0x180b06u); g[eax] = g[edx] + g[ecx] * 2u;
    at(0x180b09u); g[eax] *= 3u;
    read_axes(0x180b0cu, 0x180b0eu, 0x180b15u);
    publish_pair(0x180b22u, 0x180b1cu, 0x180b26u, 0x180b2bu, 0x70u);

    const auto edge = [&](std::uint32_t endpoint_pc, std::uint32_t origin_pc, std::uint32_t store_pc,
                          unsigned endpoint, unsigned origin, unsigned output) {
        xmm[0] = sample(endpoint_pc, out + endpoint);
        xmm[0] = subtract(xmm[0], sample(origin_pc, out + origin));
        spill(store_pc, out + output);
    };
    edge(0x180b2eu, 0x180b33u, 0x180b38u, 0x60u, 0x58u, 0x78u);
    edge(0x180b3du, 0x180b42u, 0x180b47u, 0x64u, 0x5cu, 0x7cu);
    edge(0x180b4cu, 0x180b51u, 0x180b56u, 0x70u, 0x58u, 0x80u);
    edge(0x180b5eu, 0x180b63u, 0x180b68u, 0x74u, 0x5cu, 0x84u);

    xmm[1] = sample(0x180b70u, out + 0x78u);
    xmm[0] = sample(0x180b75u, out + 0x7cu);
    at(0x180b7au); xmm[2] = xmm[1];
    at(0x180b7du); xmm[2] = multiply(xmm[2], xmm[1]);
    at(0x180b81u); xmm[1] = xmm[0];
    at(0x180b84u); xmm[1] = multiply(xmm[1], xmm[0]);
    xmm[0] = sample(0x180b88u, 0x46a0ecu);
    at(0x180b90u); xmm[2] = add(xmm[2], xmm[1]);
    at(0x180b94u); flags.scalar_compare(xmm[2], xmm[0], false);
    at(0x180b97u);
    if (!flags.cf && !flags.zf) {
        xmm[2] = sample(0x180b99u, out + 0x80u);
        xmm[1] = sample(0x180ba1u, out + 0x84u);
        at(0x180ba9u); xmm[4] = xmm[2];
        at(0x180bacu); xmm[4] = multiply(xmm[4], xmm[2]);
        at(0x180bb0u); xmm[2] = xmm[1];
        at(0x180bb3u); xmm[2] = multiply(xmm[2], xmm[1]);
        at(0x180bb7u); xmm[4] = add(xmm[4], xmm[2]);
        at(0x180bbbu); flags.scalar_compare(xmm[4], xmm[0], false);
        at(0x180bbeu);
    }
    if (!flags.cf && !flags.zf) {
        at(0x180bc0u); xmm[0] = xmm[1];
        xmm[1] = sample(0x180bc3u, out + 0x7cu);
        xmm[1] = multiply(xmm[1], sample(0x180bc8u, out + 0x80u));
        xmm[0] = multiply(xmm[0], sample(0x180bd0u, out + 0x78u));
        at(0x180bd5u); xmm[0] = subtract(xmm[0], xmm[1]);
        xmm[1] = sample(0x180bd9u, 0x46a0d0u);
        g[edi] = port.pop(0x180be1u);
        at(0x180be2u); xmm[1] = _mm_div_ss(xmm[1], xmm[0]);
        plane = port.pop(0x180be6u);
        spill(0x180be7u, out + 0x88u, 1u);
        out = port.pop(0x180befu);
        at(0x180bf0u); stack = flags.plus(stack, 12u, 4u);
        port.ret(0x180bf3u, 8u);
    } else {
        g[edi] = port.pop(0x180bf6u);
        plane = port.pop(0x180bf7u);
        spill(0x180bf8u, out + 0x88u, 3u);
        out = port.pop(0x180c00u);
        at(0x180c01u); stack = flags.plus(stack, 12u, 4u);
        port.ret(0x180c04u, 8u);
    }
}
#else
template<bool Literal, class State, class SelectAxis>
void run(State &, SelectAxis) {
    throw std::runtime_error("Native BSP projected transform arithmetic backend unavailable");
}
#endif

} // namespace halo2::native_bsp_projected_transform

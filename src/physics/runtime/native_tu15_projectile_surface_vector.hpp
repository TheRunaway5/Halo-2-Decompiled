#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_projectile_surface_vector {

// Resolve the two surface coordinates, then apply the authored basis to
// their negated values. A missing row or failed lookup leaves output intact.
template<bool Literal, class State, class Resolve>
void project(State &state, Resolve resolve) {
    using namespace native_object_tick_detail::boundary;
    using namespace native_bsp_surface_2d_detail;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &x = state.xmm;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &index = g[eax];
    auto &surface = g[ecx];
    auto &structure = g[edx];
    auto &basis = g[esi];
    auto &record = g[edi];
    const auto at = [&](std::uint32_t pc) { port.at(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        return port.read(pc, address, width);
    };
    const auto sample = [&](std::uint32_t pc, std::uint32_t address) { return scalar(read(pc, address)); };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc, value);
    };
    const auto test = [&](std::uint32_t pc) {
        at(pc);
        flags.logic(index & 0xffu, 1u);
    };

    structure = read(0x184c50u, 0x4ecc18u);
    surface = read(0x184c56u, structure + 0x10u);
    at(0x184c59u); stack = flags.minus(stack, 8u, 4u);
    at(0x184c5cu); index *= 5u;
    push(0x184c5fu, record);
    at(0x184c60u); record = surface + 4u * index;
    state.set(ecx, read(0x184c63u, record + 0xau, 2u), 2u);
    at(0x184c67u); state.set(eax, flags.logic(0u, 1u), 1u);
    at(0x184c69u); flags.minus(surface & 0xffffu, 0xffffu, 2u);
    at(0x184c6du);
    if (!flags.zf) {
        at(0x184c73u); surface = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(surface)));
        push(0x184c76u, basis);
        flags.minus(read(0x184c77u, structure + 0xb4u), surface, 4u);
        at(0x184c7du);
        if (!flags.zf && flags.sf == flags.of) {
            at(0x184c83u); index = 3u * surface;
            surface = read(0x184c86u, structure + 0xb8u);
            at(0x184c8cu); basis = surface + 8u * index;
            at(0x184c8fu); structure = stack + 0xcu;
            push(0x184c93u, structure);
            at(0x184c94u); index = stack + 0xcu;
            push(0x184c98u, index);
            index = read(0x184c99u, record + 0x10u);
            push(0x184c9cu, 0u);
            push(0x184c9eu, 0x184ca3u);
            resolve(state, 0x184c9eu);
            test(0x184ca3u);
            at(0x184ca5u);
            if (flags.zf) {
                index = read(0x184ca7u, record + 0x10u);
                at(0x184caau); surface = stack + 0xcu;
                push(0x184caeu, surface);
                at(0x184cafu); structure = stack + 0xcu;
                push(0x184cb3u, structure);
                push(0x184cb4u, 1u);
                push(0x184cb6u, 0x184cbbu);
                resolve(state, 0x184cb6u);
                test(0x184cbbu);
                at(0x184cbdu);
            }
            if (!flags.zf) {
                at(0x184cbfu); x[1] = _mm_setzero_ps();
                x[3] = sample(0x184cc2u, basis);
                x[4] = sample(0x184cc6u, basis + 4u);
                x[5] = sample(0x184ccbu, basis + 8u);
                x[2] = sample(0x184cd0u, basis + 0x14u);
                at(0x184cd5u); x[0] = x[1];
                x[0] = subtract(x[0], sample(0x184cd8u, stack + 8u));
                x[1] = subtract(x[1], sample(0x184cdeu, stack + 0xcu));
                at(0x184ce4u); x[6] = x[1];
                x[1] = sample(0x184ce7u, basis + 0x10u);
                at(0x184cecu); x[4] = multiply(x[4], x[0]);
                at(0x184cf0u); x[5] = multiply(x[5], x[0]);
                at(0x184cf4u); x[3] = multiply(x[3], x[0]);
                x[0] = sample(0x184cf8u, basis + 0xcu);
                at(0x184cfdu); x[0] = multiply(x[0], x[6]);
                at(0x184d01u); x[1] = multiply(x[1], x[6]);
                at(0x184d05u); x[2] = multiply(x[2], x[6]);
                at(0x184d09u); x[0] = add(x[0], x[3]);
                at(0x184d0du); x[1] = add(x[1], x[4]);
                at(0x184d11u); x[2] = add(x[2], x[5]);
                port.store(0x184d15u, g[ebx], 4u, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[0])));
                port.store(0x184d19u, g[ebx] + 4u, 4u, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[1])));
                port.store(0x184d1eu, g[ebx] + 8u, 4u, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[2])));
            }
        }
        basis = port.pop(0x184d23u);
    }
    record = port.pop(0x184d24u);
    at(0x184d25u); stack = flags.plus(stack, 8u, 4u);
    port.ret(0x184d28u, 0u);
}

} // namespace halo2::native_tu15_projectile_surface_vector

#pragma once

#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"

namespace halo2::native_surface_reference_tu15 {

// Resolve the structure record selected by the location's signed short.
// An oriented reference admits only the negative side of its source plane.
// AL reports admission, and the optional output receives the surface short.
template<bool Literal = false, class State>
void query(State &state) {
    using physics_step_detail::f;
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &memory = state.memory;
    constexpr unsigned eax = 0, ecx = 1, edx = 2, esp = 4, ebp = 5, esi = 6, edi = 7;
    const auto at = [&](std::uint32_t pc) {
        if constexpr (Literal) state.instruction_literal(pc);
        else if (state.services.instruction) state.services.instruction(pc);
    };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(memory, address, width);
    };
    const auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(read(pc, address)));
    };

    state.set(ecx, read(0x11e850u, g[ecx] + 4u, 2), 2);
    at(0x11e854u);
    state.set(eax, flags.logic(0u, 1), 1);
    at(0x11e856u);
    flags.minus(state.reg(ecx, 2), 0xffffu, 2);
    at(0x11e85au);
    state.push(0x11e85au, g[ebp]);
    g[ebp] = read(0x11e85bu, g[esp] + 8u);
    at(0x11e85fu);

    if (!flags.zf) {
        at(0x11e861u);
        g[ecx] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(g[ecx])));
        at(0x11e864u);
        g[ecx] = flags.product(g[ecx], 0xb0u);
        at(0x11e86au);
        state.push(0x11e86au, g[esi]);
        g[esi] = read(0x11e86bu, 0x4ecc18u);
        g[ecx] = flags.plus(g[ecx], read(0x11e871u, g[esi] + 0xa0u), 4);
        const auto selector = read(0x11e877u, g[ecx] + 0x70u, 1);
        state.set(ecx, selector, 1);
        at(0x11e87au);
        flags.minus(selector, 0xffu, 1);
        at(0x11e87du);

        const auto resolve = [&] {
            g[esi] = read(0x11e87fu, g[esi] + 0x68u);
            at(0x11e882u);
            g[edx] = flags.logic(0u, 4);
            at(0x11e884u);
            state.set(edx, selector, 1);
            at(0x11e886u);
            g[edx] = flags.logic(g[edx] & 0x7fu, 4);
            at(0x11e889u);
            g[edx] *= 3u;
            at(0x11e88cu);
            g[edx] = g[esi] + g[edx] * 8u;
            const auto surface = read(0x11e88fu, g[edx] + 2u, 2);
            state.set(esi, surface, 2);
            at(0x11e893u);
            flags.minus(surface, 0xffffu, 2);
            at(0x11e897u);
            if (surface == 0xffffu) return;
            at(0x11e899u);
            flags.logic(selector, 1);
            at(0x11e89bu);
            if (selector & 0x80u) {
                auto &distance = state.xmm[0];
                auto &term = state.xmm[1];
                const auto plane = g[edx];
                const auto point = g[edi];
                distance = scalar(0x11e89du, plane + 0xcu);
                distance = _mm_mul_ss(distance, scalar(0x11e8a2u, point + 8u));
                term = scalar(0x11e8a7u, plane + 8u);
                term = _mm_mul_ss(term, scalar(0x11e8acu, point + 4u));
                at(0x11e8b1u);
                distance = _mm_add_ss(distance, term);
                term = scalar(0x11e8b5u, plane + 4u);
                term = _mm_mul_ss(term, scalar(0x11e8bau, point));
                at(0x11e8beu);
                distance = _mm_add_ss(distance, term);
                distance = _mm_sub_ss(distance, scalar(0x11e8c2u, plane + 0x10u));
                at(0x11e8c7u);
                term = _mm_setzero_ps();
                at(0x11e8cau);
                flags.scalar_compare(term, distance, false);
                at(0x11e8cdu);
                if (flags.cf || flags.zf) return;
            }

            at(0x11e8cfu);
            flags.logic(g[ebp], 4);
            at(0x11e8d1u);
            state.set(eax, 1, 1);
            at(0x11e8d3u);
            if (g[ebp] != 0) {
                at(0x11e8d5u);
                w(memory, state.observe, 0x11e8d5u, g[ebp], 2, surface);
            }
        };
        if (selector != 0xffu) resolve();
        at(0x11e8d9u);
        g[esi] = state.pop();
    }

    at(0x11e8dau);
    g[ebp] = state.pop();
    at(0x11e8dbu);
    state.pop();
    g[esp] += 4u;
}

} // namespace halo2::native_surface_reference_tu15

#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_damage_request_initializer {

// D8BB0 receives the request in EDX and the damage definition on the stack.
template<class State>
void initialize(State &state) {
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    constexpr std::uint32_t none = 0xffffffffu;
    constexpr std::uint32_t clear_words = 0x22u;
    constexpr std::uint32_t direction_flag = 0x400u;
    auto &gp = state.gp;
    const auto request = gp[edx];
    const auto mark = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    const auto read = [&](std::uint32_t address, unsigned size = 4) {
        return physics_step_detail::r(state.memory, address, size);
    };
    const auto write = [&](std::uint32_t pc, std::uint32_t offset, std::uint32_t value, unsigned size = 4) {
        mark(pc);
        physics_step_detail::w(state.memory, state.observe, pc, request + offset, size, value);
    };

    mark(0xd8bb0u);
    const auto default_scale = read(0x46a0d0u);
    state.xmm[0] = _mm_set_ss(physics_step_detail::f(default_scale));
    mark(0xd8bb8u);
    state.push(0xd8bb8u, gp[edi]);
    mark(0xd8bb9u);
    gp[eax] = state.flags.logic(0, 4);
    mark(0xd8bbbu);
    gp[ecx] = clear_words;
    mark(0xd8bc0u);
    gp[edi] = request;
    const std::uint32_t stride = (state.other_flags & direction_flag) ? 0xfffffffcu : 4u;
    mark(0xd8bc2u);
    while (gp[ecx]) {
        physics_step_detail::w(state.memory, state.observe, 0xd8bc2u, gp[edi], 4, 0);
        gp[edi] += stride;
        --gp[ecx];
        mark(0xd8bc2u);
    }

    mark(0xd8bc4u);
    gp[eax] = read(gp[esp] + 8u);
    write(0xd8bc8u, 0, gp[eax]);
    mark(0xd8bcau);
    state.set(ecx, read(0x48a0b0u, 2), 2, 0);
    write(0xd8bd1u, 0x7cu, gp[ecx], 2);
    mark(0xd8bd5u);
    state.set(ecx, read(0x474c24u, 2), 2, 0);
    mark(0xd8bdcu);
    gp[eax] = state.flags.logic(none, 4);
    write(0xd8bdfu, 0x0cu, none);
    write(0xd8be2u, 0x08u, none);
    write(0xd8be5u, 0x10u, none, 2);
    write(0xd8be9u, 0x14u, none);
    write(0xd8becu, 0x1cu, none);
    write(0xd8befu, 0x20u, none, 2);
    write(0xd8bf3u, 0x22u, gp[ecx], 2);
    write(0xd8bf7u, 0x18u, none);
    write(0xd8bfau, 0x54u, default_scale);
    write(0xd8bffu, 0x58u, default_scale);
    write(0xd8c04u, 0x5cu, default_scale);
    write(0xd8c09u, 0x7eu, none, 2);
    write(0xd8c0du, 0x84u, 0, 1);
    mark(0xd8c14u);
    gp[edi] = state.pop();
    mark(0xd8c15u);
    state.pop();
    gp[esp] += 4u;
}

} // namespace halo2::native_tu15_damage_request_initializer

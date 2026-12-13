#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_tu15_effect_knockback_query_e1b40 {

template<bool LiteralCallbacks, class State, class Origin>
void run_native(State &state, Origin origin) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = state.gp;
    auto &x0 = state.xmm[0];
    auto &x1 = state.xmm[1];
    auto &flags = state.flags;
    const auto native_site = [&state](std::uint32_t pc) {
        if constexpr (LiteralCallbacks) state.instruction_literal(pc);
        else if (state.services.instruction) state.services.instruction(pc);
    };
    const auto read = [&state](std::uint32_t address, unsigned width = 4u) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto scalar = [&](std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(address))));
    };
    const auto store = [&state](std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, pc, address, 4u, value);
    };
    const auto store_scalar = [&](std::uint32_t pc, std::uint32_t address, __m128 value) {
        store(pc, address, std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value))));
    };
    const auto restore = [&](std::uint32_t di_pc, std::uint32_t si_pc) {
        native_site(di_pc);
        edi = state.pop();
        native_site(si_pc);
        esi = state.pop();
    };
    const auto finish = [&](std::uint32_t bp_pc, std::uint32_t bx_pc, std::uint32_t ret_pc) {
        native_site(bp_pc);
        ebp = state.pop();
        native_site(bx_pc);
        ebx = state.pop();
        native_site(ret_pc);
        (void)state.pop();
        esp += 8u;
    };

    native_site(0xe1b40u);
    edx = read(0x4ecbd0u);
    native_site(0xe1b46u);
    edx = read(edx + 0x44u);
    native_site(0xe1b49u);
    native_two_bone_solve::push_word(state, 0xe1b49u, ebx);
    native_site(0xe1b4au);
    native_two_bone_solve::push_word(state, 0xe1b4au, ebp);
    native_site(0xe1b4bu);
    ebp = read(esp + 0x10u);
    native_site(0xe1b4fu);
    native_two_bone_solve::push_word(state, 0xe1b4fu, esi);
    native_site(0xe1b50u);
    esi = ecx;
    native_site(0xe1b52u);
    ecx = eax;
    native_site(0xe1b54u);
    ecx = flags.logic(ecx & 0xffffu, 4u);
    native_site(0xe1b5au);
    ecx *= 3u;
    native_site(0xe1b5du);
    ebx = read(edx + ecx*4u + 8u);
    native_site(0xe1b61u);
    ecx = read(ebx);
    native_site(0xe1b63u);
    edx = read(0x4f0414u);
    native_site(0xe1b69u);
    ecx = flags.logic(ecx & 0xffffu, 4u);
    native_site(0xe1b6fu);
    ecx = flags.shift(ecx, 4u, 4u);
    native_site(0xe1b72u);
    native_two_bone_solve::push_word(state, 0xe1b72u, edi);
    native_site(0xe1b73u);
    edi = read(ecx + edx + 8u);
    native_site(0xe1b77u);
    native_two_bone_solve::push_word(state, 0xe1b77u, 0xe1b7cu);
    origin(state);

    native_site(0xe1b7cu);
    flags.logic(read(edi + 0x264u, 1u) & 1u, 1u);
    native_site(0xe1b83u);
    if (flags.zf) {
        native_site(0xe1b85u);
        x0 = scalar(edi + 0x270u);
        native_site(0xe1b8du);
        x0 = native_world_leaves_detail::ordered_add_ss(x0, scalar(esi + 8u));
        native_site(0xe1b92u);
        store_scalar(0xe1b92u, esi + 8u, x0);
    }

    native_site(0xe1b97u);
    eax = read(edi + 0x264u);
    native_site(0xe1b9du);
    eax = flags.right(eax, 1u, 4u, false);
    native_site(0xe1b9fu);
    flags.logic(eax & 1u, 1u);
    native_site(0xe1ba1u);
    if (!flags.zf) {
        native_site(0xe1ba3u);
        ecx = read(esp + 0x14u);
        native_site(0xe1ba7u);
        x0 = _mm_setzero_ps();
        native_site(0xe1baau);
        store_scalar(0xe1baau, ecx, x0);
        native_site(0xe1baeu);
        edx = read(edi + 0x270u);
        restore(0xe1bb4u, 0xe1bb5u);
        native_site(0xe1bb6u);
        store(0xe1bb6u, ebp, edx);
        finish(0xe1bb9u, 0xe1bbau, 0xe1bbbu);
        return;
    }

    native_site(0xe1bbeu);
    x0 = scalar(edi + 0x26cu);
    native_site(0xe1bc6u);
    x0 = native_tu15_leaves::ordered_difference_ss(x0, scalar(edi + 0x268u));
    native_site(0xe1bceu);
    x0 = native_tu15_leaves::ordered_mul_ss(x0, scalar(ebx + 0x2c4u));
    native_site(0xe1bd6u);
    x1 = scalar(edi + 0x270u);
    native_site(0xe1bdeu);
    x0 = native_world_leaves_detail::ordered_add_ss(x0, scalar(edi + 0x268u));
    native_site(0xe1be6u);
    x1 = native_tu15_leaves::ordered_mul_ss(x1, scalar(0x46a11cu));
    native_site(0xe1beeu);
    eax = read(esp + 0x14u);
    native_site(0xe1bf2u);
    x0 = native_tu15_leaves::ordered_difference_ss(x0, x1);
    native_site(0xe1bf6u);
    store_scalar(0xe1bf6u, eax, x0);
    native_site(0xe1bfau);
    ecx = read(edi + 0x270u);
    restore(0xe1c00u, 0xe1c01u);
    native_site(0xe1c02u);
    store(0xe1c02u, ebp, ecx);
    finish(0xe1c05u, 0xe1c06u, 0xe1c07u);
}

// The original comparison body uses this admission step. The TU1.5
// production binding enters run_native directly.
template<class State, class Origin>
bool run(State &state, Origin origin) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_EFFECT_KNOCKBACK_QUERY_E1B40");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return false;
    run_native<true>(state, origin);
    return true;
}
} // namespace halo2::native_tu15_effect_knockback_query_e1b40

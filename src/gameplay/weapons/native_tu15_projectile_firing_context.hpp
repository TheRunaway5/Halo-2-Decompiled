#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_frame_integer_queries.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_projectile_firing_context {

template<class State, class Dispatch>
struct FiringContext {
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t no_datum = 0xffffffffu;

    State &state;
    Dispatch dispatch;
    decltype(state.gp) &g = state.gp;
    decltype(state.xmm) &x = state.xmm;
    decltype(state.flags) &flags = state.flags;

    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }
    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(physics_step_detail::f(read(pc, address)));
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        state.push(pc, value);
    }
    void call(std::uint32_t pc, std::uint32_t continuation, std::uint32_t target) {
        push(pc, continuation);
        if (pc != 0x1067acu || !native_frame_integer_queries::complete(state, pc, target))
            dispatch(state, target, pc);
    }

    void check_equipped_weapon() {
        g[eax] = read(0x106760u, 0x4ecbd0u);
        push(0x106765u, g[ebp]);
        g[ebp] = read(0x106766u, g[esp] + 8u);
        push(0x10676au, g[esi]);
        g[esi] = read(0x10676bu, g[eax] + 0x44u);
        at(0x10676eu); g[eax] = g[ebp];
        at(0x106770u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0x106775u); g[ecx] = g[eax] * 3u;
        push(0x106778u, g[edi]);
        g[edi] = read(0x106779u, g[esi] + 4u * g[ecx] + 8u);
        g[edx] = read(0x10677du, g[edi] + 0x14u);
        at(0x106780u); state.set(eax, flags.logic(0u, 1), 1);
        at(0x106782u); flags.minus(g[edx], no_datum, 4);
        at(0x106785u);
        if (!flags.zf && attached_to_unit()) {
            if (uses_firing_slot()) {
                at(0x1067fbu); g[edi] = state.pop();
                at(0x1067fcu); g[esi] = state.pop();
                at(0x1067fdu); state.set(eax, 1u, 1);
                at(0x1067ffu); g[ebp] = state.pop();
                at(0x106800u); state.pop(); g[esp] += 4u;
                return;
            }
            at(0x106803u); state.set(eax, flags.logic(0u, 1), 1);
        }
        at(0x106805u); g[edi] = state.pop();
        at(0x106806u); g[esi] = state.pop();
        at(0x106807u); g[ebp] = state.pop();
        at(0x106808u); state.pop(); g[esp] += 4u;
    }

    void damage_scale() {
        at(0xd39d0u); flags.minus(g[eax], no_datum, 4);
        x[1] = scalar(0xd39d3u, 0x46a0d0u);
        at(0xd39dbu); x[0] = x[1];
        at(0xd39deu);
        if (!flags.zf) {
            at(0xd39e4u); flags.minus(g[esi], no_datum, 4);
            at(0xd39e7u);
            if (!flags.zf && read_owner_scale()) {
                clamp_damage_scale();
                return;
            }
        }
        at(0xd3a7au); state.pop();
    }

    template<class Spill>
    void update_barrel_dispersion(Spill spill) {
        at(0x102fb0u); g[esp] = flags.minus(g[esp], 8u, 4);
        push(0x102fb3u, g[ebx]);
        g[ebx] = read(0x102fb4u, 0x4f0414u);
        push(0x102fbau, g[ebp]);
        push(0x102fbbu, g[esi]);
        at(0x102fbcu); g[esi] = g[ecx];
        at(0x102fbeu); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        push(0x102fc4u, g[edi]);
        at(0x102fc5u); g[edi] = g[ecx] * 3u;
        g[ecx] = read(0x102fc8u, 0x4ecbd0u);
        g[edx] = read(0x102fceu, g[ecx] + 0x44u);
        at(0x102fd1u); g[edi] = flags.shift(g[edi], 2u, 4);
        g[ecx] = read(0x102fd4u, g[edx] + g[edi] + 8u);
        g[edx] = read(0x102fd8u, g[ecx]);
        at(0x102fdau); g[edx] = flags.logic(g[edx] & 0xffffu, 4);
        at(0x102fe0u); g[edx] = flags.shift(g[edx], 4u, 4);
        g[ebp] = read(0x102fe3u, g[edx] + g[ebx] + 8u);
        flags.minus(read(0x102fe7u, g[ebp] + 0x2d0u), g[eax], 4);
        at(0x102fedu);
        if (!flags.zf && flags.sf == flags.of) {
            read_dispersion_scale();
            accumulate_dispersion(spill);
        }
        at(0x1030e0u); g[edi] = state.pop();
        at(0x1030e1u); g[esi] = state.pop();
        at(0x1030e2u); g[ebp] = state.pop();
        at(0x1030e3u); g[ebx] = state.pop();
        at(0x1030e4u); g[esp] = flags.plus(g[esp], 8u, 4);
        at(0x1030e7u); state.pop();
    }

private:
    std::uint32_t local(std::uint32_t offset) const { return g[esp] + offset; }

    void store(std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, width, value);
    }

    void read_dispersion_scale() {
        at(0x102ff3u); g[edx] = g[eax];
        at(0x102ff5u); g[eax] = flags.product(g[eax], 0xecu);
        at(0x102ffbu); g[edx] = flags.product(g[edx], 0x34u);
        at(0x102ffeu); g[ebx] = g[ecx] + g[edx] + 0x1a4u;
        g[eax] = flags.plus(g[eax], read(0x103005u, g[ebp] + 0x2d4u), 4);
        push(0x10300bu, g[esi]);
        store(0x10300cu, local(0x18u), g[eax]);
        call(0x103010u, 0x103015u, 0x106760u);
        store(0x103015u, local(0x13u), g[eax], 1);
        g[eax] = read(0x103019u, 0x4ecbd0u);
        g[ecx] = read(0x10301eu, g[eax] + 0x44u);
        g[edi] = read(0x103021u, g[ecx] + g[edi] + 8u);
        state.set(ecx, read(0x103025u, g[edi] + 0x12cu, 1), 1);
        at(0x10302bu); g[eax] = flags.logic(no_datum, 4);
        at(0x10302eu); flags.logic(g[ecx] & 1u, 1);
        at(0x103031u);
        if (!flags.zf) g[eax] = read(0x103033u, g[edi] + 0x154u);
        call(0x103039u, 0x10303eu, 0xd39d0u);
        g[edx] = read(0x10303eu, g[ebp] + 0x12cu);
        x[2] = scalar(0x103044u, 0x46a0d0u);
        at(0x10304cu); g[edx] = flags.right(g[edx], 27u, 4, false);
        at(0x10304fu); flags.logic(g[edx] & 1u, 1);
        at(0x103052u);
        if (!flags.zf) {
            state.set(eax, read(0x103054u, local(0x13u), 1), 1);
            at(0x103058u); flags.logic(g[eax], 1);
            at(0x10305au); x[0] = x[2];
            at(0x10305du);
            if (flags.zf) {
                at(0x10305fu); x[0] = _mm_setzero_ps();
            }
        }
    }

    template<class Spill>
    void accumulate_dispersion(Spill spill) {
        using native_tu15_leaves::ordered_mul_ss;
        using native_world_leaves_detail::ordered_add_ss;
        using physics_step_detail::ext;
        using physics_step_detail::f;
        using physics_step_detail::u;
        auto &fp = state.fp;
        auto limit = [&](std::uint32_t pc) {
            at(pc);
            std::array<std::byte, 8> bits;
            state.memory.read(0x46a1d0u, bits);
            fp.push(static_cast<long double>(std::bit_cast<double>(bits)));
            fp.status &= ~0x200u;
        };
        auto push_single = [&](std::uint32_t pc) {
            fp.push(ext(f(read(pc, local(0x14u)))));
            fp.status &= ~0x200u;
        };

        g[eax] = read(0x103062u, local(0x14u));
        limit(0x103066u);
        g[ecx] = read(0x10306cu, 0x51df54u);
        x[1] = scalar(0x103072u, g[eax] + 0xc4u);
        x[1] = ordered_mul_ss(x[1], scalar(0x10307au, g[ecx] + 4u));
        x[1] = ordered_add_ss(x[1], scalar(0x10307fu, g[ebx] + 0x20u));
        store(0x103084u, local(0x14u), u(_mm_cvtss_f32(x[1])));
        push_single(0x10308au);
        store(0x10308eu, g[ebx] + 0x20u, u(_mm_cvtss_f32(x[1])));
        at(0x103093u); state.compare_and_pop(fp.st(1));
        at(0x103095u); fp.status &= ~0x200u; fp.pop();
        at(0x103097u);
        if (!(flags.cf || flags.zf)) {
            limit(0x103099u);
            at(0x10309fu);
        } else {
            push_single(0x1030a1u);
        }
        at(0x1030a5u);
        physics_step_detail::w(state.memory, state.observe, 0x1030a5u, g[ebx] + 0x20u, 4,
                               spill(fp.st(0), fp.status));
        fp.pop();

        x[3] = scalar(0x1030a8u, g[eax] + 0x50u);
        at(0x1030adu); x[1] = x[2];
        at(0x1030b0u); x[1] = _mm_sub_ss(x[1], x[0]);
        x[1] = ordered_mul_ss(x[1], scalar(0x1030b4u, g[eax] + 0xdcu));
        at(0x1030bcu); x[3] = ordered_mul_ss(x[3], x[0]);
        at(0x1030c0u); x[1] = ordered_add_ss(x[1], x[3]);
        x[1] = ordered_mul_ss(x[1], scalar(0x1030c4u, g[ecx] + 4u));
        x[1] = ordered_add_ss(x[1], scalar(0x1030c9u, g[ebx] + 0x1cu));
        at(0x1030ceu); flags.scalar_compare(x[1], x[2], false);
        store(0x1030d1u, g[ebx] + 0x1cu, u(_mm_cvtss_f32(x[1])));
        at(0x1030d6u);
        if (!(flags.cf || flags.zf)) {
            at(0x1030d8u); x[1] = x[2];
        }
        store(0x1030dbu, g[ebx] + 0x1cu, u(_mm_cvtss_f32(x[1])));
    }

    bool attached_to_unit() {
        at(0x106787u); g[ecx] = g[edx];
        at(0x106789u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        at(0x10678fu); g[ecx] *= 3u;
        g[ecx] = read(0x106792u, g[esi] + 4u * g[ecx] + 8u);
        state.set(ecx, read(0x106796u, g[ecx] + 0xaau, 1), 1);
        push(0x10679cu, g[ebx]);
        at(0x10679du); g[ebx] = 1u;
        at(0x1067a2u); g[ebx] = flags.shift(1u, state.reg(ecx, 1), 4);
        at(0x1067a4u); flags.logic(g[ebx] & 3u, 1);
        at(0x1067a7u); g[ebx] = state.pop();
        at(0x1067a8u);
        return !flags.zf;
    }

    bool uses_firing_slot() {
        at(0x1067aau); g[eax] = g[edx];
        call(0x1067acu, 0x1067b1u, 0xcfb40u);
        at(0x1067b1u); flags.logic(g[eax], 1);
        at(0x1067b3u);
        if (flags.zf) return false;
        g[eax] = read(0x1067b5u, g[edi] + 0x14u);
        at(0x1067b8u); g[ecx] = g[eax];
        at(0x1067bau); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        at(0x1067c0u); g[edx] = g[ecx] * 3u;
        g[ecx] = read(0x1067c3u, g[esi] + 4u * g[edx] + 8u);
        state.set(ecx, std::int8_t(read(0x1067c7u, g[ecx] + 0x212u, 1)), 2);
        call(0x1067cfu, 0x1067d4u, 0xce230u);
        at(0x1067d4u); flags.minus(g[ebp], g[eax], 4);
        at(0x1067d6u);
        if (flags.zf) return true;
        g[eax] = read(0x1067d8u, g[edi] + 0x14u);
        at(0x1067dbu); g[ecx] = g[eax];
        at(0x1067ddu); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        at(0x1067e3u); g[edx] = g[ecx] * 3u;
        g[ecx] = read(0x1067e6u, g[esi] + 4u * g[edx] + 8u);
        state.set(ecx, std::int8_t(read(0x1067eau, g[ecx] + 0x213u, 1)), 2);
        call(0x1067f2u, 0x1067f7u, 0xce230u);
        at(0x1067f7u); flags.minus(g[ebp], g[eax], 4);
        at(0x1067f9u);
        return flags.zf;
    }

    bool read_owner_scale() {
        using physics_step_detail::si;
        g[ecx] = read(0xd39edu, 0x4ecbd0u);
        g[edx] = read(0xd39f3u, g[ecx] + 0x44u);
        at(0xd39f6u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0xd39fbu); g[eax] *= 3u;
        g[eax] = read(0xd39feu, g[edx] + 4u * g[eax] + 8u);
        state.set(ecx, std::int8_t(read(0xd3a02u, g[eax] + 0x212u, 1)), 2);
        at(0xd3a0au); g[edx] = flags.logic(no_datum, 4);
        at(0xd3a0du); flags.minus(g[ecx], no_datum, 2);
        at(0xd3a11u);
        if (!flags.zf) {
            at(0xd3a13u); g[ecx] = std::int16_t(g[ecx]);
            g[edx] = read(0xd3a16u, g[eax] + 4u * g[ecx] + 0x218u);
        }
        at(0xd3a1du); flags.minus(g[edx], g[esi], 4);
        at(0xd3a1fu);
        if (flags.zf) {
            state.set(eax, read(0xd3a21u, g[eax] + 0x1fbu, 1), 1);
            at(0xd3a27u); flags.logic(g[eax], 1);
            at(0xd3a29u);
            if (!flags.zf) {
                at(0xd3a2bu); g[edx] = state.reg(eax, 1);
                g[eax] = read(0xd3a2eu, 0x51df54u);
                at(0xd3a33u); x[0] = _mm_cvtsi32_ss(x[0], si(g[edx]));
                x[0] = _mm_mul_ss(x[0], scalar(0xd3a37u, g[eax] + 4u));
                at(0xd3a3cu);
                return true;
            }
        } else {
            state.set(eax, read(0xd3a3eu, g[eax] + 0x1fau, 1), 1);
            at(0xd3a44u); flags.logic(g[eax], 1);
            at(0xd3a46u);
            if (!flags.zf) {
                g[edx] = read(0xd3a48u, 0x51df54u);
                at(0xd3a4eu); g[ecx] = state.reg(eax, 1);
                at(0xd3a51u); x[0] = _mm_cvtsi32_ss(x[0], si(g[ecx]));
                x[0] = _mm_mul_ss(x[0], scalar(0xd3a55u, g[edx] + 4u));
                return true;
            }
        }
        at(0xd3a77u); x[0] = _mm_setzero_ps();
        return false;
    }

    void clamp_damage_scale() {
        at(0xd3a5au); x[2] = _mm_setzero_ps();
        x[0] = _mm_mul_ss(x[0], scalar(0xd3a5du, 0x46a464u));
        at(0xd3a65u); flags.scalar_compare(x[2], x[0], false);
        at(0xd3a68u);
        if (!(flags.cf || flags.zf)) {
            at(0xd3a6au); x[0] = x[2];
            at(0xd3a6du); state.pop();
            return;
        }
        at(0xd3a6eu); flags.scalar_compare(x[0], x[1], false);
        at(0xd3a71u);
        if (!(flags.cf || flags.zf)) {
            at(0xd3a73u); x[0] = x[1];
            at(0xd3a76u); state.pop();
            return;
        }
        at(0xd3a7au); state.pop();
    }
};

} // namespace halo2::native_tu15_projectile_firing_context

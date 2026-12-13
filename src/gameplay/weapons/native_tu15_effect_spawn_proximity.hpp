#pragma once

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "halo2/multiplayer_sound_listeners_tu15.hpp"

namespace halo2::native_effect_spawn_proximity {
namespace detail {

enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };

template<class State>
class Effect {
    State &state;
    decltype(State::gp) &gp = state.gp;
    decltype(State::xmm) &xmm = state.xmm;
    decltype(State::flags) &flags = state.flags;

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
        native_two_bone_solve::push_word(state, pc, value);
    }
    static __m128 add(__m128 destination, __m128 source) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("addss %1,%0" : "+x"(destination) : "x"(source));
        return destination;
#else
        return _mm_add_ss(destination, source);
#endif
    }

    bool use_view_distance() {
        gp[esi] = read(0x1790b0u, gp[edi] + 0x5cu);
        at(0x1790b3u); flags.logic(gp[esi], 4);
        at(0x1790b5u);
        if (flags.zf) return false;
        flags.minus(read(0x1790bbu, gp[esi] + 0x20u, 2), 0xffffu, 2);
        at(0x1790c0u);
        if (flags.zf) return false;
        gp[ecx] = read(0x1790c6u, 0x51df50u);
        at(0x1790ccu); flags.logic(gp[ecx], 4);
        at(0x1790ceu);
        if (flags.zf) return true;
        state.set(edx, read(0x1790d0u, gp[ecx] + 5u, 1), 1, 0);
        at(0x1790d3u); flags.logic(gp[edx] & 255u, 1);
        at(0x1790d5u);
        return flags.zf;
    }

    bool read_radius_bounds() {
        gp[ecx] = read(0x1790dbu, 0x4f0414u);
        at(0x1790e1u); xmm[0] = _mm_setzero_ps();
        at(0x1790e4u); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0x1790e9u); gp[eax] = flags.shift(gp[eax], 4u, 4);
        gp[eax] = read(0x1790ecu, gp[ecx] + gp[eax] + 8u);
        xmm[4] = scalar(0x1790f0u, gp[eax] + 0x28u);
        xmm[5] = scalar(0x1790f5u, gp[eax] + 0x2cu);
        at(0x1790fau); flags.scalar_compare(xmm[4], xmm[0], true);
        at(0x1790fdu); state.set(eax, flags.bits() | 2u, 1, 8);
        at(0x1790feu); flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
        at(0x179101u);
        if (!flags.pf) return false;
        at(0x179107u); flags.scalar_compare(xmm[5], xmm[0], true);
        at(0x17910au); state.set(eax, flags.bits() | 2u, 1, 8);
        at(0x17910bu); flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
        at(0x17910eu);
        return flags.pf;
    }

    void consider_local_view() {
        using native_tu15_leaves::ordered_mul_ss;
        xmm[1] = scalar(0x17912bu, gp[esi] + 0xcu);
        xmm[1] = _mm_sub_ss(xmm[1], scalar(0x179130u, gp[eax] + 4u));
        xmm[0] = scalar(0x179135u, gp[esi] + 8u);
        xmm[0] = _mm_sub_ss(xmm[0], scalar(0x17913au, gp[eax]));
        xmm[2] = scalar(0x17913eu, gp[esi] + 0x10u);
        xmm[2] = _mm_sub_ss(xmm[2], scalar(0x179143u, gp[eax] + 8u));
        at(0x179148u); xmm[6] = xmm[1];
        at(0x17914bu); xmm[6] = ordered_mul_ss(xmm[6], xmm[1]);
        at(0x17914fu); xmm[0] = ordered_mul_ss(xmm[0], xmm[0]);
        at(0x179153u); xmm[1] = xmm[2];
        at(0x179156u); xmm[0] = add(xmm[0], xmm[6]);
        at(0x17915au); xmm[1] = ordered_mul_ss(xmm[1], xmm[2]);
        at(0x17915eu); xmm[0] = add(xmm[0], xmm[1]);
        at(0x179162u); flags.scalar_compare(xmm[3], xmm[0], false);
        at(0x179165u);
        if (!flags.cf && !flags.zf) {
            at(0x179167u); xmm[3] = xmm[0];
        }
    }

    template<class View>
    void measure_distance(View &view) {
        xmm[3] = scalar(0x179114u, 0x45695cu);
        at(0x17911cu); gp[edx] = flags.logic(0u, 4);
        at(0x17911eu);
        do {
            at(0x179120u); gp[ecx] = gp[edx];
            push(0x179122u, 0x179127u);
            view(state);
            at(0x179127u); flags.logic(gp[eax], 4);
            at(0x179129u);
            if (!flags.zf) consider_local_view();
            at(0x17916au); gp[edx] = flags.increment(gp[edx], 4, false);
            at(0x17916bu); flags.minus(gp[edx], 4u, 4);
            at(0x17916eu);
        } while (flags.sf != flags.of);
    }

    void select_result() {
        using native_tu15_leaves::ordered_mul_ss;
        at(0x179170u); xmm[0] = xmm[4];
        at(0x179173u); xmm[0] = ordered_mul_ss(xmm[0], xmm[4]);
        at(0x179177u); flags.scalar_compare(xmm[0], xmm[3], false);
        at(0x17917au);
        if (!flags.cf && !flags.zf) { finish(true); return; }
        at(0x17917cu); xmm[0] = xmm[5];
        at(0x17917fu); xmm[0] = ordered_mul_ss(xmm[0], xmm[5]);
        at(0x179183u); flags.scalar_compare(xmm[3], xmm[0], false);
        at(0x179186u);
        if (!flags.cf && !flags.zf) {
            at(0x179188u); state.set(ebx, flags.logic(0u, 1), 1, 0);
            at(0x17918au); gp[esi] = state.pop();
            at(0x17918bu); state.set(eax, gp[ebx], 1, 0);
            at(0x17918du); gp[ebx] = state.pop();
            at(0x17918eu); state.pop();
            return;
        }
        gp[edx] = read(0x17918fu, gp[edi] + 0x5cu);
        gp[eax] = static_cast<std::int16_t>(read(0x179192u, gp[edx] + 0x20u, 2));
        at(0x179196u); gp[ecx] = gp[eax];
        at(0x179198u); gp[ecx] = flags.logic(gp[ecx] & 31u, 4);
        at(0x17919bu); gp[edx] = 1u;
        at(0x1791a0u); gp[edx] = flags.shift(gp[edx], gp[ecx], 4);
        at(0x1791a2u); gp[eax] = flags.right(gp[eax], 5u, 4, true);
        flags.logic(read(0x1791a5u, 0x4d1ee0u + gp[eax] * 4u) & gp[edx], 4);
        at(0x1791acu); state.set(ebx, !flags.zf, 1, 0);
        finish(true);
    }

    void finish(bool saved_esi) {
        if (saved_esi) { at(0x1791afu); gp[esi] = state.pop(); }
        at(0x1791b0u); state.set(eax, gp[ebx], 1, 0);
        at(0x1791b2u); gp[ebx] = state.pop();
        at(0x1791b3u); state.pop();
    }

public:
    explicit Effect(State &value) : state(value) {}

    template<class View>
    void run(View &view) {
        gp[eax] = read(0x1790a0u, gp[edi] + 4u);
        at(0x1790a3u); flags.minus(gp[eax], 0xffffffffu, 4);
        push(0x1790a6u, gp[ebx]);
        at(0x1790a7u); state.set(ebx, 1u, 1, 0);
        at(0x1790a9u);
        if (flags.zf) { finish(false); return; }
        push(0x1790afu, gp[esi]);
        if (!use_view_distance() || !read_radius_bounds()) { finish(true); return; }
        measure_distance(view);
        const auto location=gp[esi];
        select_result();
        // Preserve a local hit. A dedicated authority has no renderer mask,
        // so a joined player's middle band uses the all-player PVS instead.
        const auto ears=MultiplayerSoundListenersTu15::remote(state.memory);
        if((gp[eax]&255u) || ears.empty())return;
        const auto word=[&](auto at){return physics_step_detail::r(state.memory,at,4);};
        const auto coord=[&](auto offset){return physics_step_detail::f(word(location+offset));};
        if(MultiplayerSoundListenersTu15::effect_in_range(ears,{coord(8),coord(12),coord(16)},
            _mm_cvtss_f32(xmm[4]),_mm_cvtss_f32(xmm[5]),[&]{
                return MultiplayerSoundListenersTu15::visible_to_players(
                    physics_step_detail::r(state.memory,location+0x20u,2),word);
            }))state.set(eax,1,1,0);
    }
};
} // namespace detail

template<class State, class View>
void run(State &state, View &&view) {
    detail::Effect<State>(state).run(view);
}
} // namespace halo2::native_effect_spawn_proximity

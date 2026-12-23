#pragma once
// Boundary adapter for object loop audio sound-effects update (22C560).
// ABI: stdcall(float dt), RET 4.
#include "audio/native_tu15_object_loop_audio_update_sound_effects_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_update_sound_effects_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_update_sound_effects;
using Outcome = logic::object_loop_audio_update_sound_effects::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_UPDATE_SOUND_EFFECTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_SOUND_EFFECTS");
    return v;
}
enum Branch : unsigned {
    both_slots_inactive,
    slot0_zero_curve,
    slot0_interpolated_active,
    slot0_raw_expired_stopped,
    slot1_active_no_dsp,
    slot1_active_dsp_copied,
    branch_count,
};
static_assert(unsigned(Outcome::slot1_active_dsp_copied) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio update sound effects"}; return v; }

template<class State, class Invoke>
struct Adapter : Port<State> {
    Invoke &invoke;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Invoke &inv)
        : Port<State>(s, c, t, {}), invoke(inv) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }

    Outcome update_sound_effects() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        this->push(0x22c560u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff8u, 4);
        gp[esp] = flags.minus(gp[esp], 0x844u, 4);
        this->push(0x22c56cu, gp[ebx]);
        this->push(0x22c56du, gp[esi]);
        gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
        this->push(0x22c570u, gp[edi]);
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        gp[ecx] = 0xffu;
        gp[edi] = gp[esp] + 0x44cu;
        this->store(0x22c57fu, gp[esp] + 0x448u, 4, gp[edx]);
        {
            const std::uint32_t step = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
            while (gp[ecx]) {
                this->store(0x22c586u, gp[edi], 4, gp[eax]);
                gp[edi] += step;
                --gp[ecx];
            }
        }
        this->store(0x22c588u, gp[esp] + 0x848u, 4, gp[edx]);
        this->store(0x22c58fu, gp[esp] + 0x1cu, 4, gp[eax]);

        Outcome outcome = Outcome::both_slots_inactive;
        for (;;) {
            gp[edx] = this->read(0x22c593u, logic::globals::kActiveEffectSlotsPtr, 4);
            gp[ecx] = gp[eax] + gp[eax] * 4u;
            gp[ebx] = gp[edx] + gp[ecx] * 4u;
            flags.minus(this->read(0x22c59fu, gp[ebx], 1), 0u, 1);
            if (!flags.zf) {
                gp[eax] = flags.minus(gp[eax], 0u, 4);
                this->store(0x22c5abu, gp[esp] + 0x13u, 1, 0u);
                this->store(0x22c5b0u, gp[esp] + 0x18u, 4, 0xffffffffu);
                bool is_slot1 = false;
                if (flags.zf) {
                    gp[esi] = this->read(0x22c5ddu, gp[ebx] + 0x10u, 4);
                    gp[eax] = this->read(0x22c5e0u, gp[ebx] + 0xcu, 4);
                    gp[esi] = flags.product(gp[esi], 0x4cu);
                    gp[ecx] = this->read(0x22c5e6u, logic::globals::kTagTablePtr, 4);
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x22c5ecu, logic::globals::kEpsilon, 4)));
                    gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                    gp[eax] = flags.shift(gp[eax], 4u, 4);
                    gp[edx] = this->read(0x22c5fcu, gp[eax] + gp[ecx] + 8u, 4);
                    gp[eax] = this->read(0x22c600u, gp[edx] + 0x70u, 4);
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x22c603u, gp[esi] + gp[eax] + 0x40u, 4)));
                    gp[esi] = flags.plus(gp[esi], gp[eax], 4);
                    flags.scalar_compare(xmm[1], xmm[0], false);
                    if (!flags.cf && !flags.zf) {
                        xmm[0] = xmm[1];
                    }
                    gp[eax] = this->read(0x22c613u, gp[esi] + 0x48u, 4);
                    flags.logic(gp[eax] & gp[eax], 4);
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x22c618u, gp[ebx] + 8u, 4)));
                    gp[edi] = gp[esi] + 0x44u;
                    xmm[1] = _mm_div_ss(xmm[1], xmm[0]);
                    this->store(0x22c624u, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                    bool used_zero_curve = false;
                    bool interpolated = false;
                    if (flags.zf) {
                        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                        used_zero_curve = true;
                    } else {
                        flags.minus(this->read(0x22c62cu, gp[edi], 4), 0u, 4);
                        if (flags.zf || (flags.sf != flags.of)) {
                            xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                            used_zero_curve = true;
                        } else {
                            gp[eax] = this->read(0x22c631u, gp[esp] + 0x20u, 4);
                            this->push(0x22c635u, 0u);
                            this->push(0x22c637u, gp[eax]);
                            this->call(0x22c638u, 0x22c63du, logic::kEvaluateCurveTarget,
                                       [&](auto &v) { invoke(v, logic::kEvaluateCurveTarget, 0x22c638u); });
                            gp[edi] = this->read(0x22c63du, gp[edi] + 4u, 4);
                            flags.logic(this->read(0x22c640u, gp[edi] + 1u, 1) & 0xf0u, 1);
                            if (flags.zf) {
                                interpolated = true;
                                xmm[3] = _mm_xor_ps(xmm[3], xmm[3]);
                                flags.scalar_compare(xmm[3], xmm[0], false);
                                xmm[2] = _mm_set_ss(as_f32(this->read(0x22c64cu, gp[edi] + 4u, 4)));
                                xmm[1] = _mm_set_ss(as_f32(this->read(0x22c651u, gp[edi] + 8u, 4)));
                                if (!flags.cf && !flags.zf) {
                                    xmm[0] = xmm[3];
                                } else {
                                    xmm[3] = _mm_set_ss(as_f32(this->read(0x22c658u, logic::globals::kOne, 4)));
                                    flags.scalar_compare(xmm[0], xmm[3], false);
                                    if (!flags.cf && !flags.zf) {
                                        xmm[0] = xmm[3];
                                    }
                                }
                                xmm[1] = _mm_sub_ss(xmm[1], xmm[2]);
                                xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                                xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
                                xmm[0] = xmm[1];
                            }
                        }
                    }
                    gp[eax] = this->read(0x22c67cu, gp[esi] + 0x3cu, 4);
                    this->store(0x22c67fu, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    this->call(0x22c685u, 0x22c68au, logic::kLookupEffectTemplateTarget,
                               [&](auto &v) { invoke(v, logic::kLookupEffectTemplateTarget, 0x22c685u); });
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x22c68au, gp[ebx] + 8u, 4)));
                    flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x22c68fu, gp[esi] + 0x40u, 4))), false);
                    this->store(0x22c693u, gp[esp] + 0x18u, 4, gp[eax]);
                    this->store(0x22c697u, gp[esp] + 0x13u, 1, 1u);
                    if (flags.cf || flags.zf) {
                        this->store(0x22c69eu, gp[esp] + 0x13u, 1, 0u);
                        outcome = used_zero_curve ? Outcome::slot0_zero_curve : Outcome::slot0_interpolated_active;
                    } else {
                        outcome = interpolated ? Outcome::slot0_interpolated_active : Outcome::slot0_raw_expired_stopped;
                    }
                } else {
                    gp[eax] = flags.increment(gp[eax], 4, true);
                    if (flags.zf) {
                        is_slot1 = true;
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x22c5c1u, gp[ebx] + 0x10u, 4)));
                        gp[eax] = this->read(0x22c5c6u, gp[ebx] + 0xcu, 4);
                        this->store(0x22c5c9u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                        this->call(0x22c5cfu, 0x22c5d4u, logic::kLookupEffectTemplateTarget,
                                   [&](auto &v) { invoke(v, logic::kLookupEffectTemplateTarget, 0x22c5cfu); });
                        this->store(0x22c5d4u, gp[esp] + 0x18u, 4, gp[eax]);
                    }
                }

                gp[eax] = this->read(0x22c6a3u, gp[ebx] + 4u, 4);
                flags.minus(gp[eax], 0xffffffffu, 4);
                if (!flags.zf) {
                    gp[edx] = this->read(0x22c6abu, logic::globals::kSoundEffectsArrayPtr, 4);
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x22c6b1u, gp[esp] + 0x14u, 4)));
                    gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                    gp[ecx] = gp[eax] + gp[eax] * 4u;
                    gp[eax] = this->read(0x22c6bfu, gp[edx] + 0x44u, 4);
                    this->store(0x22c6c2u, gp[eax] + gp[ecx] * 4u + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                }

                gp[edx] = this->read(0x22c6c8u, gp[esp] + 0x18u, 4);
                gp[ecx] = flags.logic(gp[ecx] | 0xffffffffu, 4);
                this->call(0x22c6cfu, 0x22c6d4u, logic::kResolveEffectDspTarget,
                           [&](auto &v) { invoke(v, logic::kResolveEffectDspTarget, 0x22c6cfu); });
                flags.logic(gp[eax] & gp[eax], 4);
                bool copied_dsp = false;
                if (!flags.zf) {
                    xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                    gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
                    this->store(0x22c6e1u, gp[esp] + 0x40u, 4, gp[edx]);
                    gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                    gp[ecx] = 0xffu;
                    gp[edi] = gp[esp] + 0x44u;
                    {
                        const std::uint32_t step = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
                        while (gp[ecx]) {
                            this->store(0x22c6f0u, gp[edi], 4, gp[eax]);
                            gp[edi] += step;
                            --gp[ecx];
                        }
                    }
                    gp[ecx] = this->read(0x22c6f2u, logic::globals::kEffectParamsTablePtr, 4);
                    this->store(0x22c6f8u, gp[esp] + 0x440u, 4, gp[edx]);
                    gp[edx] = this->read(0x22c6ffu, gp[ecx], 4);
                    gp[eax] = this->read(0x22c701u, gp[ecx] + 4u, 4);
                    gp[ecx] = this->read(0x22c704u, gp[ecx] + 8u, 4);
                    this->store(0x22c707u, gp[esp] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x22c70du, gp[ebx] + 8u, 4)));
                    this->store(0x22c712u, gp[esp] + 0x34u, 4, gp[edx]);
                    this->store(0x22c716u, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x22c71cu, gp[esp] + 0x14u, 4)));
                    gp[edx] = gp[esp] + 0x24u;
                    this->store(0x22c726u, gp[esp] + 0x2cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x22c72cu, logic::globals::kOne, 4)));
                    this->push(0x22c734u, gp[edx]);
                    gp[edx] = this->read(0x22c735u, gp[esp] + 0x1cu, 4);
                    gp[esi] = gp[esp] + 0x44u;
                    this->store(0x22c73du, gp[esp] + 0x34u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    this->store(0x22c743u, gp[esp] + 0x3cu, 4, gp[eax]);
                    this->store(0x22c747u, gp[esp] + 0x40u, 4, gp[ecx]);
                    this->call(0x22c74bu, 0x22c750u, logic::kBuildDspPacketTarget,
                               [&](auto &v) { invoke(v, logic::kBuildDspPacketTarget, 0x22c74bu); });
                    gp[eax] = this->read(0x22c750u, gp[esp] + 0x440u, 4);
                    flags.logic(gp[eax] & gp[eax], 4);
                    if (!flags.zf && (flags.sf == flags.of)) {
                        copied_dsp = true;
                        gp[ecx] = 0x101u;
                        gp[edi] = gp[esp] + 0x448u;
                        const std::uint32_t step = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
                        while (gp[ecx]) {
                            const auto x = this->read(0x22c767u, gp[esi], 4);
                            this->store(0x22c767u, gp[edi], 4, x);
                            gp[esi] += step;
                            gp[edi] += step;
                            --gp[ecx];
                        }
                    }
                }
                if (is_slot1) {
                    outcome = copied_dsp ? Outcome::slot1_active_dsp_copied : Outcome::slot1_active_no_dsp;
                }

                xmm[0] = _mm_set_ss(as_f32(this->read(0x22c769u, gp[ebx] + 8u, 4)));
                set_low_byte(gp[eax], this->read(0x22c76eu, gp[esp] + 0x13u, 1));
                flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                xmm[0] = _mm_add_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x22c774u, gp[ebp] + 8u, 4))));
                this->store(0x22c779u, gp[ebx] + 8u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                if (!flags.zf) {
                    gp[ecx] = this->read(0x22c780u, gp[ebx] + 4u, 4);
                    flags.minus(gp[ecx], 0xffffffffu, 4);
                    if (!flags.zf) {
                        gp[edx] = this->read(0x22c788u, logic::globals::kSoundEffectsArrayPtr, 4);
                        gp[edx] = this->read(0x22c78eu, gp[edx] + 0x44u, 4);
                        gp[eax] = flags.logic(gp[ecx] & 0xffffu, 4);
                        gp[eax] = gp[eax] + gp[eax] * 4u;
                        const auto fl = flags.logic(this->read(0x22c79bu, gp[edx] + gp[eax] * 4u + 4u, 1) | 0x18u, 1);
                        this->store(0x22c79bu, gp[edx] + gp[eax] * 4u + 4u, 1, fl);
                        this->push(0x22c7a0u, 2u);
                        gp[esi] = gp[edx] + gp[eax] * 4u;
                        this->push(0x22c7a5u, gp[ecx]);
                        this->call(0x22c7a6u, 0x22c7abu, logic::kStopEffectTarget,
                                   [&](auto &v) { invoke(v, logic::kStopEffectTarget, 0x22c7a6u); });
                        const auto fl2 = flags.logic(this->read(0x22c7abu, gp[esi] + 4u, 1) | 1u, 1);
                        this->store(0x22c7abu, gp[esi] + 4u, 1, fl2);
                    }
                    this->store(0x22c7afu, gp[ebx], 1, 0u);
                }
                gp[eax] = this->read(0x22c7b2u, gp[esp] + 0x1cu, 4);
            }
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[eax], 2u, 4);
            this->store(0x22c7bau, gp[esp] + 0x1cu, 4, gp[eax]);
            if (flags.sf == flags.of) break;
        }

        gp[eax] = gp[esp] + 0x448u;
        this->push(0x22c7cbu, gp[eax]);
        gp[eax] = this->read(0x22c7ccu, gp[esp] + 0x84cu, 4);
        this->call(0x22c7d3u, 0x22c7d8u, logic::kCommitDspBlocksTarget,
                   [&](auto &v) { invoke(v, logic::kCommitDspBlocksTarget, 0x22c7d3u); });
        gp[edi] = this->pop(0x22c7d8u);
        gp[esi] = this->pop(0x22c7d9u);
        gp[ebx] = this->pop(0x22c7dau);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x22c7ddu);
        this->ret(0x22c7deu, 4u);
        this->publish(0x22c7deu);
        return outcome;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_update_sound_effects::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Invoke>
inline bool bridge(State &s, Reference reference, Invoke invoke) {
    return run_owner(
        s, 0x22c560u, 0x22c7deu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Invoke>{v, c, t, invoke}; });
}
} // namespace halo2::native_object_loop_audio_update_sound_effects_detail

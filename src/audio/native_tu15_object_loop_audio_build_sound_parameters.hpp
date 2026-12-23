#pragma once
// Boundary adapter for object loop audio sound parameter builder (18F9B0).
// ABI: custom(eax=handle, ecx=out_params), RET 0.
#include "audio/native_tu15_object_loop_audio_build_sound_parameters_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity.hpp"
#include "physics/runtime/native_tu15_frame_root_words.hpp"
#include "physics/runtime/native_tu15_frame_packed_color.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_build_sound_parameters_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_build_sound_parameters;
using Outcome = logic::object_loop_audio_build_sound_parameters::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_BUILD_SOUND_PARAMETERS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_BUILD_SOUND_PARAMETERS");
    return v;
}
enum Branch : unsigned {
    type3_projectile_active,
    type3_projectile_fallback,
    type2_particle_active,
    type2_particle_fallback,
    type0_ambient_non_object,
    type1_object_with_overrides,
    type1_object_direct,
    branch_count,
};
static_assert(unsigned(Outcome::type1_object_direct) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio build sound parameters"}; return v; }

template<class State, class Invoke>
struct Adapter : Port<State> {
    Invoke &invoke;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Invoke &inv)
        : Port<State>(s, c, t, {}), invoke(inv) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_ext8(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(v))));
    }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    Outcome finish_epilogue(std::uint32_t ret_pc, Outcome outcome) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edi] = this->pop(ret_pc - 10u);
        gp[esi] = this->pop(ret_pc - 9u);
        gp[ebp] = this->pop(ret_pc - 8u);
        gp[ebx] = this->pop(ret_pc - 7u);
        gp[esp] = flags.plus(gp[esp], 0x80u, 4);
        this->ret(ret_pc, 0u);
        this->publish(ret_pc);
        return outcome;
    }

    Outcome finish_fallback_common(Outcome outcome) {
        auto &gp = this->gp;
        gp[edx] = this->read(0x18facfu, logic::globals::kDefaultPosPtr, 4);
        gp[esi] = gp[edi] + 0x28u;
        this->call(0x18fad8u, 0x18faddu, logic::kPointLocationTarget,
                   [&](auto &v) { invoke(v, logic::kPointLocationTarget, 0x18fad8u); });
        gp[eax] = this->read(0x18faddu, logic::globals::kDefaultDirPtr, 4);
        if (!native_frame_packed_color::transfer_port(*this, 0x18fae2u, 0x18fae7u))
            this->call(0x18fae2u, 0x18fae7u, logic::kEncodeDirTarget,
                       [&](auto &v) { invoke(v, logic::kEncodeDirTarget, 0x18fae2u); });
        this->store(0x18fae7u, gp[edi] + 0x18u, 4, gp[eax]);
        return finish_epilogue(0x18faf4u, outcome);
    }

    Outcome build_parameters() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 0x80u, 4);
        this->push(0x18f9b6u, gp[ebx]);
        this->push(0x18f9b7u, gp[ebp]);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        this->push(0x18f9bdu, gp[esi]);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        this->push(0x18f9c1u, gp[edi]);
        gp[edi] = gp[ecx];
        gp[ecx] = this->read(0x18f9c4u, logic::globals::kLoopingSoundsArrayPtr, 4);
        gp[edx] = this->read(0x18f9cau, gp[ecx] + 0x44u, 4);
        gp[ecx] = this->read(0x18f9cdu, logic::globals::kTagTablePtr, 4);
        gp[esi] = gp[edx] + gp[eax] * 8u;
        gp[eax] = this->read(0x18f9d6u, gp[esi] + 0xcu, 4);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = flags.shift(gp[eax], 4u, 4);
        gp[ebp] = this->read(0x18f9e1u, gp[eax] + gp[ecx] + 8u, 4);
        this->store(0x18f9e5u, gp[edi], 2, 0u);
        set_low_byte(gp[eax], this->read(0x18f9eau, gp[esi] + 3u, 1));
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        gp[eax] = flags.zf ? (gp[esi] + 0x10u) : logic::globals::kDefaultGainPtr;
        gp[eax] = this->read(0x18f9f9u, gp[eax], 4);
        this->store(0x18f9fbu, gp[edi] + 8u, 4, gp[eax]);
        this->store(0x18f9feu, gp[edi] + 2u, 1, 0u);
        set_low_byte(gp[ecx], this->read(0x18fa02u, gp[esi] + 3u, 1));
        gp[eax] = sign_ext8(gp[ecx]);

        gp[eax] = flags.minus(gp[eax], 0u, 4);
        if (flags.zf) {
            flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
            if (flags.zf) {
                gp[eax] = sign_ext16(this->read(0x18fb6fu, gp[esi] + 0x16u, 2));
                flags.minus(gp[eax], 0xffffffffu, 4);
                if (!flags.zf) {
                    this->store(0x18fb78u, gp[edi] + 0x2cu, 2, gp[eax] & 0xffffu);
                    this->store(0x18fb7cu, gp[edi] + 0x28u, 4, 0xffffffffu);
                    set_low_byte(gp[eax], this->read(0x18fb83u, gp[esi] + 3u, 1));
                    flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                    if (flags.zf) {
                        gp[eax] = sign_ext8(this->read(0x18fb8au, gp[esi] + 0x15u, 1));
                    } else {
                        gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
                    }
                    const auto fl1 = flags.logic(this->read(0x18fb93u, gp[edi] + 1u, 1) | 0x10u, 1);
                    this->store(0x18fb93u, gp[edi] + 1u, 1, fl1);
                    this->store(0x18fb97u, gp[edi] + 0x2eu, 2, gp[eax] & 0xffffu);
                }
            }
        } else {
            gp[eax] = flags.minus(gp[eax], 2u, 4);
            if (flags.zf) {
                set_low_byte(gp[eax], this->read(0x18faf5u, gp[edi] + 3u, 1));
                set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) & 0xf1u, 1));
                set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) | 1u, 1));
                this->store(0x18fafcu, gp[edi] + 3u, 1, gp[eax] & 0xffu);
                set_low_byte(gp[ecx], this->read(0x18faffu, gp[esi] + 4u, 1));
                set_low_byte(gp[ecx], flags.right(gp[ecx] & 0xffu, 1u, 1, false));
                flags.logic((gp[ecx] & 0xffu) & 1u, 1);
                if (flags.zf) {
                    gp[esi] = this->read(0x18fb09u, gp[esi] + 0x10u, 4);
                    gp[ecx] = this->read(0x18fb0cu, logic::globals::kParticleEmitterArrayPtr, 4);
                    gp[edx] = gp[edi] + 4u;
                    gp[esi] = flags.logic(gp[esi] & 0xffffu, 4);
                    this->push(0x18fb1bu, gp[edx]);
                    gp[edx] = this->read(0x18fb1cu, gp[ecx] + 0x44u, 4);
                    gp[eax] = gp[esi] + gp[esi] * 4u;
                    gp[edi] = flags.plus(gp[edi], 0xcu, 4);
                    gp[eax] = flags.shift(gp[eax], 5u, 4);
                    this->push(0x18fb28u, gp[edi]);
                    gp[eax] = flags.plus(gp[eax], gp[edx], 4);
                    this->push(0x18fb2bu, gp[eax]);
                    this->call(0x18fb2cu, 0x18fb31u, logic::kParticleSoundParamsTarget,
                               [&](auto &v) { invoke(v, logic::kParticleSoundParamsTarget, 0x18fb2cu); });
                    return finish_epilogue(0x18fb3bu, Outcome::type2_particle_active);
                }
                const auto fl0 = flags.logic(this->read(0x18fb3cu, gp[edi], 1) | 2u, 1);
                this->store(0x18fb3cu, gp[edi], 1, fl0);
                xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                this->store(0x18fb42u, gp[edi] + 4u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
                gp[eax] = gp[edi] + 0xcu;
                this->store(0x18fb4cu, gp[eax] + 0x00u, 4, gp[edx]);
                this->store(0x18fb4eu, gp[eax] + 0x04u, 4, gp[edx]);
                this->store(0x18fb51u, gp[eax] + 0x08u, 4, gp[edx]);
                this->store(0x18fb54u, gp[eax] + 0x0cu, 4, gp[edx]);
                this->store(0x18fb57u, gp[eax] + 0x10u, 4, gp[edx]);
                this->store(0x18fb5au, gp[eax] + 0x14u, 4, gp[edx]);
                this->store(0x18fb5du, gp[eax] + 0x18u, 4, gp[edx]);
                this->store(0x18fb60u, gp[eax] + 0x1cu, 4, gp[edx]);
                this->store(0x18fb63u, gp[eax] + 0x20u, 4, gp[edx]);
                return finish_fallback_common(Outcome::type2_particle_fallback);
            }

            gp[eax] = flags.increment(gp[eax], 4, true);
            if (flags.zf) {
                set_low_byte(gp[edx], this->read(0x18fa21u, gp[edi] + 3u, 1));
                set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) & 0xf1u, 1));
                set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) | 1u, 1));
                this->store(0x18fa2au, gp[edi] + 3u, 1, gp[edx] & 0xffu);
                set_low_byte(gp[eax], this->read(0x18fa2du, gp[esi] + 4u, 1));
                set_low_byte(gp[eax], flags.right(gp[eax] & 0xffu, 1u, 1, false));
                flags.logic((gp[eax] & 0xffu) & 1u, 1);
                bool proj_fallback = !flags.zf;
                if (!proj_fallback) {
                    gp[eax] = this->read(0x18fa36u, gp[esi] + 0x10u, 4);
                    gp[ecx] = gp[edi] + 4u;
                    this->push(0x18fa3cu, gp[ecx]);
                    gp[edx] = gp[esp] + 0x18u;
                    gp[ebx] = gp[edi] + 0xcu;
                    this->push(0x18fa44u, gp[edx]);
                    this->call(0x18fa45u, 0x18fa4au, logic::kEvalProjectileSoundTarget,
                               [&](auto &v) { invoke(v, logic::kEvalProjectileSoundTarget, 0x18fa45u); });
                    set_low_byte(gp[eax], flags.minus(0u, gp[eax] & 0xffu, 1));
                    set_low_byte(gp[eax], flags.borrow(gp[eax] & 0xffu, gp[eax] & 0xffu, 1));
                    set_low_byte(gp[eax], flags.increment(gp[eax] & 0xffu, 1, false));
                    this->store(0x18fa50u, gp[esp] + 0x13u, 1, gp[eax] & 0xffu);
                    proj_fallback = !flags.zf;
                }
                if (!proj_fallback) {
                    gp[eax] = gp[esp] + 0x14u;
                    if (!native_frame_packed_color::transfer_port(*this, 0x18fa5au, 0x18fa5fu))
                        this->call(0x18fa5au, 0x18fa5fu, logic::kEncodeDirTarget,
                                   [&](auto &v) { invoke(v, logic::kEncodeDirTarget, 0x18fa5au); });
                    gp[ecx] = this->read(0x18fa5fu, logic::globals::kProjectileArrayPtr, 4);
                    this->store(0x18fa65u, gp[edi] + 0x18u, 4, gp[eax]);
                    gp[eax] = this->read(0x18fa68u, gp[esi] + 0x10u, 4);
                    gp[edx] = this->read(0x18fa6bu, gp[ecx] + 0x44u, 4);
                    gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                    gp[eax] = flags.product(gp[eax], 0x190u);
                    gp[eax] = gp[eax] + gp[edx] + 0x30u;
                    gp[edx] = this->read(0x18fa7du, gp[eax], 4);
                    gp[ecx] = gp[edi] + 0x1cu;
                    this->store(0x18fa82u, gp[ecx], 4, gp[edx]);
                    gp[edx] = this->read(0x18fa84u, gp[eax] + 4u, 4);
                    this->store(0x18fa87u, gp[ecx] + 4u, 4, gp[edx]);
                    gp[eax] = this->read(0x18fa8au, gp[eax] + 8u, 4);
                    gp[esi] = gp[edi] + 0x28u;
                    gp[edx] = gp[ebx];
                    this->store(0x18fa92u, gp[ecx] + 8u, 4, gp[eax]);
                    this->call(0x18fa95u, 0x18fa9au, logic::kPointLocationTarget,
                               [&](auto &v) { invoke(v, logic::kPointLocationTarget, 0x18fa95u); });
                    return finish_epilogue(0x18faa4u, Outcome::type3_projectile_active);
                }
                const auto fl0 = flags.logic(this->read(0x18faa5u, gp[edi], 1) | 2u, 1);
                this->store(0x18faa5u, gp[edi], 1, fl0);
                xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                this->store(0x18faabu, gp[edi] + 4u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                gp[edx] = gp[edi] + 0xcu;
                this->store(0x18fab5u, gp[edx] + 0x00u, 4, gp[ecx]);
                this->store(0x18fab7u, gp[edx] + 0x04u, 4, gp[ecx]);
                this->store(0x18fabau, gp[edx] + 0x08u, 4, gp[ecx]);
                this->store(0x18fabdu, gp[edx] + 0x0cu, 4, gp[ecx]);
                this->store(0x18fac0u, gp[edx] + 0x10u, 4, gp[ecx]);
                this->store(0x18fac3u, gp[edx] + 0x14u, 4, gp[ecx]);
                this->store(0x18fac6u, gp[edx] + 0x18u, 4, gp[ecx]);
                this->store(0x18fac9u, gp[edx] + 0x1cu, 4, gp[ecx]);
                this->store(0x18faccu, gp[edx] + 0x20u, 4, gp[ecx]);
                return finish_fallback_common(Outcome::type3_projectile_fallback);
            }
        }

        // Common path for type 0 / type 1 / other
        bool used_overrides = false;
        flags.logic(this->read(0x18fb9bu, gp[esi] + 4u, 1) & 1u, 1);
        if (flags.zf) {
            flags.minus(this->read(0x18fba5u, gp[esi] + 3u, 1), 1u, 1);
            if (flags.zf) {
                gp[eax] = this->read(0x18fbabu, gp[esi] + 0x10u, 4);
            } else {
                gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
            }
            gp[ecx] = this->read(0x18fbb3u, logic::globals::kObjectArrayPtr, 4);
            gp[edx] = this->read(0x18fbb9u, gp[ecx] + 0x44u, 4);
            gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
            gp[eax] = gp[eax] + gp[eax] * 2u;
            set_low_byte(gp[ecx], this->read(0x18fbc4u, gp[edx] + gp[eax] * 4u + 3u, 1));
            gp[ebx] = 1u;
            gp[ebx] = flags.shift(gp[ebx], gp[ecx] & 0xffu, 4);
            flags.logic(((gp[ebx] >> 8u) & 0xffu) & 4u, 1);
            if (!flags.zf) {
                used_overrides = true;
                gp[eax] = this->read(0x18fbd8u, gp[esi] + 0x10u, 4);
                xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                gp[ecx] = gp[eax] + gp[eax] * 2u;
                gp[ebx] = this->read(0x18fbe6u, gp[edx] + gp[ecx] * 4u + 8u, 4);
                set_low_byte(gp[edx], this->read(0x18fbeau, gp[ebx] + 0x12cu, 1));
                this->store(0x18fbf0u, gp[edi] + 2u, 1, gp[edx] & 0xffu);
                gp[eax] = this->read(0x18fbf3u, gp[ebx] + 0x130u, 4);
                this->store(0x18fbf9u, gp[edi] + 0x30u, 4, gp[eax]);

                xmm[1] = _mm_set_ss(as_f32(this->read(0x18fbfcu, gp[ebx] + 0x134u, 4)));
                flags.scalar_compare(xmm[1], xmm[0], false);
                if (!flags.cf && !flags.zf) {
                    const auto fl = flags.logic(this->read(0x18fc09u, gp[edi], 1) | 4u, 1);
                    this->store(0x18fc09u, gp[edi], 1, fl);
                    gp[ecx] = this->read(0x18fc0cu, gp[ebx] + 0x134u, 4);
                    this->store(0x18fc12u, gp[edi] + 0x34u, 4, gp[ecx]);
                }

                xmm[1] = _mm_set_ss(as_f32(this->read(0x18fc15u, gp[ebx] + 0x138u, 4)));
                flags.scalar_compare(xmm[1], xmm[0], false);
                if (!flags.cf && !flags.zf) {
                    const auto fl = flags.logic(this->read(0x18fc22u, gp[edi], 1) | 8u, 1);
                    this->store(0x18fc22u, gp[edi], 1, fl);
                    gp[edx] = this->read(0x18fc25u, gp[ebx] + 0x138u, 4);
                    this->store(0x18fc2bu, gp[edi] + 0x38u, 4, gp[edx]);
                }

                xmm[1] = _mm_set_ss(as_f32(this->read(0x18fc2eu, gp[ebx] + 0x13cu, 4)));
                flags.scalar_compare(xmm[1], xmm[0], false);
                if (!flags.cf && !flags.zf) {
                    const auto fl = flags.logic(this->read(0x18fc3bu, gp[edi], 1) | 0x10u, 1);
                    this->store(0x18fc3bu, gp[edi], 1, fl);
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x18fc3eu, gp[ebx] + 0x13cu, 4)));
                    this->call(0x18fc46u, 0x18fc4bu, logic::kQuantizeGainTarget,
                               [&](auto &v) { invoke(v, logic::kQuantizeGainTarget, 0x18fc46u); });
                    xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                    this->store(0x18fc4eu, gp[edi] + 0x3cu, 2, gp[eax] & 0xffffu);
                }

                xmm[1] = _mm_set_ss(as_f32(this->read(0x18fc52u, gp[ebx] + 0x140u, 4)));
                flags.scalar_compare(xmm[1], xmm[0], false);
                if (!flags.cf && !flags.zf) {
                    const auto fl = flags.logic(this->read(0x18fc5fu, gp[edi], 1) | 0x20u, 1);
                    this->store(0x18fc5fu, gp[edi], 1, fl);
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x18fc62u, gp[ebx] + 0x140u, 4)));
                    this->call(0x18fc6au, 0x18fc6fu, logic::kQuantizeGainTarget,
                               [&](auto &v) { invoke(v, logic::kQuantizeGainTarget, 0x18fc6au); });
                    xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                    this->store(0x18fc72u, gp[edi] + 0x3eu, 2, gp[eax] & 0xffffu);
                }

                flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x18fc76u, gp[ebx] + 0x144u, 4))), false);
                if (!flags.cf && !flags.zf) {
                    const auto fl = flags.logic(this->read(0x18fc7fu, gp[edi], 1) | 0x40u, 1);
                    this->store(0x18fc7fu, gp[edi], 1, fl);
                    gp[eax] = this->read(0x18fc82u, gp[ebx] + 0x144u, 4);
                    this->store(0x18fc88u, gp[edi] + 0x40u, 4, gp[eax]);
                }
            }

            flags.minus(this->read(0x18fc8bu, gp[esi] + 3u, 1), 1u, 1);
            if (flags.zf) {
                gp[edx] = this->read(0x18fc91u, gp[esi] + 0x14u, 4);
                gp[eax] = this->read(0x18fc94u, gp[esi] + 0x10u, 4);
                gp[ecx] = gp[edi] + 4u;
                this->push(0x18fc9au, gp[ecx]);
                this->push(0x18fc9bu, gp[edx]);
                this->push(0x18fc9cu, gp[eax]);
                this->call(0x18fc9du, 0x18fca2u, logic::kEvalObjectScaleTarget,
                           [&](auto &v) { invoke(v, logic::kEvalObjectScaleTarget, 0x18fc9du); });
            } else {
                gp[edx] = this->read(0x18fca4u, gp[esi] + 0x14u, 4);
                gp[ecx] = gp[edi] + 4u;
                this->push(0x18fcaau, gp[ecx]);
                gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
                this->push(0x18fcaeu, gp[edx]);
                this->push(0x18fcafu, gp[eax]);
                this->call(0x18fcb0u, 0x18fcb5u, logic::kEvalObjectScaleTarget,
                           [&](auto &v) { invoke(v, logic::kEvalObjectScaleTarget, 0x18fcb0u); });
            }
        } else {
            gp[eax] = this->read(0x18fcb7u, gp[esi] + 8u, 4);
            this->store(0x18fcbau, gp[edi] + 4u, 4, gp[eax]);
        }

        Outcome outcome = Outcome::type0_ambient_non_object;
        flags.minus(this->read(0x18fcbdu, gp[esi] + 3u, 1), 1u, 1);
        if (flags.zf) {
            outcome = used_overrides ? Outcome::type1_object_with_overrides : Outcome::type1_object_direct;
            gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
            gp[ecx] = (gp[ecx] & 0xffff0000u) | (this->read(0x18fcc9u, gp[esi] + 6u, 2) & 0xffffu);
            gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
            flags.minus(gp[ecx] & 0xffffu, 0xffffffffu, 2);
            if (!flags.zf) {
                gp[eax] = gp[ecx];
                gp[ecx] = this->read(0x18fcd7u, gp[esi] + 0x10u, 4);
                this->call(0x18fcdau, 0x18fcdfu, logic::kLookupMarkerTarget,
                           [&](auto &v) { invoke(v, logic::kLookupMarkerTarget, 0x18fcdau); });
            }
            gp[ecx] = this->read(0x18fcdfu, gp[esi] + 0x10u, 4);
            this->push(0x18fce2u, 1u);
            this->push(0x18fce4u, gp[eax]);
            this->push(0x18fce5u, gp[ecx]);
            set_low_byte(gp[ecx], flags.logic((gp[ecx] & 0xffu) ^ (gp[ecx] & 0xffu), 1));
            gp[ebx] = gp[esp] + 0x2cu;
            this->call(0x18fcecu, 0x18fcf1u, logic::kObjectMarkerTransformTarget,
                       [&](auto &v) { invoke(v, logic::kObjectMarkerTransformTarget, 0x18fcecu); });

            gp[edx] = this->read(0x18fcf1u, gp[esp] + 0x80u, 4);
            gp[eax] = this->read(0x18fcf8u, gp[esp] + 0x84u, 4);
            gp[ecx] = gp[edi] + 0xcu;
            this->store(0x18fd02u, gp[ecx], 4, gp[edx]);
            gp[edx] = this->read(0x18fd04u, gp[esp] + 0x88u, 4);
            this->store(0x18fd0bu, gp[ecx] + 4u, 4, gp[eax]);
            gp[eax] = gp[esp] + 0x5cu;
            this->store(0x18fd12u, gp[ecx] + 8u, 4, gp[edx]);
            if (!native_frame_packed_color::transfer_port(*this, 0x18fd15u, 0x18fd1au))
                this->call(0x18fd15u, 0x18fd1au, logic::kEncodeDirTarget,
                           [&](auto &v) { invoke(v, logic::kEncodeDirTarget, 0x18fd15u); });
            this->store(0x18fd1au, gp[edi] + 0x18u, 4, gp[eax]);

            set_low_byte(gp[eax], this->read(0x18fd1du, gp[esi] + 3u, 1));
            set_low_byte(gp[ebx], 1u);
            flags.minus(gp[eax] & 0xffu, gp[ebx] & 0xffu, 1);
            if (flags.zf) {
                gp[eax] = this->read(0x18fd26u, gp[esi] + 0x10u, 4);
            } else {
                gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
            }
            this->push(0x18fd2eu, 0u);
            gp[ecx] = gp[edi] + 0x1cu;
            if (!native_frame_object_velocity::transfer_port(*this, 0x18fd33u, 0x18fd38u))
                this->call(0x18fd33u, 0x18fd38u, logic::kObjectVelocityTarget,
                           [&](auto &v) { invoke(v, logic::kObjectVelocityTarget, 0x18fd33u); });

            flags.minus(this->read(0x18fd38u, gp[esi] + 3u, 1), gp[ebx] & 0xffu, 1);
            if (flags.zf) {
                gp[ecx] = this->read(0x18fd3du, gp[esi] + 0x10u, 4);
            } else {
                gp[ecx] = flags.logic(gp[ecx] | 0xffffffffu, 4);
            }
            gp[eax] = gp[edi] + 0x28u;
            if (!native_frame_root_words::transfer_port(*this, 0x18fd48u, 0x18fd4du, gp[ecx], gp[eax]))
                this->call(0x18fd48u, 0x18fd4du, logic::kObjectClusterTarget,
                           [&](auto &v) { invoke(v, logic::kObjectClusterTarget, 0x18fd48u); });

            flags.minus(this->read(0x18fd4du, gp[esi] + 3u, 1), gp[ebx] & 0xffu, 1);
            if (flags.zf) {
                gp[eax] = this->read(0x18fd52u, gp[esi] + 0x10u, 4);
            } else {
                gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
            }
            this->push(0x18fd5au, 0u);
            gp[ecx] = gp[esp] + 0x17u;
            this->push(0x18fd60u, gp[ecx]);
            this->push(0x18fd61u, gp[eax]);
            this->store(0x18fd62u, gp[esp] + 0x1fu, 1, gp[ebx] & 0xffu);
            this->call(0x18fd66u, 0x18fd6bu, logic::kObjectPlaybackFlagsTarget,
                       [&](auto &v) { invoke(v, logic::kObjectPlaybackFlagsTarget, 0x18fd66u); });

            set_low_byte(gp[edx], this->read(0x18fd6bu, gp[edi] + 3u, 1));
            set_low_byte(gp[ecx], this->read(0x18fd6eu, gp[esp] + 0x13u, 1));
            set_low_byte(gp[ebx], this->read(0x18fd72u, gp[edi] + 3u, 1));
            set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) ^ (gp[ecx] & 0xffu), 1));
            set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) & 0xfu, 1));
            set_low_byte(gp[ebx], flags.logic((gp[ebx] & 0xffu) ^ (gp[edx] & 0xffu), 1));
            this->store(0x18fd7cu, gp[edi] + 3u, 1, gp[ebx] & 0xffu);
            flags.logic(this->read(0x18fd7fu, gp[ebp], 1) & 8u, 1);
            set_low_byte(gp[eax], gp[ebx] & 0xffu);
            if (!flags.zf) {
                flags.logic((gp[eax] & 0xffu) & 0xfu, 1);
                if (flags.zf) {
                    set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) & 0xf1u, 1));
                    set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) | 1u, 1));
                    const auto fl0 = flags.logic(this->read(0x18fd8fu, gp[edi], 1) | 1u, 1);
                    this->store(0x18fd8fu, gp[edi], 1, fl0);
                    this->store(0x18fd99u, gp[edi] + 3u, 1, gp[eax] & 0xffu);
                }
            }
        } else {
            set_low_byte(gp[eax], this->read(0x18fd94u, gp[edi] + 3u, 1));
            set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) & 0xf0u, 1));
            this->store(0x18fd99u, gp[edi] + 3u, 1, gp[eax] & 0xffu);
        }

        set_low_byte(gp[eax], this->read(0x18fd9cu, gp[esi] + 4u, 1));
        set_low_byte(gp[eax], flags.right(gp[eax] & 0xffu, 5u, 1, false));
        flags.logic((gp[eax] & 0xffu) & 1u, 1);
        if (!flags.zf) {
            const auto fl1 = flags.logic(this->read(0x18fda6u, gp[edi] + 1u, 1) | 4u, 1);
            this->store(0x18fda6u, gp[edi] + 1u, 1, fl1);
        }
        return finish_epilogue(0x18fdb4u, outcome);
    }

    void run() {
        const auto outcome = logic::object_loop_audio_build_sound_parameters::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Invoke>
inline bool bridge(State &s, Reference reference, Invoke invoke) {
    return run_owner(
        s, 0x18f9b0u, 0x18fdb4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Invoke>{v, c, t, invoke}; });
}
} // namespace halo2::native_object_loop_audio_build_sound_parameters_detail

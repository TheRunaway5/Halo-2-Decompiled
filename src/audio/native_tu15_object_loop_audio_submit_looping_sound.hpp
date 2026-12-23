#pragma once
// Boundary adapter for object loop audio looping sound submission (220C60).
// ABI: stdcall(8 args), RET 32.
#include "audio/native_tu15_object_loop_audio_submit_looping_sound_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_submit_looping_sound_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_submit_looping_sound;
using Outcome = logic::object_loop_audio_submit_looping_sound::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_SUBMIT_LOOPING_SOUND");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_SUBMIT_LOOPING_SOUND");
    return v;
}
enum Branch : unsigned {
    invalid_tag_or_disabled,
    create_failed,
    stopped_empty_released,
    track_started_new,
    track_alt_crossfaded,
    track_loop_transitioned,
    track_stop_faded_or_ended,
    branch_count,
};
static_assert(unsigned(Outcome::track_stop_faded_or_ended) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio submit looping sound"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::int32_t as_i32(std::uint32_t v) { return std::bit_cast<std::int32_t>(v); }
    static std::uint32_t sign_ext8(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(v))));
    }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    Outcome finish_release_and_return(Outcome outcome) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edi] = this->read(0x220f46u, gp[esp] + 0x14u, 4);
        this->call(0x220f4au, 0x220f4fu, logic::kReleaseLoopInstanceTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kReleaseLoopInstanceTarget, 0x220f4au); });
        set_low_byte(gp[eax], this->read(0x220f4fu, gp[esp] + 0x11u, 1));
        gp[edi] = this->pop(0x220f53u);
        gp[esi] = this->pop(0x220f54u);
        gp[ebp] = this->pop(0x220f55u);
        gp[ebx] = this->pop(0x220f56u);
        gp[esp] = flags.plus(gp[esp], 0x3cu, 4);
        this->ret(0x220f5au, 32u);
        this->publish(0x220f5au);
        return outcome;
    }

    Outcome finish_early_return(Outcome outcome) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        set_low_byte(gp[eax], this->read(0x221628u, gp[esp] + 0x11u, 1));
        gp[edi] = this->pop(0x22162cu);
        gp[esi] = this->pop(0x22162du);
        gp[ebp] = this->pop(0x22162eu);
        gp[ebx] = this->pop(0x22162fu);
        gp[esp] = flags.plus(gp[esp], 0x3cu, 4);
        this->ret(0x221633u, 32u);
        this->publish(0x221633u);
        return outcome;
    }

    Outcome submit_looping_sound() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 0x3cu, 4);
        this->push(0x220c63u, gp[ebx]);
        this->push(0x220c64u, gp[ebp]);
        gp[ebp] = this->read(0x220c65u, gp[esp] + 0x48u, 4);
        this->push(0x220c69u, gp[esi]);
        gp[esi] = this->read(0x220c6au, gp[esp] + 0x60u, 4);
        flags.minus(gp[esi], 2u, 4);
        this->store(0x220c71u, gp[esp] + 0xdu, 1, flags.zf ? 1u : 0u);
        flags.minus(gp[ebp], 0xffffffffu, 4);
        this->push(0x220c79u, gp[edi]);
        if (flags.zf) {
            this->store(0x221623u, gp[esp] + 0x11u, 1, 1u);
            return finish_early_return(Outcome::invalid_tag_or_disabled);
        }

        set_low_byte(gp[eax], this->read(0x220c80u, gp[esp] + 0x68u, 1));
        gp[ebx] = 1u;
        set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) & (gp[ebx] & 0xffu), 1));
        this->store(0x220c8bu, gp[esp] + 0x13u, 1, gp[eax] & 0xffu);
        gp[eax] = this->read(0x220c8fu, logic::globals::kSoundStatePtr, 4);
        set_low_byte(gp[ecx], this->read(0x220c94u, gp[eax] + 0x78u, 1));
        flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
        if (flags.zf) return finish_early_return(Outcome::invalid_tag_or_disabled);
        set_low_byte(gp[ecx], this->read(0x220c9fu, gp[eax] + 0x79u, 1));
        flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
        if (flags.zf) return finish_early_return(Outcome::invalid_tag_or_disabled);
        set_low_byte(gp[ecx], this->read(0x220caau, gp[eax] + 0x7au, 1));
        flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
        if (flags.zf) return finish_early_return(Outcome::invalid_tag_or_disabled);

        gp[ecx] = this->read(0x220cb5u, logic::globals::kTagTablePtr, 4);
        gp[edx] = this->read(0x220cbbu, gp[esp] + 0x60u, 4);
        gp[eax] = flags.logic(gp[ebp] & 0xffffu, 4);
        gp[eax] = flags.shift(gp[eax], 4u, 4);
        gp[eax] = this->read(0x220cc9u, gp[eax] + gp[ecx] + 8u, 4);
        flags.logic(this->read(0x220ccdu, gp[edx] + 3u, 1) & 0xfu, 1);
        this->store(0x220cd1u, gp[esp] + 0x18u, 4, gp[eax]);
        bool spatial_blend = false;
        if (!flags.zf) {
            flags.minus(this->read(0x220cd7u, gp[eax], 1), 0u, 1);
            if (flags.sf) {
                spatial_blend = true;
            }
        }
        if (spatial_blend) {
            gp[edi] = gp[ebp];
            this->store(0x220cdeu, gp[esp] + 0x12u, 1, gp[ebx] & 0xffu);
            gp[edi] = flags.logic(gp[edi] | 0x6000u, 4);
        } else {
            gp[edi] = this->read(0x220ceau, gp[esp] + 0x58u, 4);
            this->store(0x220ceeu, gp[esp] + 0x12u, 1, 0u);
        }

        this->push(0x220cf3u, gp[edi]);
        this->push(0x220cf4u, gp[ebp]);
        this->call(0x220cf5u, 0x220cfau, logic::kFindLoopInstanceTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kFindLoopInstanceTarget, 0x220cf5u); });
        flags.minus(gp[eax], 0xffffffffu, 4);
        this->store(0x220cfdu, gp[esp] + 0x14u, 4, gp[eax]);
        this->store(0x220d01u, gp[esp] + 0x58u, 1, 0u);
        this->store(0x220d06u, gp[esp] + 0x11u, 1, gp[ebx] & 0xffu);
        if (!flags.zf) {
            flags.logic(this->read(0x220d0cu, gp[esp] + 0x68u, 1) & 0x10u, 1);
            if (!flags.zf) {
                flags.logic(gp[esi] & gp[esi], 4);
                if (flags.zf) {
                    this->store(0x220d17u, gp[esp] + 0x64u, 4, gp[ebx]);
                }
            }
        } else {
            gp[eax] = gp[ebx];
            gp[ecx] = gp[esi];
            gp[eax] = flags.shift(gp[eax], gp[ecx] & 0xffu, 4);
            flags.logic((gp[eax] & 0xffu) & 3u, 1);
            if (flags.zf) {
                return finish_early_return(Outcome::invalid_tag_or_disabled);
            }
            gp[ecx] = this->read(0x220d2bu, gp[esp] + 0x5cu, 4);
            gp[edx] = this->read(0x220d2fu, gp[esp] + 0x54u, 4);
            this->push(0x220d33u, gp[ecx]);
            this->push(0x220d34u, gp[edi]);
            this->push(0x220d35u, gp[edx]);
            gp[eax] = gp[ebp];
            this->call(0x220d38u, 0x220d3du, logic::kCreateLoopInstanceTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kCreateLoopInstanceTarget, 0x220d38u); });
            flags.minus(gp[eax], 0xffffffffu, 4);
            this->store(0x220d40u, gp[esp] + 0x14u, 4, gp[eax]);
            this->store(0x220d44u, gp[esp] + 0x58u, 1, gp[ebx] & 0xffu);
            if (flags.zf) {
                gp[edi] = this->pop(0x221610u);
                gp[esi] = this->pop(0x221611u);
                this->store(0x221612u, gp[esp] + 9u, 1, 0u);
                set_low_byte(gp[eax], this->read(0x221617u, gp[esp] + 9u, 1));
                gp[ebp] = this->pop(0x22161bu);
                gp[ebx] = this->pop(0x22161cu);
                gp[esp] = flags.plus(gp[esp], 0x3cu, 4);
                this->ret(0x221620u, 32u);
                this->publish(0x221620u);
                return Outcome::create_failed;
            }
        }

        gp[ecx] = (gp[ecx] & 0xffff0000u) | (this->read(0x220d4eu, gp[esp] + 0x54u, 2) & 0xffffu);
        gp[edx] = this->read(0x220d53u, gp[esp] + 0x60u, 4);
        gp[ebp] = gp[eax];
        gp[eax] = this->read(0x220d59u, logic::globals::kLoopInstancesArrayPtr, 4);
        gp[esi] = this->read(0x220d5eu, gp[eax] + 0x44u, 4);
        gp[ebp] = flags.logic(gp[ebp] & 0xffffu, 4);
        gp[ebp] = flags.product(gp[ebp], 0xd4u);
        gp[ebp] = flags.plus(gp[ebp], gp[esi], 4);
        this->store(0x220d6fu, gp[ebp] + 2u, 2, gp[ecx] & 0xffffu);
        set_low_byte(gp[eax], this->read(0x220d73u, gp[edx], 1));
        set_low_byte(gp[eax], flags.right(gp[eax] & 0xffu, 1u, 1, false));
        flags.logic((gp[ebx] & 0xffu) & (gp[eax] & 0xffu), 1);
        this->store(0x220d79u, gp[esp] + 0x20u, 4, gp[ebp]);
        if (flags.zf) {
            gp[edi] = gp[ebp] + 0xcu;
            gp[ecx] = 0x11u;
            gp[esi] = gp[edx];
            const std::uint32_t step = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
            while (gp[ecx]) {
                const auto x = this->read(0x220d89u, gp[esi], 4);
                this->store(0x220d89u, gp[edi], 4, x);
                gp[esi] += step;
                gp[edi] += step;
                --gp[ecx];
            }
        }

        gp[eax] = this->read(0x220d8bu, gp[esp] + 0x50u, 4);
        gp[ebx] = gp[ebp] + 0xcu;
        this->call(0x220d92u, 0x220d97u, logic::kUpdateLoopParamsTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kUpdateLoopParamsTarget, 0x220d92u); });

        set_low_byte(gp[eax], this->read(0x220d97u, gp[esp] + 0x12u, 1));
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        if (!flags.zf) {
            gp[edx] = this->read(0x220da3u, logic::globals::kSoundStatePtr, 4);
            set_low_byte(gp[ecx], this->read(0x220da9u, gp[ebp] + 0x53u, 1));
            flags.minus(gp[ecx] & 0xffu, this->read(0x220dacu, gp[edx] + 0x7fu, 1), 1);
            if (!flags.zf) {
                gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                this->store(0x220db3u, gp[ebp] + 0xc4u, 4, gp[eax]);
                this->store(0x220db9u, gp[ebp] + 0xc8u, 4, gp[eax]);
                this->store(0x220dbfu, gp[ebp] + 0xccu, 4, gp[eax]);
                this->store(0x220dc5u, gp[ebp] + 0xd0u, 4, gp[eax]);
            }
            set_low_byte(gp[ecx], this->read(0x220dcbu, gp[ebx], 1));
            set_low_byte(gp[ecx], flags.right(gp[ecx] & 0xffu, 3u, 1, false));
            flags.logic((gp[ecx] & 0xffu) & 1u, 1);
            if (!flags.zf) {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x220dd5u, gp[ebp] + 0x44u, 4)));
            } else {
                gp[edx] = this->read(0x220ddcu, gp[esp] + 0x18u, 4);
                xmm[0] = _mm_set_ss(as_f32(this->read(0x220de0u, gp[edx] + 0x10u, 4)));
            }
            this->store(0x220de5u, gp[esp] + 0x60u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            gp[edi] = this->read(0x220debu, gp[esp] + 0x60u, 4);
            gp[eax] = gp[esp] + 0x54u;
            this->push(0x220df3u, gp[eax]);
            this->push(0x220df4u, gp[edi]);
            this->push(0x220df5u, gp[ebx]);
            this->call(0x220df6u, 0x220dfbu, logic::kNearestListenerTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kNearestListenerTarget, 0x220df6u); });
            gp[esi] = gp[eax];
            flags.minus(gp[esi], 0xffffffffu, 4);
            if (!flags.zf) {
                set_low_byte(gp[ecx], this->read(0x220e06u, gp[ebx], 1));
                set_low_byte(gp[ecx], flags.right(gp[ecx] & 0xffu, 2u, 1, false));
                flags.logic((gp[ecx] & 0xffu) & 1u, 1);
                if (!flags.zf) {
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x220e10u, gp[ebp] + 0x40u, 4)));
                } else {
                    gp[edx] = this->read(0x220e17u, gp[esp] + 0x18u, 4);
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x220e1bu, gp[edx] + 0xcu, 4)));
                }
                this->store(0x220e20u, gp[esp] + 0x60u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                xmm[0] = _mm_set_ss(as_f32(this->read(0x220e26u, logic::globals::kEpsilon, 4)));
                xmm[1] = _mm_set_ss(as_f32(this->read(0x220e2eu, gp[esp] + 0x60u, 4)));
                flags.scalar_compare(xmm[1], xmm[0], false);
                if (flags.cf || flags.zf) {
                    this->store(0x220e39u, gp[esp] + 0x60u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                }
                gp[eax] = this->read(0x220e3fu, gp[esp] + 0x54u, 4);
                gp[ecx] = this->read(0x220e43u, gp[esp] + 0x60u, 4);
                this->push(0x220e47u, gp[eax]);
                this->push(0x220e48u, gp[edi]);
                this->push(0x220e49u, gp[ecx]);
                this->call(0x220e4au, 0x220e4fu, logic::kDistanceAttenTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kDistanceAttenTarget, 0x220e4au); });
                gp[eax] = gp[esp] + 0x30u;
                gp[ecx] = gp[ebx];
                this->store(0x220e55u, gp[esp] + 0x50u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                this->call(0x220e5bu, 0x220e60u, logic::kSoundVectorToListenerTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kSoundVectorToListenerTarget, 0x220e5bu); });
                set_low_byte(gp[edx], this->read(0x220e60u, gp[ebp] + 0xfu, 1));
                set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) & 0xfu, 1));
                flags.minus(gp[edx] & 0xffu, 1u, 1);
                if (flags.zf) {
                    gp[ecx] = this->read(0x220e6bu, logic::globals::kSoundStatePtr, 4);
                    gp[eax] = gp[esi] + gp[esi] * 8u + 0x12u;
                    gp[edx] = gp[esp] + 0x30u;
                    gp[ecx] = gp[ecx] + gp[eax] * 8u;
                    gp[esi] = gp[edx];
                    this->call(0x220e7eu, 0x220e83u, logic::kTransformDirTarget,
                               [&](auto &v) { dispatch_fn(v, logic::kTransformDirTarget, 0x220e7eu); });
                }
                xmm[0] = _mm_set_ss(as_f32(this->read(0x220e83u, gp[esp] + 0x54u, 4)));
                flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x220e89u, gp[esp] + 0x60u, 4))), false);
                if (!flags.cf && !flags.zf) {
                    gp[eax] = gp[esp] + 0x30u;
                    this->call(0x220e94u, 0x220e99u, logic::kNormalizeVecTarget,
                               [&](auto &v) { dispatch_fn(v, logic::kNormalizeVecTarget, 0x220e94u); });
                }
                this->push(0x220e99u, 1u);
                gp[edx] = gp[esp] + 0x40u;
                this->push(0x220e9fu, gp[edx]);
                gp[ebx] = gp[esp] + 0x38u;
                this->call(0x220ea4u, 0x220ea9u, logic::kDirToQuadWeightsTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kDirToQuadWeightsTarget, 0x220ea4u); });

                xmm[2] = _mm_set_ss(as_f32(this->read(0x220ea9u, logic::globals::kOne, 4)));
                xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
                gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                for (;;) {
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x220ec0u, gp[esp] + 0x3cu + gp[eax] * 4u, 4)));
                    xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x220ec6u, gp[esp] + 0x50u, 4))));
                    xmm[3] = xmm[0];
                    gp[eax] = flags.increment(gp[eax], 4, false);
                    flags.minus(gp[eax], 4u, 4);
                    xmm[3] = _mm_mul_ss(xmm[3], xmm[0]);
                    xmm[3] = _mm_add_ss(xmm[3], xmm[1]);
                    xmm[1] = xmm[3];
                    if (flags.sf == flags.of) break;
                }
                flags.scalar_compare(xmm[1], xmm[2], false);
                if (!flags.cf && !flags.zf) {
                    xmm[2] = _mm_div_ss(xmm[2], xmm[1]);
                }
                gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                gp[ecx] = gp[ebp] + 0xc4u;
                for (;;) {
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x220f00u, gp[esp] + 0x3cu + gp[eax] * 4u, 4)));
                    xmm[0] = _mm_mul_ss(xmm[0], xmm[2]);
                    xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x220f0au, gp[esp] + 0x50u, 4))));
                    xmm[0] = _mm_add_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x220f10u, gp[ecx], 4))));
                    this->store(0x220f14u, gp[ecx], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    gp[eax] = flags.increment(gp[eax], 4, false);
                    gp[ecx] = flags.plus(gp[ecx], 4u, 4);
                    flags.minus(gp[eax], 4u, 4);
                    if (flags.sf == flags.of) break;
                }
            }
            const auto cleared = flags.logic(this->read(0x220f21u, gp[ebp] + 2u, 1) & 0xfdu, 1);
            this->store(0x220f21u, gp[ebp] + 2u, 1, cleared);
        }

        gp[eax] = this->read(0x220f25u, logic::globals::kSoundStatePtr, 4);
        gp[ebx] = this->read(0x220f2au, gp[esp] + 0x64u, 4);
        flags.minus(gp[ebx], 2u, 4);
        set_low_byte(gp[ecx], this->read(0x220f31u, gp[eax] + 0x7fu, 1));
        this->store(0x220f34u, gp[ebp] + 0x53u, 1, gp[ecx] & 0xffu);
        bool check_empty = flags.zf;
        if (!check_empty) {
            flags.logic(this->read(0x220f39u, gp[ebp] + 0x50u, 1) & 8u, 1);
            check_empty = !flags.zf;
        }
        if (check_empty) {
            set_low_byte(gp[eax], this->read(0x220f3fu, gp[ebp] + 0x51u, 1));
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            if (flags.zf) {
                return finish_release_and_return(Outcome::stopped_empty_released);
            }
        }

        gp[edx] = this->read(0x220f5du, gp[esp] + 0x18u, 4);
        gp[eax] = this->read(0x220f61u, gp[edx] + 0x1cu, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        this->store(0x220f66u, gp[esp] + 0x11u, 1, 0u);
        this->store(0x220f6bu, gp[esp] + 0x50u, 4, 0u);

        Outcome outcome = Outcome::track_stop_faded_or_ended;
        if (!flags.zf && (flags.sf == flags.of)) {
            for (;;) {
                gp[ecx] = this->read(0x220f80u, gp[esp] + 0x50u, 4);
                gp[eax] = this->read(0x220f84u, gp[esp] + 0x18u, 4);
                gp[edi] = this->read(0x220f88u, gp[eax] + 0x20u, 4);
                gp[edx] = flags.product(gp[ecx], 0x58u);
                gp[esi] = gp[ecx] + gp[ecx] * 4u;
                gp[ecx] = this->read(0x220f93u, gp[esp] + 0x20u, 4);
                gp[ebp] = gp[ecx] + gp[esi] * 4u + 0x88u;
                gp[esi] = this->read(0x220f9eu, logic::globals::kDefaultTrackMixPtr, 4);
                gp[edx] = flags.plus(gp[edx], gp[edi], 4);
                gp[esi] = flags.plus(gp[esi], 4u, 4);
                flags.logic(this->read(0x220fa9u, gp[eax], 1) & 0x30u, 1);
                this->store(0x220facu, gp[esp] + 0x54u, 4, gp[edx]);
                this->store(0x220fb0u, gp[esp] + 0x5cu, 4, gp[esi]);
                if (!flags.zf) {
                    gp[eax] = gp[ebp] + 8u;
                    this->store(0x220fb9u, gp[esp] + 0x5cu, 4, gp[eax]);
                }

                set_low_byte(gp[eax], this->read(0x220fbdu, gp[esp] + 0x13u, 1));
                this->store(0x220fc1u, gp[esp] + 0x60u, 1, gp[eax] & 0xffu);
                gp[eax] = this->read(0x220fc5u, gp[edx] + 0x44u, 4);
                gp[esi] = flags.logic(gp[esi] | 0xffffffffu, 4);
                flags.minus(gp[eax], gp[esi], 4);
                if (flags.zf) {
                    flags.minus(this->read(0x220fcfu, gp[edx] + 0x30u, 4), gp[esi], 4);
                    if (flags.zf) {
                        flags.minus(this->read(0x220fd4u, gp[edx] + 0x38u, 4), gp[esi], 4);
                        if (flags.zf) {
                            flags.minus(this->read(0x220fd9u, gp[edx] + 0x4cu, 4), gp[esi], 4);
                            if (flags.zf) {
                                flags.logic(this->read(0x220fdeu, gp[edx] + 4u, 1) & 0x14u, 1);
                                if (flags.zf) {
                                    this->store(0x220fe4u, gp[esp] + 0x60u, 1, 0u);
                                }
                            }
                        }
                    }
                }

                set_low_byte(gp[eax], this->read(0x220fe9u, gp[esp] + 0x58u, 1));
                flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                bool reset_track = false;
                if (!flags.zf) {
                    gp[eax] = this->read(0x220ff1u, gp[ecx] + 0x10u, 4);
                    this->store(0x220ff4u, gp[ebp] + 0x10u, 4, gp[eax]);
                    this->store(0x220ff7u, gp[ebp] + 0xeu, 1, 0u);
                    reset_track = true;
                } else {
                    flags.minus(this->read(0x220ffdu, gp[ebp], 4), gp[esi], 4);
                    if (flags.zf) reset_track = true;
                }
                if (reset_track) {
                    set_low_byte(gp[eax], this->read(0x221002u, gp[esp] + 0x60u, 1));
                    flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                    set_low_byte(gp[eax], flags.zf ? 1u : 0u);
                    set_low_byte(gp[eax], flags.increment(gp[eax] & 0xffu, 1, true));
                    this->store(0x22100du, gp[ebp], 4, gp[esi]);
                    gp[eax] = flags.logic(gp[eax] & 3u, 4);
                    this->store(0x221013u, gp[ebp] + 0xcu, 1, gp[eax] & 0xffu);
                    this->store(0x221016u, gp[ebp] + 0xdu, 1, gp[eax] & 0xffu);
                }

                bool do_stop_path = false;
                flags.logic(gp[ebx] & gp[ebx], 4);
                if (flags.zf) {
                    gp[edi] = this->read(0x221021u, gp[edx] + 0x18u, 4);
                    flags.minus(gp[edi], gp[esi], 4);
                    if (!flags.zf) {
                        outcome = Outcome::track_started_new;
                        gp[edx] = this->read(0x22102cu, gp[esp] + 0x54u, 4);
                        gp[ecx] = this->read(0x221030u, gp[esp] + 0x50u, 4);
                        gp[ebx] = this->read(0x221034u, gp[edx] + 0x28u, 4);
                        gp[eax] = this->read(0x221037u, gp[esp] + 0x14u, 4);
                        this->push(0x22103bu, 0xffffffffu);
                        this->call(0x22103du, 0x221042u, logic::kFindPlayingTrackTarget,
                                   [&](auto &v) { dispatch_fn(v, logic::kFindPlayingTrackTarget, 0x22103du); });
                        gp[edx] = this->read(0x221042u, gp[esp] + 0x50u, 4);
                        gp[esi] = gp[eax];
                        gp[eax] = this->read(0x221048u, gp[esp] + 0x54u, 4);
                        set_low_byte(gp[ecx], this->read(0x22104cu, gp[eax] + 4u, 1));
                        gp[eax] = this->read(0x22104fu, gp[esp] + 0x14u, 4);
                        gp[ebx] = 1u;
                        flags.logic((gp[ebx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                        gp[ecx] = this->read(0x22105au, gp[esp] + 0x5cu, 4);
                        this->push(0x22105eu, gp[ecx]);
                        if (flags.zf) {
                            this->push(0x221061u, gp[ebx]);
                            this->push(0x221062u, gp[edx]);
                            this->push(0x221063u, 0xffffffffu);
                            this->push(0x221065u, gp[edi]);
                            this->push(0x221066u, gp[eax]);
                            this->call(0x221067u, 0x22106cu, logic::kStartTrackSoundTarget,
                                       [&](auto &v) { dispatch_fn(v, logic::kStartTrackSoundTarget, 0x221067u); });
                            this->store(0x22106cu, gp[ebp], 4, gp[eax]);
                        } else {
                            this->push(0x221074u, 0u);
                            this->push(0x221076u, gp[edx]);
                            this->push(0x221077u, 0xffffffffu);
                            this->push(0x221079u, gp[edi]);
                            this->push(0x22107au, gp[eax]);
                            this->call(0x22107bu, 0x221080u, logic::kStartTrackSoundTarget,
                                       [&](auto &v) { dispatch_fn(v, logic::kStartTrackSoundTarget, 0x22107bu); });
                            flags.minus(gp[esi], 0xffffffffu, 4);
                            if (!flags.zf) {
                                gp[ecx] = this->read(0x221085u, gp[esp] + 0x54u, 4);
                                xmm[0] = _mm_set_ss(as_f32(this->read(0x221089u, gp[ecx] + 0xcu, 4)));
                                gp[edx] = this->read(0x22108eu, logic::globals::kSoundChannelsArrayPtr, 4);
                                gp[ecx] = this->read(0x221094u, gp[edx] + 0x44u, 4);
                                gp[edi] = flags.logic(gp[esi] & 0xffffu, 4);
                                gp[edi] = flags.product(gp[edi], 0xbcu);
                                gp[eax] = gp[esi];
                                this->store(0x2210a7u, gp[esp] + 0x2cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                gp[edi] = flags.plus(gp[edi], gp[ecx], 4);
                                this->call(0x2210afu, 0x2210b4u, logic::kSoundChannelLengthTarget,
                                           [&](auto &v) { dispatch_fn(v, logic::kSoundChannelLengthTarget, 0x2210afu); });
                                xmm[0] = _mm_set_ss(as_f32(this->read(0x2210b4u, gp[esp] + 0x2cu, 4)));
                                xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x2210bau, logic::globals::kFadeRateScale, 4))));
                                this->store(0x2210c2u, gp[edi] + 0xb0u, 4, gp[eax]);
                                gp[eax] = std::uint32_t(_mm_cvttss_si32(xmm[0]));
                                this->store(0x2210ccu, gp[edi] + 0xaeu, 2, gp[ebx] & 0xffffu);
                                this->store(0x2210d3u, gp[edi] + 0xb4u, 4, gp[eax]);
                                this->store(0x2210d9u, gp[edi] + 0xb8u, 4, 0xffffffffu);
                                const auto fl = flags.logic(this->read(0x2210e3u, gp[edi] + 4u, 1) | 0x80u, 1);
                                this->store(0x2210e3u, gp[edi] + 4u, 1, fl);
                            }
                            gp[ecx] = this->read(0x2210e7u, gp[esp] + 0x54u, 4);
                            gp[edx] = this->read(0x2210ebu, gp[ecx] + 0xcu, 4);
                            this->push(0x2210eeu, gp[edx]);
                            this->push(0x2210efu, gp[ebx]);
                            gp[ebx] = this->read(0x2210f0u, gp[ebp], 4);
                            this->call(0x2210f3u, 0x2210f8u, logic::kFadeInChannelTarget,
                                       [&](auto &v) { dispatch_fn(v, logic::kFadeInChannelTarget, 0x2210f3u); });
                        }
                        gp[edx] = this->read(0x2210f8u, gp[esp] + 0x54u, 4);
                        gp[ecx] = this->read(0x2210fcu, gp[esp] + 0x20u, 4);
                        this->store(0x221100u, gp[ebp] + 0xcu, 1, 0u);
                        set_low_byte(gp[eax], this->read(0x221104u, gp[ebp] + 0xcu, 1));
                        this->store(0x221107u, gp[ebp] + 0xdu, 1, gp[eax] & 0xffu);
                        gp[esi] = flags.logic(gp[esi] | 0xffffffffu, 4);
                    }
                } else {
                    flags.minus(gp[ebx], 2u, 4);
                    if (flags.zf) do_stop_path = true;
                }

                if (!do_stop_path) {
                    flags.logic(this->read(0x221118u, gp[ecx] + 0x50u, 1) & 8u, 1);
                    if (!flags.zf) do_stop_path = true;
                }

                if (!do_stop_path) {
                    gp[ecx] = this->read(0x221122u, gp[edx] + 4u, 4);
                    gp[edi] = this->read(0x221125u, gp[edx] + 4u, 1);
                    gp[eax] = flags.right(gp[ecx], 1u, 4, false);
                    gp[ebx] = gp[esi];
                    gp[edi] = flags.logic(gp[edi] & 1u, 4);
                    set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) & 1u, 1));
                    this->store(0x221134u, gp[esp] + 0x1cu, 4, gp[ebx]);
                    this->store(0x221138u, gp[esp] + 0x24u, 4, gp[esi]);
                    gp[edi] = flags.zf ? flags.logic(gp[edi] & 0xfffffffbu, 4) : flags.logic(gp[edi] | 4u, 4);
                    flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                    gp[edi] = flags.zf ? flags.logic(gp[edi] & 0xffffffbfu, 4) : flags.logic(gp[edi] | 0x40u, 4);
                    gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
                    set_low_byte(gp[ecx], flags.logic((gp[ecx] & 0xffu) & 1u, 1));
                    gp[edi] = flags.zf ? flags.logic(gp[edi] & 0xfffffff7u, 4) : flags.logic(gp[edi] | 8u, 4);
                    flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                    gp[edi] = flags.zf ? flags.logic(gp[edi] & 0xffffffdfu, 4) : flags.logic(gp[edi] | 0x20u, 4);

                    set_low_byte(gp[ecx], this->read(0x22116eu, gp[ebp] + 0xcu, 1));
                    set_low_byte(gp[eax], this->read(0x221171u, gp[ebp] + 0xdu, 1));
                    flags.minus(gp[ecx] & 0xffu, gp[eax] & 0xffu, 1);
                    bool need_state_walk = true;
                    if (!flags.zf) {
                        gp[eax] = sign_ext8(gp[eax]);
                        gp[eax] = this->read(0x22117bu, logic::globals::kTrackSoundOffTable + gp[eax] * 4u, 4);
                        flags.minus(this->read(0x221182u, gp[eax] + gp[edx] + 4u, 4), gp[esi], 4);
                        if (!flags.zf) {
                            set_low_byte(gp[ebx], this->read(0x221188u, gp[esp] + 0x60u, 1));
                            gp[eax] = 1u;
                            gp[eax] = flags.shift(gp[eax], gp[ecx] & 0xffu, 4);
                            flags.logic((gp[eax] & 0xffu) & 0x58u, 1);
                            set_low_byte(gp[eax], flags.zf ? 0u : 1u);
                            flags.minus(gp[ebx] & 0xffu, gp[eax] & 0xffu, 1);
                            gp[ebx] = this->read(0x22119au, gp[esp] + 0x1cu, 4);
                            if (flags.zf) need_state_walk = false;
                        }
                    }

                    bool skip_start_check = false;
                    if (need_state_walk) {
                        gp[eax] = sign_ext8(gp[ecx]);
                        set_low_byte(gp[ecx], this->read(0x2211a7u, gp[esp] + 0x60u, 1));
                        flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                        if (!flags.zf) {
                            gp[ecx] = this->read(0x2211afu, logic::globals::kTrackNextAltTable + gp[eax] * 4u, 4);
                        } else {
                            gp[ecx] = this->read(0x2211b8u, logic::globals::kTrackNextNormalTable + gp[eax] * 4u, 4);
                        }
                        flags.minus(gp[ecx], gp[eax], 4);
                        if (!flags.zf) {
                            for (;;) {
                                gp[eax] = this->read(0x2211c3u, logic::globals::kTrackSoundOffTable + gp[ecx] * 4u, 4);
                                flags.minus(gp[eax], 0xffffffffu, 4);
                                if (!flags.zf) {
                                    gp[eax] = flags.plus(gp[eax], gp[edx], 4);
                                    if (!flags.zf) {
                                        gp[esi] = this->read(0x2211d3u, gp[eax] + 4u, 4);
                                        flags.minus(gp[esi], 0xffffffffu, 4);
                                        if (!flags.zf) {
                                            gp[ebx] = 1u;
                                            gp[ebx] = flags.shift(gp[ebx], gp[ecx] & 0xffu, 4);
                                            flags.logic(gp[edi] & gp[ebx], 4);
                                            if (flags.zf) {
                                                gp[ebx] = this->read(0x22120eu, gp[eax] + 4u, 4);
                                                break;
                                            }
                                            gp[ebx] = this->read(0x2211e6u, gp[esp] + 0x1cu, 4);
                                            this->store(0x2211eau, gp[esp] + 0x24u, 4, gp[esi]);
                                        }
                                    }
                                }
                                set_low_byte(gp[eax], this->read(0x2211eeu, gp[esp] + 0x60u, 1));
                                flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                                gp[esi] = gp[ecx];
                                if (!flags.zf) {
                                    gp[ecx] = this->read(0x2211f8u, logic::globals::kTrackNextAltTable + gp[ecx] * 4u, 4);
                                } else {
                                    gp[ecx] = this->read(0x221201u, logic::globals::kTrackNextNormalTable + gp[ecx] * 4u, 4);
                                }
                                flags.minus(gp[ecx], gp[esi], 4);
                                if (flags.zf) break;
                            }
                        }

                        gp[eax] = this->read(0x221211u, gp[esp] + 0x24u, 4);
                        flags.minus(gp[eax], 0xffffffffu, 4);
                        this->store(0x221218u, gp[ebp] + 0xdu, 1, gp[ecx] & 0xffu);
                        if (!flags.zf) {
                            gp[ecx] = this->read(0x22121du, gp[esp] + 0x5cu, 4);
                            gp[edx] = this->read(0x221221u, gp[esp] + 0x50u, 4);
                            this->push(0x221225u, gp[ecx]);
                            this->push(0x221226u, 0u);
                            this->push(0x221228u, gp[edx]);
                            this->push(0x221229u, 0xffffffffu);
                            this->push(0x22122bu, gp[eax]);
                            gp[eax] = this->read(0x22122cu, gp[esp] + 0x28u, 4);
                            this->push(0x221230u, gp[eax]);
                            this->call(0x221231u, 0x221236u, logic::kStartTrackSoundTarget,
                                       [&](auto &v) { dispatch_fn(v, logic::kStartTrackSoundTarget, 0x221231u); });
                        }
                        flags.minus(gp[ebx], 0xffffffffu, 4);
                        if (!flags.zf) skip_start_check = true;
                    }

                    bool proceed_play = skip_start_check;
                    if (!skip_start_check) {
                        set_low_byte(gp[ecx], this->read(0x22123bu, gp[ebp] + 0xcu, 1));
                        gp[edx] = 1u;
                        gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
                        set_low_byte(gp[ecx], this->read(0x221245u, gp[esp] + 0x60u, 1));
                        flags.logic((gp[edx] & 0xffu) & 0x58u, 1);
                        set_low_byte(gp[eax], flags.zf ? 0u : 1u);
                        flags.minus(gp[ecx] & 0xffu, gp[eax] & 0xffu, 1);
                        proceed_play = !flags.zf;
                    }

                    if (proceed_play) {
                        gp[eax] = this->read(0x221257u, gp[esp] + 0x64u, 4);
                        flags.logic(gp[eax] & gp[eax], 4);
                        bool force_restart = false;
                        if (flags.zf) {
                            gp[ecx] = this->read(0x22125fu, gp[esp] + 0x54u, 4);
                            flags.logic(this->read(0x221263u, gp[ecx] + 4u, 1) & 1u, 1);
                            if (!flags.zf) force_restart = true;
                        }
                        if (force_restart) {
                            set_low_byte(gp[ecx], 1u);
                        } else {
                            set_low_byte(gp[ecx], flags.logic((gp[ecx] & 0xffu) ^ (gp[ecx] & 0xffu), 1));
                        }

                        gp[eax] = this->read(0x22126fu, gp[ebp], 4);
                        flags.minus(gp[eax], 0xffffffffu, 4);
                        bool try_new_channel = flags.zf;
                        if (!try_new_channel) {
                            flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                            try_new_channel = !flags.zf;
                        }

                        if (!try_new_channel) {
                            gp[edx] = this->read(0x221283u, logic::globals::kSoundChannelsArrayPtr, 4);
                            gp[ecx] = this->read(0x221289u, gp[edx] + 0x44u, 4);
                            gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                            gp[eax] = flags.product(gp[eax], 0xbcu);
                            flags.minus(this->read(0x221297u, gp[eax] + gp[ecx] + 0xcu, 4), gp[ebx], 4);
                            if (!flags.zf) {
                                set_low_byte(gp[ecx], this->read(0x2212a1u, gp[ebp] + 0xcu, 1));
                                gp[edx] = 1u;
                                gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
                                set_low_byte(gp[ecx], this->read(0x2212abu, gp[esp] + 0x60u, 1));
                                flags.logic((gp[edx] & 0xffu) & 0x58u, 1);
                                set_low_byte(gp[eax], flags.zf ? 0u : 1u);
                                flags.minus(gp[ecx] & 0xffu, gp[eax] & 0xffu, 1);
                                if (!flags.zf) {
                                    gp[ecx] = this->read(0x2212bdu, gp[esp] + 0x54u, 4);
                                    flags.logic(this->read(0x2212c1u, gp[ecx] + 4u, 1) & 4u, 1);
                                    if (!flags.zf) {
                                        flags.minus(gp[ebx], 0xffffffffu, 4);
                                        bool do_crossfade = true;
                                        if (flags.zf) {
                                            gp[esi] = flags.logic(gp[esi] | 0xffffffffu, 4);
                                        } else {
                                            gp[edx] = this->read(0x2212d0u, gp[esp] + 0x5cu, 4);
                                            gp[eax] = this->read(0x2212d4u, gp[esp] + 0x14u, 4);
                                            gp[esi] = this->read(0x2212d8u, gp[esp] + 0x50u, 4);
                                            this->push(0x2212dcu, gp[edx]);
                                            this->push(0x2212ddu, 2u);
                                            this->push(0x2212dfu, gp[eax]);
                                            gp[edi] = flags.logic(gp[edi] | 0xffffffffu, 4);
                                            gp[eax] = gp[ebx];
                                            this->call(0x2212e5u, 0x2212eau, logic::kSpawnAltTrackTarget,
                                                       [&](auto &v) { dispatch_fn(v, logic::kSpawnAltTrackTarget, 0x2212e5u); });
                                            gp[esi] = gp[eax];
                                            flags.minus(gp[esi], 0xffffffffu, 4);
                                            if (flags.zf) do_crossfade = false;
                                        }
                                        if (do_crossfade) {
                                            outcome = Outcome::track_alt_crossfaded;
                                            gp[ecx] = this->read(0x2212f5u, gp[esp] + 0x54u, 4);
                                            gp[edx] = this->read(0x2212f9u, gp[ecx] + 0x50u, 4);
                                            gp[edi] = this->read(0x2212fcu, gp[ebp], 4);
                                            this->push(0x2212ffu, gp[edx]);
                                            gp[eax] = gp[esi];
                                            gp[ebx] = 1u;
                                            this->call(0x221307u, 0x22130cu, logic::kCrossfadeChannelTarget,
                                                       [&](auto &v) { dispatch_fn(v, logic::kCrossfadeChannelTarget, 0x221307u); });
                                            set_low_byte(gp[ebx], this->read(0x22130cu, gp[esp] + 0x60u, 1));
                                            flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
                                            set_low_byte(gp[eax], flags.zf ? 1u : 0u);
                                            set_low_byte(gp[eax], flags.increment(gp[eax] & 0xffu, 1, true));
                                            set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) & 3u, 1));
                                            set_low_byte(gp[eax], flags.increment(gp[eax] & 0xffu, 1, false));
                                            this->store(0x22131bu, gp[ebp], 4, gp[esi]);
                                            set_low_byte(gp[ecx], gp[eax] & 0xffu);
                                            this->store(0x221320u, gp[ebp] + 0xcu, 1, gp[eax] & 0xffu);
                                            this->store(0x221323u, gp[ebp] + 0xdu, 1, gp[ecx] & 0xffu);
                                        }
                                    }
                                }
                            }
                        } else {
                            flags.minus(gp[ebx], 0xffffffffu, 4);
                            if (!flags.zf) {
                                gp[eax] = this->read(0x221339u, logic::globals::kTagTablePtr, 4);
                                gp[edx] = flags.logic(gp[ebx] & 0xffffu, 4);
                                gp[edx] = flags.shift(gp[edx], 4u, 4);
                                gp[ecx] = this->read(0x221349u, gp[edx] + gp[eax] + 8u, 4);
                                gp[eax] = sign_ext8(this->read(0x22134du, gp[ecx] + 0xbu, 1));
                                gp[edx] = this->read(0x221351u, logic::globals::kSoundMetadataPtr, 4);
                                gp[esi] = this->read(0x221357u, gp[edx] + 0xcu, 4);
                                gp[edx] = this->read(0x22135au, gp[edx] + 4u, 4);
                                gp[eax] = gp[eax] + gp[eax] * 4u;
                                gp[eax] = gp[esi] + gp[eax] * 4u + 8u;
                                gp[esi] = sign_ext16(this->read(0x221364u, gp[eax], 2));
                                gp[eax] = sign_ext16(this->read(0x221367u, gp[eax] + 2u, 2));
                                xmm[1] = _mm_cvtsi32_ss(xmm[1], as_i32(gp[eax]));
                                gp[eax] = sign_ext16(this->read(0x22136fu, gp[ecx] + 6u, 2));
                                gp[eax] = flags.product(gp[eax], 0x38u);
                                gp[eax] = sign_ext16(this->read(0x221376u, gp[eax] + gp[edx] + 0x18u, 2));
                                xmm[0] = _mm_cvtsi32_ss(xmm[0], as_i32(gp[esi]));
                                xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
                                xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x221383u, gp[ebp] + 0x10u, 4))));
                                xmm[2] = _mm_cvtsi32_ss(xmm[2], as_i32(gp[eax]));
                                xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
                                gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
                                xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
                                this->call(0x221397u, 0x22139cu, logic::kQuantizePitchTarget,
                                           [&](auto &v) { dispatch_fn(v, logic::kQuantizePitchTarget, 0x221397u); });
                                gp[ecx] = this->read(0x22139cu, gp[esp] + 0x50u, 4);
                                gp[edi] = sign_ext16(gp[eax]);
                                gp[eax] = this->read(0x2213a3u, gp[esp] + 0x14u, 4);
                                this->push(0x2213a7u, gp[edi]);
                                this->call(0x2213a8u, 0x2213adu, logic::kFindPlayingTrackTarget,
                                           [&](auto &v) { dispatch_fn(v, logic::kFindPlayingTrackTarget, 0x2213a8u); });
                                gp[esi] = gp[eax];
                                flags.minus(gp[esi], 0xffffffffu, 4);
                                bool have_channel = true;
                                if (flags.zf) {
                                    gp[ecx] = this->read(0x2213b4u, gp[esp] + 0x5cu, 4);
                                    gp[edx] = this->read(0x2213b8u, gp[esp] + 0x50u, 4);
                                    gp[eax] = this->read(0x2213bcu, gp[esp] + 0x14u, 4);
                                    this->push(0x2213c0u, gp[ecx]);
                                    this->push(0x2213c1u, 2u);
                                    this->push(0x2213c3u, gp[edx]);
                                    this->push(0x2213c4u, gp[edi]);
                                    this->push(0x2213c5u, gp[ebx]);
                                    this->push(0x2213c6u, gp[eax]);
                                    this->call(0x2213c7u, 0x2213ccu, logic::kStartTrackSoundTarget,
                                               [&](auto &v) { dispatch_fn(v, logic::kStartTrackSoundTarget, 0x2213c7u); });
                                    gp[esi] = gp[eax];
                                    flags.minus(gp[esi], 0xffffffffu, 4);
                                    if (flags.zf) have_channel = false;
                                }
                                if (have_channel) {
                                    outcome = Outcome::track_loop_transitioned;
                                    gp[eax] = this->read(0x2213d7u, gp[esp] + 0x64u, 4);
                                    flags.logic(gp[eax] & gp[eax], 4);
                                    gp[ebx] = 1u;
                                    bool do_xfade = false;
                                    if (!flags.zf) {
                                        this->push(0x2213f5u, 0x3f000000u);
                                        do_xfade = true;
                                    } else {
                                        gp[ecx] = this->read(0x2213e4u, gp[esp] + 0x54u, 4);
                                        flags.logic(this->read(0x2213e8u, gp[ecx] + 4u, 1) & (gp[ebx] & 0xffu), 1);
                                        if (!flags.zf) {
                                            gp[edx] = gp[ecx];
                                            gp[eax] = this->read(0x2213efu, gp[edx] + 0xcu, 4);
                                            this->push(0x2213f2u, gp[eax]);
                                            do_xfade = true;
                                        }
                                    }
                                    if (do_xfade) {
                                        gp[eax] = gp[esi];
                                        gp[edi] = flags.logic(gp[edi] | 0xffffffffu, 4);
                                        this->call(0x2213ffu, 0x221404u, logic::kCrossfadeChannelTarget,
                                                   [&](auto &v) { dispatch_fn(v, logic::kCrossfadeChannelTarget, 0x2213ffu); });
                                    }
                                    set_low_byte(gp[ecx], this->read(0x221404u, gp[ebp] + 0xdu, 1));
                                    this->store(0x221407u, gp[ebp], 4, gp[esi]);
                                    this->store(0x22140au, gp[ebp] + 0xcu, 1, gp[ecx] & 0xffu);
                                }
                            }
                        }
                    }
                } else {
                    flags.minus(this->read(0x221412u, gp[ecx] + 0x52u, 1), 2u, 1);
                    if (!flags.zf) {
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x22141cu, gp[esp] + 0x6cu, 4)));
                        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x221422u, logic::globals::kZero, 4))), true);
                        gp[eax] = (gp[eax] & 0xffff00ffu) | (((flags.bits() | 2u) & 0xffu) << 8u);
                        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
                        if (flags.pf) {
                            gp[ebp] = this->read(0x22142fu, gp[ebp], 4);
                            flags.minus(gp[ebp], 0xffffffffu, 4);
                            if (!flags.zf) {
                                gp[edx] = this->read(0x22143bu, gp[esp] + 0x6cu, 4);
                                this->push(0x22143fu, gp[ebp]);
                                this->push(0x221440u, gp[edx]);
                                this->call(0x221441u, 0x221446u, logic::kFadeOutChannelTarget,
                                           [&](auto &v) { dispatch_fn(v, logic::kFadeOutChannelTarget, 0x221441u); });
                            }
                        } else {
                            set_low_byte(gp[ecx], this->read(0x22144bu, gp[ebp] + 0xcu, 1));
                            gp[edi] = 1u;
                            gp[edi] = flags.shift(gp[edi], gp[ecx] & 0xffu, 4);
                            gp[ecx] = this->read(0x221455u, gp[esp] + 0x54u, 4);
                            gp[edi] = flags.logic(gp[edi] & 0x58u, 4);
                            bool use_alt_out = false;
                            if (!flags.zf) {
                                gp[eax] = this->read(0x22145eu, gp[ecx] + 4u, 4);
                                flags.logic((gp[eax] & 0xffu) & 0x10u, 1);
                                if (!flags.zf) {
                                    use_alt_out = true;
                                } else {
                                    flags.minus(this->read(0x221465u, gp[ecx] + 0x38u, 4), 0xffffffffu, 4);
                                    if (!flags.zf) use_alt_out = true;
                                }
                            }
                            if (use_alt_out) {
                                gp[esi] = this->read(0x22146bu, gp[ecx] + 0x38u, 4);
                                gp[ebx] = flags.right(gp[eax], 4u, 4, false);
                                this->store(0x221473u, gp[esp] + 0x60u, 1, 1u);
                                set_low_byte(gp[ebx], flags.logic((gp[ebx] & 0xffu) & 1u, 1));
                            } else {
                                gp[eax] = this->read(0x22147du, gp[ecx] + 4u, 4);
                                gp[esi] = this->read(0x221480u, gp[ecx] + 0x28u, 4);
                                gp[ebx] = flags.right(gp[eax], 1u, 4, false);
                                this->store(0x221487u, gp[esp] + 0x60u, 1, 0u);
                                set_low_byte(gp[ebx], flags.logic((gp[ebx] & 0xffu) & 1u, 1));
                            }

                            gp[edx] = this->read(0x22148fu, gp[ebp], 4);
                            flags.minus(gp[edx], 0xffffffffu, 4);
                            bool jump_to_mark_end = false;
                            bool skip_rest = false;
                            if (!flags.zf) {
                                flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
                                bool do_fade = !flags.zf;
                                if (!do_fade) {
                                    flags.minus(gp[esi], 0xffffffffu, 4);
                                    if (!flags.zf) {
                                        jump_to_mark_end = true;
                                    } else {
                                        gp[ecx] = this->read(0x2214a0u, gp[esp] + 0x18u, 4);
                                        flags.logic(this->read(0x2214a4u, gp[ecx], 1) & 2u, 1);
                                        if (!flags.zf) {
                                            skip_rest = true;
                                        } else {
                                            gp[ecx] = this->read(0x2214adu, gp[esp] + 0x54u, 4);
                                            do_fade = true;
                                        }
                                    }
                                }
                                if (do_fade) {
                                    flags.logic(gp[edi] & gp[edi], 4);
                                    if (!flags.zf && (flags.logic((gp[eax] & 0xffu) & 0x10u, 1), !flags.zf)) {
                                        xmm[0] = _mm_set_ss(as_f32(this->read(0x2214b9u, gp[ecx] + 0x54u, 4)));
                                    } else {
                                        xmm[0] = _mm_set_ss(as_f32(this->read(0x2214c0u, gp[ecx] + 0x10u, 4)));
                                    }
                                    this->store(0x2214c5u, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                    this->push(0x2214cbu, gp[edx]);
                                    gp[edx] = this->read(0x2214ccu, gp[esp] + 0x2cu, 4);
                                    this->push(0x2214d0u, gp[edx]);
                                    this->call(0x2214d1u, 0x2214d6u, logic::kFadeOutChannelTarget,
                                               [&](auto &v) { dispatch_fn(v, logic::kFadeOutChannelTarget, 0x2214d1u); });
                                }
                            }

                            if (!skip_rest) {
                                if (!jump_to_mark_end) {
                                    flags.minus(gp[esi], 0xffffffffu, 4);
                                    if (!flags.zf) {
                                        flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
                                        if (!flags.zf) {
                                            gp[eax] = this->read(0x2214dfu, gp[esp] + 0x5cu, 4);
                                            gp[ecx] = this->read(0x2214e3u, gp[esp] + 0x50u, 4);
                                            gp[edx] = this->read(0x2214e7u, gp[esp] + 0x14u, 4);
                                            this->push(0x2214ebu, gp[eax]);
                                            this->push(0x2214ecu, 0u);
                                            this->push(0x2214eeu, gp[ecx]);
                                            this->push(0x2214efu, 0xffffffffu);
                                            this->push(0x2214f1u, gp[esi]);
                                            this->push(0x2214f2u, gp[edx]);
                                            this->call(0x2214f3u, 0x2214f8u, logic::kStartTrackSoundTarget,
                                                       [&](auto &v) { dispatch_fn(v, logic::kStartTrackSoundTarget, 0x2214f3u); });
                                        } else {
                                            jump_to_mark_end = true;
                                        }
                                    }
                                }
                                if (jump_to_mark_end) {
                                    gp[eax] = this->read(0x2214fau, gp[ebp], 4);
                                    flags.minus(gp[eax], 0xffffffffu, 4);
                                    if (!flags.zf) {
                                        gp[ecx] = this->read(0x221502u, logic::globals::kSoundChannelsArrayPtr, 4);
                                        gp[edx] = this->read(0x221508u, gp[ecx] + 0x44u, 4);
                                        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                                        gp[eax] = flags.product(gp[eax], 0xbcu);
                                        gp[eax] = flags.plus(gp[eax], gp[edx], 4);
                                        flags.minus(this->read(0x221518u, gp[eax] + 0xacu, 2), 0xffffffffu, 2);
                                        if (!flags.zf) {
                                            set_low_byte(gp[ecx], this->read(0x221522u, gp[esp] + 0x60u, 1));
                                            flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                                            set_low_byte(gp[edx], flags.zf ? 0u : 1u);
                                            gp[edx] = gp[edx] * 4u + 2u;
                                            this->store(0x221532u, gp[ebp] + 0xdu, 1, gp[edx] & 0xffu);
                                            this->store(0x221535u, gp[eax] + 2u, 1, 3u);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                gp[eax] = this->read(0x221539u, gp[esp] + 0x50u, 4);
                gp[ecx] = this->read(0x22153du, gp[esp] + 0x18u, 4);
                gp[edx] = this->read(0x221541u, gp[ecx] + 0x1cu, 4);
                gp[ebx] = this->read(0x221544u, gp[esp] + 0x64u, 4);
                gp[eax] = flags.increment(gp[eax], 4, false);
                flags.minus(gp[eax], gp[edx], 4);
                this->store(0x22154bu, gp[esp] + 0x50u, 4, gp[eax]);
                if (flags.sf == flags.of) break;
            }
        }

        gp[esi] = this->read(0x221555u, gp[esp] + 0x20u, 4);
        set_low_byte(gp[eax], this->read(0x221559u, gp[esi] + 0x51u, 1));
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        if (flags.zf) {
            set_low_byte(gp[edx], this->read(0x221560u, gp[esi] + 0xcu, 1));
            gp[eax] = gp[esi] + 0xcu;
            set_low_byte(gp[edx], flags.right(gp[edx] & 0xffu, 3u, 1, false));
            flags.logic((gp[edx] & 0xffu) & 1u, 1);
            if (!flags.zf) {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x22156eu, gp[eax] + 0x38u, 4)));
            } else {
                gp[ecx] = this->read(0x221575u, gp[esi] + 4u, 4);
                gp[edx] = this->read(0x221578u, logic::globals::kTagTablePtr, 4);
                gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4);
                gp[ecx] = flags.shift(gp[ecx], 4u, 4);
                gp[ecx] = this->read(0x221587u, gp[ecx] + gp[edx] + 8u, 4);
                xmm[0] = _mm_set_ss(as_f32(this->read(0x22158bu, gp[ecx] + 0x10u, 4)));
            }
            this->store(0x221590u, gp[esp] + 0x64u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            gp[edx] = this->read(0x221596u, gp[esp] + 0x64u, 4);
            this->push(0x22159au, 0u);
            this->push(0x22159cu, gp[edx]);
            this->push(0x22159du, gp[eax]);
            this->call(0x22159eu, 0x2215a3u, logic::kNearestListenerTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kNearestListenerTarget, 0x22159eu); });
            flags.minus(gp[eax], 0xffffffffu, 4);
            if (flags.zf) {
                return finish_release_and_return(Outcome::stopped_empty_released);
            }
        }

        set_low_byte(gp[eax], this->read(0x2215acu, gp[esp] + 0x13u, 1));
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        set_low_byte(gp[eax], this->read(0x2215b2u, gp[esi] + 0x50u, 1));
        set_low_byte(gp[eax], flags.zf ? flags.logic((gp[eax] & 0xffu) & 0xfeu, 1)
                                       : flags.logic((gp[eax] & 0xffu) | 1u, 1));
        this->store(0x2215bdu, gp[esi] + 0x50u, 1, gp[eax] & 0xffu);

        gp[eax] = this->read(0x2215c0u, gp[esp] + 0x68u, 4);
        gp[ecx] = flags.right(gp[eax], 1u, 4, false);
        flags.logic((gp[ecx] & 0xffu) & 1u, 1);
        set_low_byte(gp[ecx], this->read(0x2215cbu, gp[esi] + 0x50u, 1));
        set_low_byte(gp[ecx], flags.zf ? flags.logic((gp[ecx] & 0xffu) & 0xfdu, 1)
                                       : flags.logic((gp[ecx] & 0xffu) | 2u, 1));
        gp[eax] = flags.right(gp[eax], 2u, 4, false);
        flags.logic((gp[eax] & 0xffu) & 1u, 1);
        this->store(0x2215ddu, gp[esi] + 0x50u, 1, gp[ecx] & 0xffu);
        set_low_byte(gp[eax], gp[ecx] & 0xffu);
        if (!flags.zf) {
            set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) | 4u, 1));
            this->store(0x2215e6u, gp[esi] + 0x50u, 1, gp[eax] & 0xffu);
            set_low_byte(gp[eax], this->read(0x2215e9u, gp[esp] + 0x11u, 1));
            gp[edi] = this->pop(0x2215edu);
            this->store(0x2215eeu, gp[esi] + 0x52u, 1, gp[ebx] & 0xffu);
            gp[esi] = this->pop(0x2215f1u);
            gp[ebp] = this->pop(0x2215f2u);
            gp[ebx] = this->pop(0x2215f3u);
            gp[esp] = flags.plus(gp[esp], 0x3cu, 4);
            this->ret(0x2215f7u, 32u);
            this->publish(0x2215f7u);
        } else {
            set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) & 0xfbu, 1));
            this->store(0x2215fcu, gp[esi] + 0x50u, 1, gp[eax] & 0xffu);
            set_low_byte(gp[eax], this->read(0x2215ffu, gp[esp] + 0x11u, 1));
            gp[edi] = this->pop(0x221603u);
            this->store(0x221604u, gp[esi] + 0x52u, 1, gp[ebx] & 0xffu);
            gp[esi] = this->pop(0x221607u);
            gp[ebp] = this->pop(0x221608u);
            gp[ebx] = this->pop(0x221609u);
            gp[esp] = flags.plus(gp[esp], 0x3cu, 4);
            this->ret(0x22160du, 32u);
            this->publish(0x22160du);
        }
        return outcome;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_submit_looping_sound::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
inline bool bridge(State &s, Reference reference, Dispatch dispatch_fn) {
    return run_owner(
        s, 0x220c60u, 0x22160du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch_fn}; });
}
} // namespace halo2::native_object_loop_audio_submit_looping_sound_detail

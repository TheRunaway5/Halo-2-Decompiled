#pragma once
// Boundary adapter for object loop audio reverb slot blender (129170).
// ABI: custom(eax=input_slots), RET 0.
#include "audio/native_tu15_object_loop_audio_blend_reverb_slots_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_blend_reverb_slots_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_blend_reverb_slots;
using Outcome = logic::object_loop_audio_blend_reverb_slots::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_BLEND_REVERB_SLOTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_BLEND_REVERB_SLOTS");
    return v;
}
enum Branch : unsigned {
    all_inputs_invalid_decayed,
    no_free_slot_found,
    snapped_into_idle_slot,
    blended_active_slot,
    branch_count,
};
static_assert(unsigned(Outcome::blended_active_slot) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio blend reverb slots"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }

    Outcome blend_reverb_slots() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 8u, 4);
        xmm[6] = _mm_set_ss(as_f32(this->read(0x129173u, logic::globals::kEpsilon, 4)));
        xmm[5] = _mm_set_ss(as_f32(this->read(0x12917bu, logic::globals::kParamScale, 4)));
        xmm[4] = _mm_xor_ps(xmm[4], xmm[4]);
        xmm[7] = _mm_set_ss(as_f32(this->read(0x129186u, logic::globals::kOne, 4)));
        this->push(0x12918eu, gp[ebp]);
        gp[ebp] = this->read(0x12918fu, logic::globals::kSoundStatePtr, 4);
        this->push(0x129195u, gp[esi]);
        this->push(0x129196u, gp[edi]);
        gp[esi] = gp[eax];
        this->store(0x129199u, gp[esp] + 0xcu, 4, 0u);
        gp[esi] = flags.plus(gp[esi], 8u, 4);
        this->store(0x1291a4u, gp[esp] + 0x10u, 4, logic::kSlotCount);
        this->push(0x1291acu, gp[ebx]);

        Outcome outcome = Outcome::all_inputs_invalid_decayed;
        for (;;) {
            gp[ebx] = this->read(0x1291b0u, gp[esi], 4);
            flags.minus(gp[ebx], 0xffffffffu, 4);
            if (!flags.zf) {
                gp[edi] = flags.logic(gp[edi] | 0xffffffffu, 4);
                gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                gp[edx] = gp[ebp] + logic::kSlotWeightOff;
                for (;;) {
                    gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
                    gp[ebp] = 1u;
                    gp[ebp] = flags.shift(gp[ebp], gp[ecx] & 0xffu, 4);
                    gp[ecx] = flags.right(gp[eax], 5u, 4, true);
                    flags.logic(this->read(0x1291d7u, gp[esp] + 0x10u + gp[ecx] * 4u, 4) & gp[ebp], 4);
                    if (flags.zf) {
                        flags.minus(this->read(0x1291ddu, gp[edx] + 4u, 4), gp[ebx], 4);
                        if (flags.zf) {
                            gp[edi] = gp[eax];
                            break;
                        }
                        flags.scalar_compare(xmm[6], _mm_set_ss(as_f32(this->read(0x1291e2u, gp[edx], 4))), false);
                        if (!flags.cf) {
                            gp[edi] = gp[eax];
                        }
                    }
                    gp[eax] = flags.increment(gp[eax], 4, false);
                    gp[edx] = flags.plus(gp[edx], logic::kSlotStride, 4);
                    flags.minus(gp[eax], logic::kSlotCount, 4);
                    if (flags.sf == flags.of) break;
                }

                flags.minus(gp[edi], 0xffffffffu, 4);
                if (flags.zf) {
                    gp[ebp] = this->read(0x129348u, logic::globals::kSoundStatePtr, 4);
                    if (outcome == Outcome::all_inputs_invalid_decayed) {
                        outcome = Outcome::no_free_slot_found;
                    }
                } else {
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x1291ffu, gp[esi] - 8u, 4)));
                    flags.scalar_compare(xmm[0], xmm[6], false);
                    if (flags.cf || flags.zf) {
                        xmm[0] = xmm[6];
                    }
                    gp[ebp] = this->read(0x12920eu, logic::globals::kSoundStatePtr, 4);
                    xmm[3] = _mm_set_ss(as_f32(this->read(0x129214u, gp[ebp] + logic::kDeltaTimeOff, 4)));
                    gp[edx] = flags.product(gp[edi], logic::kSlotStride);
                    flags.scalar_compare(xmm[6], _mm_set_ss(as_f32(this->read(0x129221u, gp[edx] + gp[ebp] + logic::kSlotWeightOff, 4))), false);
                    gp[eax] = gp[edx] + gp[ebp] + logic::kSlotBaseOff;
                    xmm[3] = _mm_div_ss(xmm[3], xmm[0]);
                    if (!flags.cf) {
                        outcome = Outcome::snapped_into_idle_slot;
                        gp[ecx] = this->read(0x129236u, gp[esi] + 4u, 4);
                        this->store(0x129239u, gp[eax] + 0xcu, 4, gp[ecx]);
                        gp[edx] = this->read(0x12923cu, gp[esi] + 8u, 4);
                        this->store(0x12923fu, gp[eax] + 0x10u, 4, gp[edx]);
                    } else {
                        outcome = Outcome::blended_active_slot;
                        xmm[1] = _mm_set_ss(as_f32(this->read(0x129244u, gp[esi] + 4u, 4)));
                        xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x129249u, gp[eax] + 0xcu, 4))));
                        xmm[0] = _mm_mul_ss(xmm[3], xmm[5]);
                        xmm[2] = _mm_sub_ss(xmm[4], xmm[0]);
                        flags.scalar_compare(xmm[2], xmm[1], false);
                        if (!flags.cf && !flags.zf) {
                            xmm[1] = xmm[2];
                        } else {
                            flags.scalar_compare(xmm[1], xmm[0], false);
                            if (!flags.cf && !flags.zf) {
                                xmm[1] = xmm[0];
                            }
                        }
                        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x12926eu, gp[eax] + 0xcu, 4))));
                        this->store(0x129273u, gp[eax] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));

                        xmm[1] = _mm_set_ss(as_f32(this->read(0x129278u, gp[esi] + 8u, 4)));
                        xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x12927du, gp[eax] + 0x10u, 4))));
                        flags.scalar_compare(xmm[2], xmm[1], false);
                        if (!flags.cf && !flags.zf) {
                            xmm[0] = xmm[2];
                        } else {
                            flags.scalar_compare(xmm[1], xmm[0], false);
                            if (flags.cf || flags.zf) {
                                xmm[0] = xmm[1];
                            }
                        }
                        xmm[1] = _mm_set_ss(as_f32(this->read(0x129294u, gp[eax] + 0x10u, 4)));
                        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
                        this->store(0x12929du, gp[eax] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                    }

                    xmm[1] = _mm_set_ss(as_f32(this->read(0x1292a2u, gp[esi] + 0x10u, 4)));
                    xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1292a7u, gp[eax] + 0x18u, 4))));
                    xmm[0] = _mm_sub_ss(xmm[4], xmm[3]);
                    flags.scalar_compare(xmm[0], xmm[1], false);
                    if (!flags.cf && !flags.zf) {
                        xmm[1] = xmm[0];
                    } else {
                        flags.scalar_compare(xmm[1], xmm[3], false);
                        if (!flags.cf && !flags.zf) {
                            xmm[1] = xmm[3];
                        }
                    }
                    xmm[2] = _mm_set_ss(as_f32(this->read(0x1292c5u, gp[eax] + 0x18u, 4)));
                    xmm[2] = _mm_add_ss(xmm[2], xmm[1]);
                    this->store(0x1292ceu, gp[eax] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));

                    xmm[1] = _mm_set_ss(as_f32(this->read(0x1292d3u, gp[esi] + 0xcu, 4)));
                    xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1292d8u, gp[eax] + 0x14u, 4))));
                    flags.scalar_compare(xmm[0], xmm[1], false);
                    if (!flags.cf && !flags.zf) {
                        xmm[1] = xmm[0];
                    } else {
                        flags.scalar_compare(xmm[1], xmm[3], false);
                        if (!flags.cf && !flags.zf) {
                            xmm[1] = xmm[3];
                        }
                    }
                    xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1292efu, gp[eax] + 0x14u, 4))));
                    this->store(0x1292f4u, gp[eax] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));

                    xmm[1] = _mm_sub_ss(xmm[7], _mm_set_ss(as_f32(this->read(0x1292fcu, gp[eax] + 4u, 4))));
                    flags.scalar_compare(xmm[0], xmm[1], false);
                    if (flags.cf || flags.zf) {
                        flags.scalar_compare(xmm[1], xmm[3], false);
                        xmm[0] = xmm[3];
                        if (flags.cf || flags.zf) {
                            xmm[0] = xmm[1];
                        }
                    }
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x129311u, gp[eax] + 4u, 4)));
                    xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
                    this->store(0x12931au, gp[eax] + 4u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));

                    gp[ecx] = this->read(0x12931fu, gp[esi] - 8u, 4);
                    this->store(0x129322u, gp[eax], 4, gp[ecx]);
                    gp[edx] = this->read(0x129324u, gp[esi], 4);
                    this->store(0x129326u, gp[eax] + 8u, 4, gp[edx]);

                    gp[ecx] = flags.logic(gp[edi] & 0x1fu, 4);
                    gp[eax] = flags.right(gp[edi], 5u, 4, true);
                    gp[edx] = 1u;
                    gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
                    gp[ecx] = this->read(0x12933au, gp[esp] + 0x10u + gp[eax] * 4u, 4);
                    gp[eax] = gp[esp] + 0x10u + gp[eax] * 4u;
                    gp[ecx] = flags.logic(gp[ecx] | gp[edx], 4);
                    this->store(0x129344u, gp[eax], 4, gp[ecx]);
                }
            }

            gp[eax] = this->read(0x12934eu, gp[esp] + 0x14u, 4);
            gp[esi] = flags.plus(gp[esi], logic::kSlotStride, 4);
            gp[eax] = flags.increment(gp[eax], 4, true);
            this->store(0x129356u, gp[esp] + 0x14u, 4, gp[eax]);
            if (flags.zf) break;
        }

        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        gp[edx] = gp[ebp] + logic::kSlotWeightOff;
        gp[ebx] = this->pop(0x129368u);

        for (;;) {
            gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
            gp[esi] = 1u;
            gp[esi] = flags.shift(gp[esi], gp[ecx] & 0xffu, 4);
            gp[ecx] = flags.right(gp[eax], 5u, 4, true);
            flags.logic(this->read(0x129381u, gp[esp] + 0xcu + gp[ecx] * 4u, 4) & gp[esi], 4);
            if (flags.zf) {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x129387u, gp[edx] - 4u, 4)));
                flags.scalar_compare(xmm[0], xmm[6], false);
                xmm[1] = (!flags.cf && !flags.zf) ? xmm[0] : xmm[6];
                xmm[0] = _mm_set_ss(as_f32(this->read(0x129399u, gp[ebp] + logic::kDeltaTimeOff, 4)));
                xmm[0] = _mm_div_ss(xmm[0], xmm[1]);
                xmm[1] = _mm_sub_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x1293a8u, gp[edx], 4))));
                xmm[2] = _mm_sub_ss(xmm[4], xmm[0]);
                flags.scalar_compare(xmm[2], xmm[1], false);
                if (!flags.cf && !flags.zf) {
                    xmm[0] = xmm[2];
                } else {
                    flags.scalar_compare(xmm[1], xmm[0], false);
                    if (flags.cf || flags.zf) {
                        xmm[0] = xmm[1];
                    }
                }
                xmm[1] = _mm_set_ss(as_f32(this->read(0x1293c5u, gp[edx], 4)));
                xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
                this->store(0x1293cdu, gp[edx], 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            }
            gp[eax] = flags.increment(gp[eax], 4, false);
            gp[edx] = flags.plus(gp[edx], logic::kSlotStride, 4);
            flags.minus(gp[eax], logic::kSlotCount, 4);
            if (flags.sf == flags.of) break;
        }

        gp[edi] = this->pop(0x1293dau);
        gp[esi] = this->pop(0x1293dbu);
        gp[ebp] = this->pop(0x1293dcu);
        gp[esp] = flags.plus(gp[esp], 8u, 4);
        this->ret(0x1293e0u, 0u);
        this->publish(0x1293e0u);
        return outcome;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_blend_reverb_slots::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference reference) {
    return run_owner(
        s, 0x129170u, 0x1293e0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_object_loop_audio_blend_reverb_slots_detail

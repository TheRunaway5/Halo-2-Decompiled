#pragma once
// Boundary adapter for object loop audio per-loop update (18D5A0).
// ABI: stdcall(datum_handle), RET 4.
#include "audio/native_tu15_object_loop_audio_update_looping_sound_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_update_looping_sound_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_update_looping_sound;
using Outcome = logic::object_loop_audio_update_looping_sound::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_UPDATE_LOOPING_SOUND");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_LOOPING_SOUND");
    return v;
}
enum Branch : unsigned {
    already_stopped_kept,
    stopped_and_freed,
    out_of_listener_radius,
    submitted_active_finished,
    submitted_active_stop_dispatched,
    submitted_fadeout_fading,
    submitted_fadeout_completed,
    branch_count,
};
static_assert(unsigned(Outcome::submitted_fadeout_completed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio update looping sound"}; return v; }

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

    Outcome update_looping_sound() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 0xacu, 4);
        gp[edx] = this->read(0x18d5a6u, logic::globals::kTagTablePtr, 4);
        this->push(0x18d5acu, gp[ebx]);
        this->push(0x18d5adu, gp[ebp]);
        this->push(0x18d5aeu, gp[esi]);
        this->push(0x18d5afu, gp[edi]);
        gp[edi] = this->read(0x18d5b0u, gp[esp] + 0xc0u, 4);
        gp[eax] = flags.logic(gp[edi] & 0xffffu, 4);
        gp[esi] = gp[eax] + gp[eax] * 2u;
        gp[eax] = this->read(0x18d5c1u, logic::globals::kLoopingSoundsArrayPtr, 4);
        gp[ebp] = this->read(0x18d5c6u, gp[eax] + 0x44u, 4);
        gp[esi] = flags.shift(gp[esi], 3u, 4);
        gp[ecx] = this->read(0x18d5ccu, gp[ebp] + gp[esi] + 0xcu, 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x18d5d0u, gp[ebp] + gp[esi] + 8u, 4)));
        gp[ebp] = flags.plus(gp[ebp], gp[esi], 4);
        gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4);
        gp[ecx] = flags.shift(gp[ecx], 4u, 4);
        gp[eax] = this->read(0x18d5e1u, gp[ecx] + gp[edx] + 8u, 4);
        this->store(0x18d5e5u, gp[esp] + 0x14u, 4, gp[eax]);
        this->store(0x18d5e9u, gp[esp] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        gp[eax] = (gp[eax] & 0xffff0000u) | (this->read(0x18d5efu, gp[ebp] + 4u, 2) & 0xffffu);
        set_low_byte(gp[ebx], (gp[eax] >> 8u) & 0xffu);
        set_low_byte(gp[ebx], flags.logic((gp[ebx] & 0xffu) & 1u, 1));
        set_low_byte(gp[ecx], gp[eax] & 0xffu);
        flags.logic((gp[ecx] & 0xffu) & 1u, 1);
        this->store(0x18d5fdu, gp[esp] + 0x1bu, 1, gp[ebx] & 0xffu);

        if (flags.zf) {
            flags.minus(this->read(0x18d603u, gp[ebp] + 3u, 1), 1u, 1);
            if (flags.zf) {
                gp[edx] = this->read(0x18d609u, gp[ebp] + 0x14u, 4);
                gp[eax] = this->read(0x18d60cu, gp[ebp] + 0x10u, 4);
                gp[ecx] = gp[esp] + 0x24u;
                this->push(0x18d613u, gp[ecx]);
                this->push(0x18d614u, gp[edx]);
                this->push(0x18d615u, gp[eax]);
                this->call(0x18d616u, 0x18d61bu, logic::kEvalObjectScaleTarget,
                           [&](auto &v) { invoke(v, logic::kEvalObjectScaleTarget, 0x18d616u); });
            } else {
                gp[edx] = this->read(0x18d61du, gp[ebp] + 0x14u, 4);
                gp[ecx] = gp[esp] + 0x24u;
                this->push(0x18d624u, gp[ecx]);
                gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
                this->push(0x18d628u, gp[edx]);
                this->push(0x18d629u, gp[eax]);
                this->call(0x18d62au, 0x18d62fu, logic::kEvalObjectScaleTarget,
                           [&](auto &v) { invoke(v, logic::kEvalObjectScaleTarget, 0x18d62au); });
            }
        } else {
            set_low_byte(gp[eax], flags.right(gp[eax] & 0xffu, 1u, 1, false));
            set_low_byte(gp[eax], ~(gp[eax] & 0xffu));
            set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) & 1u, 1));
        }

        this->store(0x18d637u, gp[esp] + 0x13u, 1, gp[eax] & 0xffu);
        gp[eax] = this->read(0x18d63bu, logic::globals::kLoopingSoundsArrayPtr, 4);
        gp[eax] = this->read(0x18d640u, gp[eax] + 0x44u, 4);
        set_low_byte(gp[ecx], this->read(0x18d643u, gp[eax] + gp[esi] + 3u, 1));
        gp[eax] = flags.plus(gp[eax], gp[esi], 4);
        flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
        this->store(0x18d64bu, gp[esp] + 0x20u, 4, gp[edi]);
        if (flags.zf) {
            gp[ecx] = sign_ext8(this->read(0x18d651u, gp[eax] + 0x14u, 1));
            flags.minus(gp[ecx], 0xffffffffu, 4);
            if (!flags.zf) {
                gp[eax] = this->read(0x18d65au, gp[eax] + 0xcu, 4);
                gp[eax] = flags.logic(gp[eax] | 0x8000u, 4);
                this->store(0x18d662u, gp[esp] + 0x20u, 4, gp[eax]);
            }
        }

        gp[ecx] = this->read(0x18d666u, gp[esp] + 0x14u, 4);
        gp[edx] = this->read(0x18d66au, gp[ecx], 4);
        flags.logic((gp[edx] & 0xffu) & 0x10u, 1);
        this->store(0x18d66fu, gp[esp] + 0x1cu, 4, 0xffffffffu);
        bool compute_parent_id = false;
        if (!flags.zf) {
            flags.minus(this->read(0x18d679u, gp[ebp] + 3u, 1), 1u, 1);
            if (flags.zf) {
                compute_parent_id = true;
            }
        }
        if (compute_parent_id) {
            gp[eax] = this->read(0x18d68au, gp[ebp] + 0x10u, 4);
            flags.minus(gp[eax], 0xffffffffu, 4);
            if (flags.zf) {
                gp[eax] = flags.logic(gp[edi] | 0x2000u, 4);
            }
            this->store(0x18d699u, gp[esp] + 0x1cu, 4, gp[eax]);
        } else {
            flags.logic((gp[edx] & 0xffu) & 0x20u, 1);
            if (!flags.zf) {
                flags.minus(this->read(0x18d684u, gp[ebp] + 3u, 1), 1u, 1);
                if (flags.zf) {
                    gp[eax] = this->read(0x18d68au, gp[ebp] + 0x10u, 4);
                    flags.minus(gp[eax], 0xffffffffu, 4);
                    if (flags.zf) {
                        gp[eax] = flags.logic(gp[edi] | 0x2000u, 4);
                    }
                } else {
                    gp[eax] = flags.logic(gp[edi] | 0x2000u, 4);
                }
                this->store(0x18d699u, gp[esp] + 0x1cu, 4, gp[eax]);
            }
        }

        Outcome outcome = Outcome::already_stopped_kept;
        bool skip_submit = false;
        set_low_byte(gp[eax], this->read(0x18d69du, gp[esp] + 0x13u, 1));
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        if (flags.zf) {
            set_low_byte(gp[eax], this->read(0x18d6a5u, gp[ebp] + 2u, 1));
            flags.minus(gp[eax] & 0xffu, 3u, 1);
            if (flags.zf) {
                skip_submit = true;
            } else {
                flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
                if (flags.zf) {
                    flags.minus(gp[eax] & 0xffu, 3u, 1);
                    if (!flags.zf) {
                        this->store(0x18d6bcu, gp[ebp] + 2u, 1, 3u);
                    }
                    skip_submit = true;
                }
            }
        }

        if (!skip_submit) {
            set_low_byte(gp[ecx], this->read(0x18d6c5u, gp[ebp] + 3u, 1));
            set_low_byte(gp[eax], ~(gp[edx] & 0xffu));
            gp[ebx] = gp[eax] & 0xffu;
            gp[eax] = 1u;
            gp[eax] = flags.shift(gp[eax], gp[ecx] & 0xffu, 4);
            gp[ebx] = flags.right(gp[ebx], 3u, 4, false);
            gp[ebx] = flags.logic(gp[ebx] & 1u, 4);
            flags.logic((gp[eax] & 0xffu) & 0xeu, 1);
            if (!flags.zf) {
                flags.logic((gp[edx] & 0xffu) & 0x40u, 1);
                if (flags.zf) {
                    gp[ebx] = flags.logic(gp[ebx] | 2u, 4);
                } else {
                    gp[ebx] = flags.logic(gp[ebx] & 0xfffffffdu, 4);
                }
            } else {
                gp[ebx] = flags.logic(gp[ebx] & 0xfffffffdu, 4);
            }

            gp[ecx] = gp[esp] + 0x34u;
            gp[eax] = gp[edi];
            this->store(0x18d6f3u, gp[esp] + 0x34u, 2, 0u);
            this->call(0x18d6fau, 0x18d6ffu, logic::kBuildParamsTarget,
                       [&](auto &v) { invoke(v, logic::kBuildParamsTarget, 0x18d6fau); });

            set_low_byte(gp[ecx], this->read(0x18d6ffu, gp[esp] + 0x34u, 1));
            set_low_byte(gp[edx], gp[ecx] & 0xffu);
            set_low_byte(gp[edx], flags.right(gp[edx] & 0xffu, 3u, 1, false));
            flags.logic((gp[edx] & 0xffu) & 1u, 1);
            if (!flags.zf) {
                xmm[3] = _mm_set_ss(as_f32(this->read(0x18d70du, gp[esp] + 0x6cu, 4)));
            } else {
                gp[eax] = this->read(0x18d715u, gp[esp] + 0x14u, 4);
                xmm[3] = _mm_set_ss(as_f32(this->read(0x18d719u, gp[eax] + 0x10u, 4)));
            }

            gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
            gp[eax] = (gp[eax] & 0xffff0000u) | (this->read(0x18d720u, gp[ebp] + 4u, 2) & 0xffffu);
            gp[edi] = gp[eax] & 0xffu;
            gp[edi] = flags.right(gp[edi], 4u, 4, false);
            set_low_byte(gp[edx], gp[eax] & 0xffu);
            set_low_byte(gp[edx], flags.right(gp[edx] & 0xffu, 7u, 1, false));
            gp[edi] = flags.logic(gp[edi] & 1u, 4);
            flags.logic((gp[edx] & 0xffu) & 1u, 1);
            this->store(0x18d735u, gp[esp] + 0x14u, 4, gp[eax]);
            if (!flags.zf) {
                gp[edi] = flags.logic(gp[edi] | 4u, 4);
            } else {
                gp[edi] = flags.logic(gp[edi] & 0xfffffffbu, 4);
            }
            flags.minus(this->read(0x18d743u, gp[ebp] + 3u, 1), 4u, 1);
            if (flags.zf) {
                gp[edi] = flags.logic(gp[edi] | 0x10u, 4);
            } else {
                gp[edi] = flags.logic(gp[edi] & 0xffffffefu, 4);
            }

            bool out_of_radius = false;
            flags.logic((gp[ebx] & 0xffu) & 2u, 1);
            if (!flags.zf) {
                set_low_byte(gp[ecx], flags.right(gp[ecx] & 0xffu, 1u, 1, false));
                flags.logic((gp[ecx] & 0xffu) & 1u, 1);
                if (flags.zf) {
                    gp[esi] = gp[esp] + 0x40u;
                    this->call(0x18d761u, 0x18d766u, logic::kWithinRadiusTarget,
                               [&](auto &v) { invoke(v, logic::kWithinRadiusTarget, 0x18d761u); });
                    flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                    if (flags.zf) {
                        const auto cleared = flags.logic(this->read(0x18d76au, gp[ebp] + 5u, 1) & 0xfeu, 1);
                        this->store(0x18d76au, gp[ebp] + 5u, 1, cleared);
                        out_of_radius = true;
                        outcome = Outcome::out_of_listener_radius;
                    } else {
                        gp[eax] = this->read(0x18d773u, gp[esp] + 0x14u, 4);
                    }
                }
            }

            if (!out_of_radius) {
                set_low_byte(gp[ecx], this->read(0x18d777u, gp[esp] + 0x13u, 1));
                flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                if (!flags.zf) {
                    bool set_state_one = false;
                    gp[eax] = this->read(0x18d783u, logic::globals::kEnvOverridePtr, 4);
                    flags.logic(gp[eax] & gp[eax], 4);
                    if (!flags.zf) {
                        set_low_byte(gp[ecx], this->read(0x18d78cu, gp[eax] + 5u, 1));
                        flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                        if (!flags.zf) {
                            flags.minus(this->read(0x18d793u, gp[ebp] + 3u, 1), 1u, 1);
                            if (flags.zf) {
                                gp[ecx] = this->read(0x18d799u, logic::globals::kObjectArrayPtr, 4);
                                gp[eax] = this->read(0x18d79fu, gp[ebp] + 0x10u, 4);
                                gp[edx] = this->read(0x18d7a2u, gp[ecx] + 0x44u, 4);
                                gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                                gp[eax] = gp[eax] + gp[eax] * 2u;
                                gp[ecx] = 1u;
                                this->store(0x18d7b2u, gp[esp] + 0x14u, 4, gp[ecx]);
                                set_low_byte(gp[ecx], this->read(0x18d7b6u, gp[edx] + gp[eax] * 4u + 3u, 1));
                                gp[eax] = this->read(0x18d7bau, gp[esp] + 0x14u, 4);
                                gp[eax] = flags.shift(gp[eax], gp[ecx] & 0xffu, 4);
                                flags.logic((gp[eax] & 0xffu) & 2u, 1);
                                if (!flags.zf) {
                                    set_state_one = true;
                                }
                            }
                        }
                    }

                    if (!set_state_one) {
                        set_low_byte(gp[ecx], this->read(0x18d7c4u, gp[ebp] + 2u, 1));
                        gp[edx] = 1u;
                        gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
                        flags.logic((gp[edx] & 0xffu) & 3u, 1);
                        if (!flags.zf) {
                            set_state_one = true;
                        }
                    }

                    if (set_state_one) {
                        gp[eax] = 1u;
                        this->store(0x18d7dfu, gp[ebp] + 2u, 1, gp[eax] & 0xffu);
                    } else {
                        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                        this->store(0x18d7d5u, gp[ebp] + 2u, 1, gp[eax] & 0xffu);
                    }

                    gp[esi] = this->read(0x18d7e2u, gp[esp] + 0x1cu, 4);
                    gp[ecx] = this->read(0x18d7e6u, gp[esp] + 0x20u, 4);
                    gp[edx] = this->read(0x18d7eau, gp[ebp] + 0xcu, 4);
                    this->push(0x18d7edu, 0u);
                    this->push(0x18d7efu, gp[edi]);
                    this->push(0x18d7f0u, gp[eax]);
                    gp[eax] = gp[esp] + 0x40u;
                    this->push(0x18d7f5u, gp[eax]);
                    this->push(0x18d7f6u, gp[esi]);
                    this->push(0x18d7f7u, gp[ecx]);
                    this->push(0x18d7f8u, gp[ebx]);
                    this->push(0x18d7f9u, gp[edx]);
                    this->call(0x18d7fau, 0x18d7ffu, logic::kSubmitLoopTarget,
                               [&](auto &v) { invoke(v, logic::kSubmitLoopTarget, 0x18d7fau); });
                    flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                    if (!flags.zf) {
                        outcome = Outcome::submitted_active_finished;
                        const auto fl = flags.logic(this->read(0x18d803u, gp[ebp] + 4u, 1) | 2u, 1);
                        this->store(0x18d803u, gp[ebp] + 4u, 1, fl);
                        this->store(0x18d807u, gp[ebp] + 2u, 1, 3u);
                    } else {
                        outcome = Outcome::submitted_active_stop_dispatched;
                        flags.minus(gp[esi], 0xffffffffu, 4);
                        if (!flags.zf) {
                            flags.minus(this->read(0x18d87du, gp[ebp] + 3u, 1), 1u, 1);
                            gp[ecx] = 0x11u;
                            gp[esi] = gp[esp] + 0x34u;
                            gp[edi] = gp[esp] + 0x78u;
                            const std::uint32_t step = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
                            while (gp[ecx]) {
                                const auto x = this->read(0x18d88eu, gp[esi], 4);
                                this->store(0x18d88eu, gp[edi], 4, x);
                                gp[esi] += step;
                                gp[edi] += step;
                                --gp[ecx];
                            }
                            if (flags.zf) {
                                gp[ebx] = this->read(0x18d892u, gp[ebp] + 0x10u, 4);
                                gp[esi] = gp[esp] + 0x84u;
                                gp[eax] = gp[ebx];
                                this->call(0x18d89eu, 0x18d8a3u, logic::kObjectOriginTarget,
                                           [&](auto &v) { invoke(v, logic::kObjectOriginTarget, 0x18d89eu); });
                                gp[edi] = flags.logic(gp[edi] ^ gp[edi], 4);
                                gp[esi] = gp[esp] + 0x28u;
                                gp[eax] = gp[ebx];
                                this->call(0x18d8abu, 0x18d8b0u, logic::kObjectForwardTarget,
                                           [&](auto &v) { invoke(v, logic::kObjectForwardTarget, 0x18d8abu); });
                                gp[eax] = gp[esi];
                                this->call(0x18d8b2u, 0x18d8b7u, logic::kEncodeDirTarget,
                                           [&](auto &v) { invoke(v, logic::kEncodeDirTarget, 0x18d8b2u); });
                                this->store(0x18d8b7u, gp[esp] + 0x4cu, 4, gp[eax]);
                                flags.minus(this->read(0x18d8bbu, gp[ebp] + 3u, 1), 1u, 1);
                                if (flags.zf) {
                                    gp[eax] = this->read(0x18d8c1u, gp[ebp] + 0x10u, 4);
                                } else {
                                    gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
                                }
                                this->push(0x18d8c9u, 0u);
                                gp[ecx] = gp[esp] + 0x98u;
                                this->call(0x18d8d2u, 0x18d8d7u, logic::kObjectVelocityTarget,
                                           [&](auto &v) { invoke(v, logic::kObjectVelocityTarget, 0x18d8d2u); });
                            }
                            gp[eax] = gp[esp] + 0x78u;
                            this->push(0x18d8dbu, gp[eax]);
                            gp[eax] = this->read(0x18d8dcu, gp[esp] + 0x20u, 4);
                            this->call(0x18d8e0u, 0x18d8e5u, logic::kStopLoopTarget,
                                       [&](auto &v) { invoke(v, logic::kStopLoopTarget, 0x18d8e0u); });
                        }
                    }
                    const auto fl5 = flags.logic(this->read(0x18d80bu, gp[ebp] + 5u, 1) | 1u, 1);
                    this->store(0x18d80bu, gp[ebp] + 5u, 1, fl5);
                } else {
                    set_low_byte(gp[ecx], gp[eax] & 0xffu);
                    set_low_byte(gp[ecx], flags.right(gp[ecx] & 0xffu, 2u, 1, false));
                    flags.logic((gp[ecx] & 0xffu) & 1u, 1);
                    if (!flags.zf) {
                        this->call(0x18d8f4u, 0x18d8f9u, logic::kListenerGainScaleTarget,
                                   [&](auto &v) { invoke(v, logic::kListenerGainScaleTarget, 0x18d8f4u); });
                    } else {
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x18d8fbu, logic::globals::kFadeDuration, 4)));
                        set_low_byte(gp[eax], flags.right(gp[eax] & 0xffu, 3u, 1, false));
                        flags.logic((gp[eax] & 0xffu) & 1u, 1);
                        if (flags.zf) {
                            xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                        }
                    }

                    set_low_byte(gp[eax], this->read(0x18d90du, gp[esp] + 0x1bu, 1));
                    flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                    this->store(0x18d913u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    if (flags.zf) {
                        outcome = Outcome::submitted_fadeout_completed;
                        this->store(0x18d807u, gp[ebp] + 2u, 1, 3u);
                    } else {
                        gp[edx] = this->read(0x18d91fu, gp[esp] + 0x14u, 4);
                        gp[ecx] = this->read(0x18d923u, gp[esp] + 0x1cu, 4);
                        this->push(0x18d927u, gp[edx]);
                        gp[edx] = this->read(0x18d928u, gp[esp] + 0x24u, 4);
                        this->push(0x18d92cu, gp[edi]);
                        this->push(0x18d92du, 2u);
                        gp[eax] = gp[esp] + 0x40u;
                        this->push(0x18d933u, gp[eax]);
                        gp[eax] = this->read(0x18d934u, gp[ebp] + 0xcu, 4);
                        this->push(0x18d937u, gp[ecx]);
                        this->push(0x18d938u, gp[edx]);
                        this->push(0x18d939u, gp[ebx]);
                        this->push(0x18d93au, gp[eax]);
                        this->call(0x18d93bu, 0x18d940u, logic::kSubmitLoopTarget,
                                   [&](auto &v) { invoke(v, logic::kSubmitLoopTarget, 0x18d93bu); });
                        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                        if (!flags.zf) {
                            outcome = Outcome::submitted_fadeout_completed;
                            this->store(0x18d807u, gp[ebp] + 2u, 1, 3u);
                        } else {
                            outcome = Outcome::submitted_fadeout_fading;
                            this->store(0x18d948u, gp[ebp] + 2u, 1, 2u);
                        }
                    }
                    const auto fl5 = flags.logic(this->read(0x18d80bu, gp[ebp] + 5u, 1) | 1u, 1);
                    this->store(0x18d80bu, gp[ebp] + 5u, 1, fl5);
                }
            }
            gp[edi] = this->read(0x18d80fu, gp[esp] + 0xc0u, 4);
        }

        flags.minus(this->read(0x18d816u, gp[ebp] + 2u, 1), 3u, 1);
        if (flags.zf) {
            set_low_byte(gp[eax], this->read(0x18d81cu, gp[ebp] + 4u, 1));
            flags.logic((gp[eax] & 0xffu) & 0xeu, 1);
            if (!flags.zf) {
                flags.logic((gp[eax] & 0xffu) & 1u, 1);
                if (!flags.zf) {
                    if (outcome == Outcome::already_stopped_kept) {
                        outcome = Outcome::stopped_and_freed;
                    }
                    gp[ecx] = this->read(0x18d827u, gp[ebp] + 0xcu, 4);
                    this->push(0x18d82au, gp[ecx]);
                    this->call(0x18d82bu, 0x18d830u, logic::kFindTaggedLoopTarget,
                               [&](auto &v) { invoke(v, logic::kFindTaggedLoopTarget, 0x18d82bu); });
                    flags.minus(gp[eax], gp[edi], 4);
                    if (flags.zf) {
                        gp[ebp] = this->read(0x18d834u, gp[ebp] + 0xcu, 4);
                        this->push(0x18d837u, gp[ebp]);
                        this->call(0x18d838u, 0x18d83du, logic::kFindTaggedLoopTarget,
                                   [&](auto &v) { invoke(v, logic::kFindTaggedLoopTarget, 0x18d838u); });
                        flags.minus(gp[eax], 0xffffffffu, 4);
                        if (!flags.zf) {
                            gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                            gp[edx] = gp[eax] + gp[eax] * 2u;
                            gp[eax] = this->read(0x18d84au, logic::globals::kLoopingSoundsArrayPtr, 4);
                            gp[ecx] = this->read(0x18d84fu, gp[eax] + 0x44u, 4);
                            gp[eax] = gp[ecx] + gp[edx] * 8u;
                            flags.minus(this->read(0x18d855u, gp[eax] + 0xcu, 4), gp[ebp], 4);
                            if (flags.zf) {
                                const auto cleared = flags.logic(this->read(0x18d85au, gp[eax] + 4u, 1) & 0xdfu, 1);
                                this->store(0x18d85au, gp[eax] + 4u, 1, cleared);
                            }
                        }
                    }
                    gp[edx] = this->read(0x18d85eu, logic::globals::kLoopingSoundsArrayPtr, 4);
                    gp[eax] = gp[edi];
                    this->call(0x18d866u, 0x18d86bu, logic::kFreeDatumTarget,
                               [&](auto &v) { invoke(v, logic::kFreeDatumTarget, 0x18d866u); });
                }
            }
        }

        gp[edi] = this->pop(0x18d86bu);
        gp[esi] = this->pop(0x18d86cu);
        gp[ebp] = this->pop(0x18d86du);
        gp[ebx] = this->pop(0x18d86eu);
        gp[esp] = flags.plus(gp[esp], 0xacu, 4);
        this->ret(0x18d875u, 4u);
        this->publish(0x18d875u);
        return outcome;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_update_looping_sound::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Invoke>
inline bool bridge(State &s, Reference reference, Invoke invoke) {
    return run_owner(
        s, 0x18d5a0u, 0x18d875u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Invoke>{v, c, t, invoke}; });
}
} // namespace halo2::native_object_loop_audio_update_looping_sound_detail

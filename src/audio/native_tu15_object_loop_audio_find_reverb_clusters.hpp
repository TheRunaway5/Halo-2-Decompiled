#pragma once
// Boundary adapter for object loop audio nearby reverb cluster finder (190A80).
// ABI: stdcall(9 args), RET 36.
#include "audio/native_tu15_object_loop_audio_find_reverb_clusters_systems.hpp"
#include "audio/native_tu15_object_loop_audio_x87.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_find_reverb_clusters_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_find_reverb_clusters;
namespace x87 = halo2::native_object_loop_audio_x87;
using Outcome = logic::object_loop_audio_find_reverb_clusters::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_FIND_REVERB_CLUSTERS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_FIND_REVERB_CLUSTERS");
    return v;
}
enum Branch : unsigned {
    zero_reverb_environments,
    unvisited_with_count_early_exit,
    unvisited_sentinel_filled,
    visited_without_gain_array,
    visited_with_smoothstep_gain,
    visited_with_step_gain,
    branch_count,
};
static_assert(unsigned(Outcome::visited_with_step_gain) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio find reverb clusters"}; return v; }

template<class State, class Invoke>
struct Adapter : Port<State> {
    Invoke &invoke;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Invoke &inv)
        : Port<State>(s, c, t, {}), invoke(inv) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(std::bit_cast<float>(bits)); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    void fcomip_pop(long double other) {
        this->s.flags = this->flags;
        this->s.compare_and_pop(other);
        this->flags = this->s.flags;
    }

    void eval_exp2_tail(std::uint32_t spill_pc, std::uint32_t spill_addr) {
        auto &fp = this->s.fp;
        fp.st(1) = physics_step_detail::mul(fp.st(1), fp.st(0));
        fp.pop();
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        {
            std::uint16_t st{};
            fp.st(0) = x87::frndint(fp.st(0), st);
            fp.status = std::uint16_t((fp.status & ~0x200u) | (st & 0x200u));
        }
        std::swap(fp.st(0), fp.st(1));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), fp.st(1));
        {
            std::uint16_t st{};
            fp.st(0) = x87::f2xm1(fp.st(0), st);
            fp.status = std::uint16_t((fp.status & ~0x200u) | (st & 0x200u));
        }
        fp.push(1.0L);
        fp.status &= ~0x200u;
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        {
            std::uint16_t st{};
            fp.st(0) = x87::fscale(fp.st(0), fp.st(1), st);
            fp.status = std::uint16_t((fp.status & ~0x200u) | (st & 0x200u));
        }
        fp.st(1) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        this->store(spill_pc, spill_addr, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
        fp.pop();
    }

    Outcome find_reverb_clusters() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[esp] = flags.minus(gp[esp], 0x428u, 4);
        gp[ecx] = this->read(0x190a86u, gp[esp] + 0x430u, 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x190a8du, logic::globals::kMaxDistance, 4)));
        this->push(0x190a95u, gp[ebx]);
        this->push(0x190a96u, gp[ebp]);
        gp[ebp] = flags.product(gp[ecx], 0xb0u);
        this->push(0x190a9fu, gp[esi]);
        gp[esi] = this->read(0x190aa0u, gp[esp] + 0x438u, 4);
        gp[edx] = this->read(0x190aa7u, gp[esi] + 0xa0u, 4);
        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
        gp[ebp] = flags.plus(gp[ebp], gp[edx], 4);
        gp[edx] = flags.logic(gp[edx] | 0xffffffffu, 4);
        flags.minus(this->read(0x190ab4u, gp[ebp] + 0x74u, 2), gp[edx] & 0xffffu, 2);
        this->store(0x190ab8u, gp[esp] + 0x20u, 4, gp[eax]);
        this->push(0x190abcu, gp[edi]);
        this->store(0x190abdu, gp[esp] + 0x28u, 4, gp[eax]);
        this->store(0x190ac1u, gp[esp] + 0x1cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        if (!flags.zf) {
            gp[eax] = sign_ext16(this->read(0x190ac9u, gp[ebp] + 0x74u, 2));
            xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
            gp[eax] = flags.shift(gp[eax], 2u, 4);
            this->store(0x190ad3u, gp[esp] + 0x338u + gp[eax], 4, gp[ecx]);
            this->store(0x190adau, gp[esp] + 0x38u + gp[eax], 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            gp[ecx] = sign_ext16(this->read(0x190ae0u, gp[ebp] + 0x74u, 2));
            this->store(0x190ae4u, gp[esp] + 0x138u + gp[eax], 4, gp[edx]);
            gp[edx] = flags.right(gp[ecx], 5u, 4, true);
            gp[eax] = gp[esp] + 0x24u + gp[edx] * 4u;
            gp[ecx] = flags.logic(gp[ecx] & 0x1fu, 4);
            gp[edx] = 1u;
            gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
            const auto merged = flags.logic(this->read(0x190afeu, gp[eax], 4) | gp[edx], 4);
            this->store(0x190afeu, gp[eax], 4, merged);
        }

        gp[eax] = sign_ext16(this->read(0x190b00u, gp[ebp] + 0x7au, 2));
        gp[ecx] = this->read(0x190b04u, gp[esi] + 0x154u, 4);
        gp[eax] = gp[eax] + gp[eax] * 4u;
        gp[edx] = gp[ecx] + gp[eax] * 4u;
        gp[eax] = this->read(0x190b10u, gp[edx] + 4u, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        this->store(0x190b15u, gp[esp] + 0x18u, 4, gp[edx]);
        this->store(0x190b19u, gp[esp] + 0x14u, 4, 0u);
        if (!flags.zf && (flags.sf == flags.of)) {
            for (;;) {
                gp[ecx] = this->read(0x190b30u, gp[esp] + 0x14u, 4);
                gp[eax] = this->read(0x190b34u, gp[edx] + 8u, 4);
                gp[eax] = sign_ext16(this->read(0x190b37u, gp[eax] + gp[ecx] * 2u, 2));
                gp[esi] = this->read(0x190b3bu, gp[esi] + 0x60u, 4);
                gp[ecx] = flags.logic(gp[eax] & 0x7fffu, 4);
                gp[ebx] = sign_ext16(gp[ecx]);
                gp[eax] = flags.right(gp[eax], 0xfu, 4, false);
                gp[ecx] = gp[ebx] + gp[ebx] * 8u;
                gp[edi] = gp[esi] + gp[ecx] * 4u;
                gp[eax] = flags.logic(gp[eax] & 1u, 4);
                gp[ecx] = sign_ext16(this->read(0x190b55u, gp[edi] + gp[eax] * 2u, 2));
                gp[eax] = this->read(0x190b59u, gp[esp] + 0x43cu, 4);
                gp[esi] = flags.product(gp[ecx], 0xb0u);
                gp[esi] = flags.plus(gp[esi], this->read(0x190b68u, gp[eax] + 0xa0u, 4), 4);
                flags.logic(this->read(0x190b6eu, gp[edi] + 0x18u, 1) & 0x28u, 1);
                this->store(0x190b72u, gp[esp] + 0x20u, 4, gp[ecx]);
                if (flags.zf) {
                    gp[eax] = (gp[eax] & 0xffff0000u) | (this->read(0x190b7cu, gp[esi] + 0x74u, 2) & 0xffffu);
                    flags.minus(gp[eax] & 0xffffu, this->read(0x190b80u, gp[ebp] + 0x74u, 2), 2);
                    if (!flags.zf) {
                        gp[eax] = this->read(0x190b8au, gp[esp] + 0x440u, 4);
                        gp[edx] = this->read(0x190b91u, gp[esp] + 0x43cu, 4);
                        this->call(0x190b98u, 0x190b9du, logic::kClusterDistanceTarget,
                                   [&](auto &v) { invoke(v, logic::kClusterDistanceTarget, 0x190b98u); });
                        gp[edx] = this->read(0x190b9du, gp[esp] + 0x444u, 4);
                        gp[ecx] = gp[edi];
                        gp[edi] = this->read(0x190ba6u, gp[esp] + 0x43cu, 4);
                        gp[eax] = gp[edi];
                        xmm[7] = xmm[0];
                        this->call(0x190bb2u, 0x190bb7u, logic::kPortalDistanceTarget,
                                   [&](auto &v) { invoke(v, logic::kPortalDistanceTarget, 0x190bb2u); });
                        xmm[1] = _mm_set_ss(as_f32(this->read(0x190bb7u, gp[esp] + 0x1cu, 4)));
                        xmm[0] = _mm_add_ss(xmm[0], xmm[7]);
                        flags.scalar_compare(xmm[1], xmm[0], false);
                        if (!flags.cf) {
                            gp[eax] = (gp[eax] & 0xffff0000u) | (this->read(0x190bc6u, gp[ebp] + 0x74u, 2) & 0xffffu);
                            flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
                            if (!flags.zf) {
                                gp[ecx] = sign_ext16(gp[eax]);
                                this->store(0x190bd3u, gp[esp] + 0x138u + gp[ecx] * 4u, 4, gp[ebx]);
                                this->store(0x190bdau, gp[esp] + 0x1cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                            }
                        }

                        gp[eax] = (gp[eax] & 0xffff0000u) | (this->read(0x190be0u, gp[esi] + 0x74u, 2) & 0xffffu);
                        flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
                        if (!flags.zf) {
                            gp[ecx] = this->read(0x190beau, gp[edi] + 0xe0u, 4);
                            gp[eax] = sign_ext16(gp[eax]);
                            gp[edx] = gp[eax] + gp[eax] * 8u;
                            gp[ecx] = gp[ecx] + gp[edx] * 8u;
                            flags.logic(gp[ecx] & gp[ecx], 4);
                            if (!flags.zf) {
                                xmm[1] = _mm_set_ss(as_f32(this->read(0x190bfdu, gp[ecx] + 0x28u, 4)));
                            } else {
                                xmm[1] = _mm_set_ss(as_f32(this->read(0x190c04u, gp[esp] + 0x448u, 4)));
                            }
                            flags.scalar_compare(xmm[1], xmm[7], false);
                            if (!flags.cf) {
                                gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
                                gp[edx] = 1u;
                                gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
                                gp[ecx] = flags.right(gp[eax], 5u, 4, true);
                                flags.logic(this->read(0x190c23u, gp[esp] + 0x24u + gp[ecx] * 4u, 4) & gp[edx], 4);
                                if (!flags.zf) {
                                    xmm[1] = _mm_set_ss(as_f32(this->read(0x190c29u, gp[esp] + 0x38u + gp[eax] * 4u, 4)));
                                }
                                flags.scalar_compare(xmm[1], xmm[0], false);
                                if (!flags.cf) {
                                    gp[edx] = sign_ext16(this->read(0x190c34u, gp[esi] + 0x74u, 2));
                                    gp[eax] = this->read(0x190c38u, gp[esp] + 0x20u, 4);
                                    this->store(0x190c3cu, gp[esp] + 0x38u + gp[edx] * 4u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                    gp[ecx] = sign_ext16(this->read(0x190c42u, gp[esi] + 0x74u, 2));
                                    gp[edx] = flags.right(gp[ecx], 5u, 4, true);
                                    this->store(0x190c4bu, gp[esp] + 0x338u + gp[ecx] * 4u, 4, gp[eax]);
                                    gp[eax] = gp[esp] + 0x24u + gp[edx] * 4u;
                                    this->store(0x190c56u, gp[esp] + 0x138u + gp[ecx] * 4u, 4, gp[ebx]);
                                    gp[ecx] = flags.logic(gp[ecx] & 0x1fu, 4);
                                    gp[edx] = 1u;
                                    gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
                                    const auto merged = flags.logic(this->read(0x190c67u, gp[eax], 4) | gp[edx], 4);
                                    this->store(0x190c67u, gp[eax], 4, merged);
                                }
                            }
                        }
                        gp[edx] = this->read(0x190c69u, gp[esp] + 0x18u, 4);
                    }
                }
                gp[eax] = this->read(0x190c6du, gp[esp] + 0x14u, 4);
                gp[ecx] = this->read(0x190c71u, gp[edx] + 4u, 4);
                gp[esi] = this->read(0x190c74u, gp[esp] + 0x43cu, 4);
                gp[eax] = flags.increment(gp[eax], 4, false);
                flags.minus(gp[eax], gp[ecx], 4);
                this->store(0x190c7eu, gp[esp] + 0x14u, 4, gp[eax]);
                if (flags.sf == flags.of) break;
            }
            xmm[0] = _mm_set_ss(as_f32(this->read(0x190c88u, logic::globals::kMaxDistance, 4)));
        }

        gp[eax] = this->read(0x190c90u, gp[esi] + 0xdcu, 4);
        gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
        flags.logic(gp[eax] & gp[eax], 4);
        if (!flags.zf && (flags.sf == flags.of)) {
            for (;;) {
                gp[ecx] = flags.logic(gp[edx] & 0x1fu, 4);
                gp[edi] = 1u;
                gp[edi] = flags.shift(gp[edi], gp[ecx] & 0xffu, 4);
                gp[ecx] = flags.right(gp[edx], 5u, 4, true);
                flags.logic(this->read(0x190cb1u, gp[esp] + 0x24u + gp[ecx] * 4u, 4) & gp[edi], 4);
                this->store(0x190cb5u, gp[esp] + 0x238u + gp[edx] * 4u, 4, gp[edx]);
                if (flags.zf) {
                    this->store(0x190cbeu, gp[esp] + 0x38u + gp[edx] * 4u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                }
                gp[edx] = flags.increment(gp[edx], 4, false);
                flags.minus(gp[edx], gp[eax], 4);
                if (flags.sf == flags.of) break;
            }
        }

        gp[edx] = gp[esp] + 0x38u;
        this->push(0x190ccdu, gp[edx]);
        this->push(0x190cceu, logic::kSortComparator);
        gp[ecx] = gp[esp] + 0x34u;
        this->push(0x190cd7u, gp[ecx]);
        gp[ecx] = gp[esp] + 0x244u;
        this->call(0x190cdfu, 0x190ce4u, logic::kSortIndicesTarget,
                   [&](auto &v) { invoke(v, logic::kSortIndicesTarget, 0x190cdfu); });

        gp[eax] = this->read(0x190ce4u, gp[esp] + 0x45cu, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        if (!flags.zf) {
            this->store(0x190cefu, gp[eax], 4, 0u);
        }

        Outcome outcome = Outcome::zero_reverb_environments;
        gp[eax] = this->read(0x190cf5u, gp[esi] + 0xdcu, 4);
        flags.minus(gp[eax], 2u, 4);
        this->store(0x190cfeu, gp[esp] + 0x30u, 4, 0u);
        bool enter_emit = true;
        if (flags.sf == flags.of) {
            this->store(0x190d6fu, gp[esp] + 0x20u, 4, 2u);
        } else {
            flags.logic(gp[eax] & gp[eax], 4);
            this->store(0x190d0au, gp[esp] + 0x20u, 4, gp[eax]);
            if (flags.zf || (flags.sf != flags.of)) {
                enter_emit = false;
            }
        }

        if (enter_emit) {
            gp[ebx] = this->read(0x190d14u, gp[esp] + 0x450u, 4);
            gp[ecx] = this->read(0x190d1bu, gp[esp] + 0x454u, 4);
            gp[eax] = this->read(0x190d22u, gp[esp] + 0x44cu, 4);
            xmm[7] = _mm_set_ss(as_f32(this->read(0x190d29u, logic::globals::kEpsilon, 4)));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x190d31u, logic::globals::kOne, 4)));
            xmm[5] = _mm_set_ss(as_f32(this->read(0x190d39u, logic::globals::kThree, 4)));
            xmm[6] = _mm_set_ss(as_f32(this->read(0x190d41u, logic::globals::kTwo, 4)));
            gp[ecx] = flags.minus(gp[ecx], gp[ebx], 4);
            gp[ebp] = gp[esp] + 0x238u;
            this->store(0x190d52u, gp[esp] + 0x1cu, 4, gp[ecx]);
            gp[ecx] = this->read(0x190d56u, gp[esp] + 0x458u, 4);
            gp[ebp] = flags.minus(gp[ebp], gp[eax], 4);
            gp[eax] = flags.minus(gp[eax], gp[ebx], 4);
            gp[ecx] = flags.minus(gp[ecx], gp[ebx], 4);
            gp[esi] = gp[ebx];
            this->store(0x190d65u, gp[esp] + 0x34u, 4, gp[eax]);
            this->store(0x190d69u, gp[esp] + 0x14u, 4, gp[ecx]);

            bool first_emit = true;
            for (;;) {
                if (!first_emit) {
                    gp[eax] = this->read(0x190d79u, gp[esp] + 0x34u, 4);
                }
                first_emit = false;

                gp[eax] = flags.plus(gp[eax], gp[esi], 4);
                gp[edx] = this->read(0x190d82u, gp[eax] + gp[ebp], 4);
                gp[ecx] = flags.logic(gp[edx] & 0x1fu, 4);
                gp[edi] = 1u;
                gp[edi] = flags.shift(gp[edi], gp[ecx] & 0xffu, 4);
                gp[ecx] = flags.right(gp[edx], 5u, 4, true);
                flags.logic(this->read(0x190d96u, gp[esp] + 0x24u + gp[ecx] * 4u, 4) & gp[edi], 4);
                if (!flags.zf) {
                    flags.logic(gp[ebx] & gp[ebx], 4);
                    this->store(0x190da2u, gp[eax], 4, gp[edx]);
                    if (flags.zf) {
                        if (outcome == Outcome::zero_reverb_environments) {
                            outcome = Outcome::visited_without_gain_array;
                        }
                    } else {
                        flags.minus(gp[edx], 0xffffffffu, 4);
                        if (flags.zf) {
                            this->store(0x190f20u, gp[esi], 4, 0xc2800000u);
                        } else {
                            gp[ecx] = this->read(0x190db3u, gp[esp] + 0x43cu, 4);
                            gp[ecx] = this->read(0x190dbau, gp[ecx] + 0xe0u, 4);
                            gp[eax] = gp[edx] + gp[edx] * 8u;
                            xmm[0] = _mm_set_ss(as_f32(this->read(0x190dc3u, gp[ecx] + gp[eax] * 8u + 0x28u, 4)));
                            flags.scalar_compare(xmm[0], xmm[7], false);
                            gp[eax] = gp[ecx] + gp[eax] * 8u;
                            if (flags.cf || flags.zf) {
                                xmm[0] = xmm[7];
                            }
                            xmm[2] = _mm_set_ss(as_f32(this->read(0x190dd6u, gp[esp] + 0x38u + gp[edx] * 4u, 4)));
                            xmm[3] = _mm_xor_ps(xmm[3], xmm[3]);
                            this->store(0x190ddfu, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                            fp.push(ext_f32(this->read(0x190de5u, gp[esp] + 0x18u, 4)));
                            fp.status &= ~0x200u;
                            fp.st(0) = std::fabs(fp.st(0));
                            fp.status &= ~0x200u;
                            fp.push(ext_f32(this->read(0x190debu, logic::globals::kSmallEps, 4)));
                            fp.status &= ~0x200u;
                            this->fcomip_pop(fp.st(1));
                            fp.status &= ~0x200u;
                            fp.pop();

                            bool need_clamp2 = false;
                            if (!flags.cf && !flags.zf) {
                                outcome = Outcome::visited_with_step_gain;
                                flags.scalar_compare(xmm[0], xmm[2], false);
                                if (!flags.cf && !flags.zf) {
                                    xmm[2] = xmm[4];
                                } else {
                                    xmm[2] = _mm_xor_ps(xmm[2], xmm[2]);
                                }
                                need_clamp2 = true;
                            } else {
                                outcome = Outcome::visited_with_smoothstep_gain;
                                xmm[1] = _mm_sub_ss(xmm[3], xmm[0]);
                                xmm[2] = _mm_sub_ss(xmm[2], xmm[0]);
                                xmm[2] = _mm_div_ss(xmm[2], xmm[1]);
                                flags.scalar_compare(xmm[3], xmm[2], false);
                                if (!flags.cf && !flags.zf) {
                                    xmm[2] = xmm[3];
                                } else {
                                    flags.scalar_compare(xmm[2], xmm[4], false);
                                    if (!flags.cf && !flags.zf) {
                                        xmm[2] = xmm[4];
                                    } else {
                                        need_clamp2 = true;
                                    }
                                }
                            }
                            if (need_clamp2) {
                                flags.scalar_compare(xmm[3], xmm[2], false);
                                if (!flags.cf && !flags.zf) {
                                    xmm[2] = xmm[3];
                                } else {
                                    flags.scalar_compare(xmm[2], xmm[4], false);
                                    if (!flags.cf && !flags.zf) {
                                        xmm[2] = xmm[4];
                                    }
                                }
                            }

                            xmm[1] = _mm_set_ss(as_f32(this->read(0x190e36u, logic::globals::kMinDb, 4)));
                            this->store(0x190e3eu, gp[esp] + 0x10u, 4, 0xc2800000u);
                            xmm[0] = _mm_set_ss(as_f32(this->read(0x190e46u, gp[esp] + 0x10u, 4)));
                            flags.scalar_compare(xmm[1], xmm[0], false);
                            bool zero_db = false;
                            if (flags.cf || flags.zf) {
                                flags.scalar_compare(xmm[0], xmm[3], false);
                                if (!flags.cf && !flags.zf) {
                                    zero_db = true;
                                }
                            }
                            gp[eax] = zero_db ? flags.logic(gp[eax] ^ gp[eax], 4) : 0xc2800000u;
                            this->store(0x190e5fu, gp[esp] + 0x10u, 4, gp[eax]);
                            fp.push(ext_f32(this->read(0x190e63u, gp[esp] + 0x10u, 4)));
                            fp.status &= ~0x200u;
                            fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x190e67u, logic::globals::kInvTwenty, 4)));
                            this->store(0x190e6du, gp[esp] + 0x10u, 4, 0u);
                            flags.scalar_compare(xmm[1], _mm_set_ss(as_f32(this->read(0x190e75u, gp[esp] + 0x10u, 4))), false);
                            fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x190e7au, logic::globals::kLn10, 4)));
                            fp.push(x87::fldl2e());
                            fp.status &= ~0x200u;
                            eval_exp2_tail(0x190e96u, gp[esp] + 0x2cu);

                            if (!flags.cf && !flags.zf) {
                                gp[eax] = 0xc2800000u;
                            } else {
                                gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                            }
                            this->store(0x190ea5u, gp[esp] + 0x10u, 4, gp[eax]);
                            fp.push(ext_f32(this->read(0x190ea9u, gp[esp] + 0x10u, 4)));
                            fp.status &= ~0x200u;
                            fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x190eadu, logic::globals::kInvTwenty, 4)));
                            xmm[0] = _mm_mul_ss(xmm[2], xmm[2]);
                            xmm[1] = xmm[0];
                            fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x190ebdu, logic::globals::kLn10, 4)));
                            fp.push(x87::fldl2e());
                            fp.status &= ~0x200u;
                            xmm[0] = _mm_mul_ss(xmm[0], xmm[2]);
                            xmm[1] = _mm_mul_ss(xmm[1], xmm[5]);
                            xmm[0] = _mm_mul_ss(xmm[0], xmm[6]);
                            xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
                            flags.scalar_compare(xmm[3], xmm[1], false);
                            eval_exp2_tail(0x190eecu, gp[esp] + 0x10u);

                            if (!flags.cf && !flags.zf) {
                                xmm[1] = xmm[3];
                            } else {
                                flags.scalar_compare(xmm[1], xmm[4], false);
                                if (!flags.cf && !flags.zf) {
                                    xmm[1] = xmm[4];
                                }
                            }
                            xmm[2] = _mm_set_ss(as_f32(this->read(0x190effu, gp[esp] + 0x2cu, 4)));
                            xmm[0] = _mm_set_ss(as_f32(this->read(0x190f05u, gp[esp] + 0x10u, 4)));
                            xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
                            xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
                            xmm[0] = _mm_add_ss(xmm[0], xmm[2]);
                            this->call(0x190f17u, 0x190f1cu, logic::kGainToDbTarget,
                                       [&](auto &v) { invoke(v, logic::kGainToDbTarget, 0x190f17u); });
                            this->store(0x190f1cu, gp[esi], 4, gp[eax]);
                        }
                    }

                    gp[eax] = this->read(0x190f26u, gp[esp] + 0x454u, 4);
                    flags.logic(gp[eax] & gp[eax], 4);
                    if (!flags.zf) {
                        gp[eax] = this->read(0x190f31u, gp[esp] + 0x138u + gp[edx] * 4u, 4);
                        gp[ecx] = this->read(0x190f38u, gp[esp] + 0x1cu, 4);
                        this->store(0x190f3cu, gp[ecx] + gp[esi], 4, gp[eax]);
                    }
                    gp[eax] = this->read(0x190f3fu, gp[esp] + 0x458u, 4);
                    flags.logic(gp[eax] & gp[eax], 4);
                    if (!flags.zf) {
                        gp[edx] = this->read(0x190f4au, gp[esp] + 0x338u + gp[edx] * 4u, 4);
                        gp[eax] = this->read(0x190f51u, gp[esp] + 0x14u, 4);
                        this->store(0x190f55u, gp[eax] + gp[esi], 4, gp[edx]);
                    }
                    gp[eax] = this->read(0x190f58u, gp[esp] + 0x45cu, 4);
                    flags.logic(gp[eax] & gp[eax], 4);
                    if (!flags.zf) {
                        const auto next_c = flags.increment(this->read(0x190f63u, gp[eax], 4), 4, false);
                        this->store(0x190f63u, gp[eax], 4, next_c);
                    }
                } else {
                    gp[ecx] = this->read(0x190f67u, gp[esp] + 0x45cu, 4);
                    flags.logic(gp[ecx] & gp[ecx], 4);
                    if (!flags.zf) {
                        if (outcome == Outcome::zero_reverb_environments) {
                            outcome = Outcome::unvisited_with_count_early_exit;
                        }
                        break;
                    }
                    if (outcome == Outcome::zero_reverb_environments) {
                        outcome = Outcome::unvisited_sentinel_filled;
                    }
                    flags.logic(gp[ebx] & gp[ebx], 4);
                    this->store(0x190f74u, gp[eax], 4, 0xffffffffu);
                    if (!flags.zf) {
                        this->store(0x190f7cu, gp[esi], 4, 0xc2800000u);
                    }
                    gp[eax] = this->read(0x190f82u, gp[esp] + 0x454u, 4);
                    flags.logic(gp[eax] & gp[eax], 4);
                    if (!flags.zf) {
                        gp[ecx] = this->read(0x190f8du, gp[esp] + 0x1cu, 4);
                        this->store(0x190f91u, gp[ecx] + gp[esi], 4, 0xffffffffu);
                    }
                    gp[eax] = this->read(0x190f98u, gp[esp] + 0x458u, 4);
                    flags.logic(gp[eax] & gp[eax], 4);
                    if (!flags.zf) {
                        gp[edx] = this->read(0x190fa3u, gp[esp] + 0x14u, 4);
                        this->store(0x190fa7u, gp[edx] + gp[esi], 4, 0xffffffffu);
                    }
                }

                gp[eax] = this->read(0x190faeu, gp[esp] + 0x30u, 4);
                gp[ecx] = this->read(0x190fb2u, gp[esp] + 0x20u, 4);
                gp[eax] = flags.increment(gp[eax], 4, false);
                gp[esi] = flags.plus(gp[esi], 4u, 4);
                flags.minus(gp[eax], gp[ecx], 4);
                this->store(0x190fbcu, gp[esp] + 0x30u, 4, gp[eax]);
                if (flags.sf == flags.of) break;
            }
        }

        gp[edi] = this->pop(0x190fc6u);
        gp[esi] = this->pop(0x190fc7u);
        gp[ebp] = this->pop(0x190fc8u);
        gp[ebx] = this->pop(0x190fc9u);
        gp[esp] = flags.plus(gp[esp], 0x428u, 4);
        this->ret(0x190fd0u, 36u);
        this->publish(0x190fd0u);
        return outcome;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_find_reverb_clusters::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Invoke>
inline bool bridge(State &s, Reference reference, Invoke invoke) {
    return run_owner(
        s, 0x190a80u, 0x190fd0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Invoke>{v, c, t, invoke}; });
}
} // namespace halo2::native_object_loop_audio_find_reverb_clusters_detail

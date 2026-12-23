#pragma once
// Boundary adapter for object loop audio listener reverb & environment update (18E970).
// ABI: stdcall(float dt), RET 4.
#include "audio/native_tu15_object_loop_audio_update_listener_reverb_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "halo2/source_object_loop_audio_tu15.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_update_listener_reverb_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_update_listener_reverb;
using Outcome = logic::object_loop_audio_update_listener_reverb::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_UPDATE_LISTENER_REVERB");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_LISTENER_REVERB");
    return v;
}
enum Branch : unsigned {
    no_active_users,
    listener_inactive_or_unclustered,
    reverb_with_projected_portal,
    reverb_with_fallback_slot,
    environment_transition_played,
    branch_count,
};
static_assert(unsigned(Outcome::environment_transition_played) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio update listener reverb"}; return v; }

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

    std::uint32_t read_audio_view(std::uint32_t pc, std::uint32_t addr, unsigned width) {
        if constexpr (requires { this->s.native_audio_views; }) {
            if (this->s.native_audio_views) {
                const auto sound_state = this->read(pc, logic::globals::kSoundStatePtr, 4);
                if (const auto value = halo2::source_object_audio_view_operand_tu15(
                        this->s.native_audio_views, sound_state, pc, addr, width)) {
                    return *value;
                }
            }
        }
        return this->read(pc, addr, width);
    }

    void rep_stosd_neg1(std::uint32_t pc, std::uint32_t count, std::uint32_t dst) {
        auto &gp = this->gp;
        gp[ecx] = count;
        gp[edi] = dst;
        const std::uint32_t step = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (gp[ecx]) {
            this->store(pc, gp[edi], 4, gp[eax]);
            gp[edi] += step;
            --gp[ecx];
        }
    }

    void fcomip_pop(long double other) {
        this->s.flags = this->flags;
        this->s.compare_and_pop(other);
        this->flags = this->s.flags;
    }

    Outcome update_listener_reverb() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[esp] = flags.minus(gp[esp], 0x148u, 4);
        this->push(0x18e976u, gp[ebx]);
        this->push(0x18e977u, gp[ebp]);
        gp[ebp] = flags.logic(gp[ebp] | 0xffffffffu, 4);
        gp[eax] = gp[ebp];
        this->store(0x18e97du, gp[esp] + 0x48u, 4, gp[eax]);
        this->store(0x18e981u, gp[esp] + 0x4cu, 4, gp[eax]);
        this->store(0x18e985u, gp[esp] + 0x50u, 4, gp[eax]);
        this->push(0x18e989u, gp[esi]);
        gp[esi] = this->read(0x18e98au, logic::globals::kBspStatePtr, 4);
        this->store(0x18e990u, gp[esp] + 0x58u, 4, gp[eax]);
        this->push(0x18e994u, gp[edi]);
        gp[ebx] = flags.logic(gp[ebx] ^ gp[ebx], 4);
        gp[edi] = flags.logic(gp[edi] ^ gp[edi], 4);
        gp[eax] = 0xcu;
        gp[ecx] = gp[esp] + 0x50u;
        gp[eax] = flags.minus(gp[eax], gp[ecx], 4);
        this->store(0x18e9a4u, gp[esp] + 0x14u, 4, gp[esi]);
        this->store(0x18e9a8u, gp[esp] + 0x18u, 4, gp[ebx]);
        this->store(0x18e9acu, gp[esp] + 0x1cu, 4, gp[edi]);
        this->store(0x18e9b0u, gp[esp] + 0x48u, 4, gp[eax]);

        Outcome outcome = Outcome::no_active_users;
        bool first_iter = true;
        for (;;) {
            if (!first_iter) {
                gp[eax] = this->read(0x18e9b6u, gp[esp] + 0x48u, 4);
            }
            first_iter = false;

            flags.minus(gp[edi], 0xffffffb8u, 4);
            if (!flags.zf) {
                gp[ecx] = this->read(0x18e9c9u, logic::globals::kUserMappingPtr, 4);
                gp[edx] = gp[eax] + gp[ebx] * 4u;
                gp[edx] = flags.plus(gp[edx], gp[ecx], 4);
                flags.minus(this->read(0x18e9d4u, gp[esp] + 0x50u + gp[edx], 4), gp[ebp], 4);
                set_low_byte(gp[eax], flags.zf ? 0u : 1u);
                flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                if (!flags.zf) {
                    gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                    gp[edx] = gp[ebp];
                    gp[ecx] = flags.plus(gp[ecx], 0xcu, 4);
                    for (;;) {
                        flags.minus(this->read(0x18e9f0u, gp[ecx], 4), gp[ebp], 4);
                        if (!flags.zf) {
                            gp[edx] = gp[eax];
                            break;
                        }
                        gp[eax] = flags.increment(gp[eax], 4, false);
                        gp[ecx] = flags.plus(gp[ecx], 4u, 4);
                        flags.minus(gp[eax], 4u, 4);
                        if (flags.sf == flags.of) break;
                    }

                    flags.minus(gp[ebx], gp[edx], 4);
                    gp[eax] = this->read(0x18ea03u, logic::globals::kSoundStatePtr, 4);
                    gp[ecx] = gp[edi] + gp[eax] + 0x88u;
                    this->store(0x18ea0fu, gp[esp] + 0x44u, 4, gp[ecx]);

                    bool do_reverb = false;
                    if (flags.zf) {
                        set_low_byte(gp[eax], read_audio_view(0x18ea19u, gp[ecx] + 6u, 1));
                        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                        if (!flags.zf) {
                            gp[eax] = (gp[eax] & 0xffff0000u) | (read_audio_view(0x18ea24u, gp[ecx] + 4u, 2) & 0xffffu);
                            flags.minus(gp[eax] & 0xffffu, gp[ebp] & 0xffffu, 2);
                            if (!flags.zf) {
                                do_reverb = true;
                            }
                        }
                        if (!do_reverb && outcome == Outcome::no_active_users) {
                            outcome = Outcome::listener_inactive_or_unclustered;
                        }
                    }

                    if (do_reverb) {
                        gp[ecx] = flags.plus(gp[ecx], 0x30u, 4);
                        gp[edx] = read_audio_view(0x18ea34u, gp[ecx], 4);
                        gp[edi] = sign_ext16(gp[eax]);
                        gp[eax] = read_audio_view(0x18ea39u, gp[ecx] + 4u, 4);
                        gp[ecx] = read_audio_view(0x18ea3cu, gp[ecx] + 8u, 4);
                        this->store(0x18ea3fu, gp[esp] + 0x38u, 4, gp[edx]);
                        gp[edx] = this->read(0x18ea43u, gp[esp] + 0x15cu, 4);
                        this->push(0x18ea4au, gp[edx]);
                        this->push(0x18ea4bu, gp[ebp]);
                        this->push(0x18ea4cu, gp[edi]);
                        this->store(0x18ea4du, gp[esp] + 0x48u, 4, gp[eax]);
                        gp[eax] = gp[esp] + 0x44u;
                        this->push(0x18ea55u, gp[eax]);
                        this->push(0x18ea56u, gp[ebx]);
                        this->push(0x18ea57u, gp[esi]);
                        this->store(0x18ea58u, gp[esp] + 0x64u, 4, gp[edi]);
                        this->store(0x18ea5cu, gp[esp] + 0x58u, 4, gp[ecx]);
                        this->call(0x18ea60u, 0x18ea65u, logic::kUpdateBackgroundTarget,
                                   [&](auto &v) { invoke(v, logic::kUpdateBackgroundTarget, 0x18ea60u); });

                        flags.minus(gp[edi], gp[ebp], 4);
                        if (flags.zf) {
                            gp[ebx] = this->read(0x18eafdu, gp[esp] + 0x10u, 4);
                        } else {
                            gp[ecx] = gp[esp] + 0x10u;
                            this->push(0x18ea71u, gp[ecx]);
                            gp[edx] = gp[esp] + 0x64u;
                            this->push(0x18ea76u, gp[edx]);
                            gp[eax] = gp[esp] + 0x28u;
                            this->push(0x18ea7bu, gp[eax]);
                            this->push(0x18ea7cu, 0u);
                            gp[ecx] = gp[esp] + 0x78u;
                            this->push(0x18ea82u, gp[ecx]);
                            this->push(0x18ea83u, 0x7f7fffffu);
                            gp[edx] = gp[esp] + 0x50u;
                            this->push(0x18ea8cu, gp[edx]);
                            this->push(0x18ea8du, gp[edi]);
                            this->push(0x18ea8eu, gp[esi]);
                            this->call(0x18ea8fu, 0x18ea94u, logic::kFindReverbClustersTarget,
                                       [&](auto &v) { invoke(v, logic::kFindReverbClustersTarget, 0x18ea8fu); });

                            gp[ebx] = this->read(0x18ea94u, gp[esp] + 0x10u, 4);
                            flags.minus(gp[ebx], 1u, 4);
                            if (flags.zf || (flags.sf != flags.of)) {
                                flags.minus(gp[ebx], 2u, 4);
                                if (flags.sf != flags.of) {
                                    gp[edx] = 2u;
                                    gp[edx] = flags.minus(gp[edx], gp[ebx], 4);
                                    gp[edx] = flags.shift(gp[edx], 2u, 4);
                                    gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
                                    const auto cnt1 = flags.right(gp[edx], 2u, 4, false);
                                    rep_stosd_neg1(0x18eab8u, cnt1, gp[esp] + 0x60u + gp[ebx] * 4u);
                                    gp[ebp] = gp[esp] + 0x20u + gp[ebx] * 4u;
                                    const auto cnt2 = flags.right(gp[edx], 2u, 4, false);
                                    gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
                                    rep_stosd_neg1(0x18eac8u, cnt2, gp[ebp]);
                                    gp[esi] = gp[esp] + 0x68u + gp[ebx] * 4u;
                                    const auto cnt3 = flags.right(gp[edx], 2u, 4, false);
                                    gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
                                    const auto dst3 = gp[esi];
                                    gp[esi] = this->read(0x18ead8u, gp[esp] + 0x14u, 4);
                                    rep_stosd_neg1(0x18eadcu, cnt3, dst3);
                                    gp[ebp] = flags.logic(gp[ebp] | 0xffffffffu, 4);
                                }
                                this->store(0x18eae1u, gp[esp] + 0x10u, 4, 2u);
                                gp[ebx] = this->read(0x18eae9u, gp[esp] + 0x10u, 4);
                            }

                            flags.minus(this->read(0x18eaedu, gp[esp] + 0x20u, 4), gp[ebp], 4);
                            if (flags.zf) {
                                gp[eax] = this->read(0x18eaf3u, gp[esp] + 0x24u, 4);
                                this->store(0x18eaf7u, gp[esp] + 0x20u, 4, gp[eax]);
                            }
                        }

                        gp[eax] = gp[esp] + 0x128u;
                        gp[ecx] = 2u;
                        for (;;) {
                            this->store(0x18eb10u, gp[eax], 4, gp[ebp]);
                            gp[eax] = flags.plus(gp[eax], 0x1cu, 4);
                            gp[ecx] = flags.increment(gp[ecx], 4, true);
                            if (flags.zf) break;
                        }

                        gp[edi] = flags.logic(gp[edi] ^ gp[edi], 4);
                        flags.logic(gp[ebx] & gp[ebx], 4);
                        if (!flags.zf && (flags.sf == flags.of)) {
                            gp[ebp] = gp[esp] + 0x128u;
                            for (;;) {
                                gp[eax] = this->read(0x18eb30u, gp[esp] + 0x68u + gp[edi] * 4u, 4);
                                gp[ecx] = flags.logic(gp[ecx] | 0xffffffffu, 4);
                                flags.minus(gp[eax], 0xffffffffu, 4);
                                if (!flags.zf) {
                                    gp[edx] = this->read(0x18eb3cu, gp[esi] + 0xe0u, 4);
                                    gp[ecx] = gp[eax] + gp[eax] * 8u;
                                    gp[ecx] = this->read(0x18eb45u, gp[edx] + gp[ecx] * 8u + 0x24u, 4);
                                }
                                flags.minus(gp[eax], 0xffffffffu, 4);
                                xmm[0] = _mm_set_ss(as_f32(this->read(0x18eb4cu, logic::globals::kDefaultBlend, 4)));
                                if (!flags.zf) {
                                    gp[esi] = this->read(0x18eb56u, logic::globals::kBspStatePtr, 4);
                                    gp[esi] = this->read(0x18eb5cu, gp[esi] + 0xe0u, 4);
                                    gp[edx] = gp[eax] + gp[eax] * 8u;
                                    fp.push(ext_f32(this->read(0x18eb65u, gp[esi] + gp[edx] * 8u + 0x2cu, 4)));
                                    fp.status &= ~0x200u;
                                    gp[edx] = gp[esi] + gp[edx] * 8u;
                                    gp[esi] = this->read(0x18eb6cu, gp[esp] + 0x14u, 4);
                                    fp.st(0) = std::fabs(fp.st(0));
                                    fp.status &= ~0x200u;
                                    fp.push(ext_f32(this->read(0x18eb72u, logic::globals::kSmallEps, 4)));
                                    fp.status &= ~0x200u;
                                    this->fcomip_pop(fp.st(1));
                                    fp.status &= ~0x200u;
                                    fp.pop();
                                    if (flags.cf || flags.zf) {
                                        xmm[0] = _mm_set_ss(as_f32(this->read(0x18eb7eu, gp[edx] + 0x2cu, 4)));
                                    }
                                }

                                flags.minus(gp[eax], 0xffffffffu, 4);
                                this->store(0x18eb86u, gp[ebp] - 8u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                xmm[0] = _mm_set_ss(as_f32(this->read(0x18eb8bu, logic::globals::kOne, 4)));
                                this->store(0x18eb93u, gp[ebp], 4, gp[ecx]);
                                this->store(0x18eb96u, gp[ebp] - 4u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                if (!flags.zf) {
                                    outcome = Outcome::reverb_with_projected_portal;
                                    gp[edx] = this->read(0x18eb9du, gp[esp] + 0x4cu, 4);
                                    gp[ecx] = gp[esp] + 0x28u;
                                    this->push(0x18eba5u, gp[ecx]);
                                    flags.minus(gp[edx], this->read(0x18eba6u, gp[esp] + 0x64u + gp[edi] * 4u, 4), 4);
                                    gp[ecx] = this->read(0x18ebaau, gp[esi] + 0xe0u, 4);
                                    gp[eax] = gp[eax] + gp[eax] * 8u;
                                    gp[edx] = this->read(0x18ebb3u, gp[ecx] + gp[eax] * 8u + 0x28u, 4);
                                    gp[ecx] = this->read(0x18ebb7u, gp[esp] + 0x24u + gp[edi] * 4u, 4);
                                    this->push(0x18ebbbu, gp[edx]);
                                    gp[eax] = gp[esp] + 0x40u;
                                    this->push(0x18ebc0u, gp[eax]);
                                    gp[eax] = gp[esi];
                                    gp[esi] = this->read(0x18ebc3u, gp[esp] + 0x50u, 4);
                                    set_low_byte(gp[ebx], flags.zf ? 1u : 0u);
                                    this->call(0x18ebcau, 0x18ebcfu, logic::kProjectPortalTarget,
                                               [&](auto &v) { invoke(v, logic::kProjectPortalTarget, 0x18ebcau); });
                                    gp[ebx] = this->read(0x18ebcfu, gp[esp] + 0x10u, 4);
                                    gp[esi] = this->read(0x18ebd3u, gp[esp] + 0x14u, 4);
                                } else {
                                    if (outcome != Outcome::reverb_with_projected_portal) {
                                        outcome = Outcome::reverb_with_fallback_slot;
                                    }
                                    flags.minus(gp[ecx], 0xffffffffu, 4);
                                    xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
                                    xmm[2] = _mm_set_ss(as_f32(this->read(0x18ebdfu, logic::globals::kTwoPi, 4)));
                                    this->store(0x18ebe7u, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                                    this->store(0x18ebedu, gp[esp] + 0x2cu, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                                    this->store(0x18ebf3u, gp[esp] + 0x30u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                                    if (!flags.zf) {
                                        this->store(0x18ebfbu, gp[esp] + 0x30u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                    }
                                    this->store(0x18ec01u, gp[esp] + 0x34u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                                }

                                gp[edx] = this->read(0x18ec07u, gp[esp] + 0x28u, 4);
                                gp[eax] = this->read(0x18ec0bu, gp[esp] + 0x2cu, 4);
                                gp[ecx] = gp[ebp] + 4u;
                                this->store(0x18ec12u, gp[ecx], 4, gp[edx]);
                                gp[edx] = this->read(0x18ec14u, gp[esp] + 0x30u, 4);
                                this->store(0x18ec18u, gp[ecx] + 4u, 4, gp[eax]);
                                gp[eax] = this->read(0x18ec1bu, gp[esp] + 0x34u, 4);
                                gp[edi] = flags.increment(gp[edi], 4, false);
                                this->store(0x18ec20u, gp[ecx] + 8u, 4, gp[edx]);
                                gp[ebp] = flags.plus(gp[ebp], 0x1cu, 4);
                                flags.minus(gp[edi], gp[ebx], 4);
                                this->store(0x18ec28u, gp[ecx] + 0xcu, 4, gp[eax]);
                                if (flags.sf == flags.of) break;
                            }
                            gp[ebp] = flags.logic(gp[ebp] | 0xffffffffu, 4);
                        }

                        gp[eax] = gp[esp] + 0x120u;
                        this->call(0x18ec3bu, 0x18ec40u, logic::kBlendReverbTarget,
                                   [&](auto &v) { invoke(v, logic::kBlendReverbTarget, 0x18ec3bu); });
                        gp[ebx] = this->read(0x18ec40u, gp[esp] + 0x18u, 4);
                    }

                    gp[edi] = this->read(0x18ec44u, gp[esp] + 0x50u + gp[ebx] * 4u, 4);
                    gp[ecx] = this->read(0x18ec48u, logic::globals::kEnvHistoryPtr, 4);
                    gp[eax] = this->read(0x18ec4eu, gp[ecx] + gp[ebx] * 8u + 4u, 4);
                    flags.minus(gp[eax], gp[edi], 4);
                    gp[ebx] = gp[ecx] + gp[ebx] * 8u + 4u;
                    if (!flags.zf) {
                        flags.minus(gp[eax], gp[ebp], 4);
                        if (!flags.zf) {
                            gp[edx] = this->read(0x18ec62u, logic::globals::kTagTablePtr, 4);
                            gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                            gp[eax] = flags.shift(gp[eax], 4u, 4);
                            gp[eax] = this->read(0x18ec70u, gp[eax] + gp[edx] + 8u, 4);
                            gp[eax] = this->read(0x18ec74u, gp[eax] + 0x5cu, 4);
                            flags.minus(gp[eax], gp[ebp], 4);
                            if (!flags.zf) {
                                outcome = Outcome::environment_transition_played;
                                xmm[0] = _mm_set_ss(as_f32(this->read(0x18ec7bu, logic::globals::kOne, 4)));
                                gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                                this->push(0x18ec85u, gp[eax]);
                                gp[eax] = gp[esp] + 0xccu;
                                this->store(0x18ec8du, gp[esp] + 0xceu, 1, 0u);
                                this->store(0x18ec95u, gp[esp] + 0xccu, 2, gp[ecx] & 0xffffu);
                                this->store(0x18ec9du, gp[esp] + 0xcfu, 1, gp[ecx] & 0xffu);
                                this->store(0x18eca4u, gp[esp] + 0xd0u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                this->store(0x18ecadu, gp[esp] + 0xd4u, 4, gp[ecx]);
                                this->store(0x18ecb4u, gp[esp] + 0x114u, 4, gp[ebp]);
                                this->store(0x18ecbbu, gp[esp] + 0x110u, 4, gp[ebp]);
                                this->store(0x18ecc2u, gp[esp] + 0x11cu, 4, gp[ecx]);
                                this->store(0x18ecc9u, gp[esp] + 0x118u, 4, gp[ecx]);
                                this->store(0x18ecd0u, gp[esp] + 0x120u, 4, gp[ecx]);
                                this->call(0x18ecd7u, 0x18ecdcu, logic::kPlayTransitionTarget,
                                           [&](auto &v) { invoke(v, logic::kPlayTransitionTarget, 0x18ecd7u); });
                            }
                        }

                        flags.minus(gp[edi], gp[ebp], 4);
                        if (!flags.zf) {
                            gp[ecx] = this->read(0x18ece0u, logic::globals::kTagTablePtr, 4);
                            gp[eax] = flags.logic(gp[edi] & 0xffffu, 4);
                            gp[eax] = flags.shift(gp[eax], 4u, 4);
                            gp[eax] = this->read(0x18ecf0u, gp[eax] + gp[ecx] + 8u, 4);
                            gp[eax] = this->read(0x18ecf4u, gp[eax] + 0x54u, 4);
                            flags.minus(gp[eax], gp[ebp], 4);
                            if (!flags.zf) {
                                outcome = Outcome::environment_transition_played;
                                xmm[0] = _mm_set_ss(as_f32(this->read(0x18ecfbu, logic::globals::kOne, 4)));
                                gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                                this->push(0x18ed05u, gp[eax]);
                                gp[eax] = gp[esp] + 0x74u;
                                this->store(0x18ed0au, gp[esp] + 0x76u, 1, 0u);
                                this->store(0x18ed0fu, gp[esp] + 0x74u, 2, gp[ecx] & 0xffffu);
                                this->store(0x18ed14u, gp[esp] + 0x77u, 1, gp[ecx] & 0xffu);
                                this->store(0x18ed18u, gp[esp] + 0x78u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                this->store(0x18ed1eu, gp[esp] + 0x7cu, 4, gp[ecx]);
                                this->store(0x18ed22u, gp[esp] + 0xbcu, 4, gp[ebp]);
                                this->store(0x18ed29u, gp[esp] + 0xb8u, 4, gp[ebp]);
                                this->store(0x18ed30u, gp[esp] + 0xc4u, 4, gp[ecx]);
                                this->store(0x18ed37u, gp[esp] + 0xc0u, 4, gp[ecx]);
                                this->store(0x18ed3eu, gp[esp] + 0xc8u, 4, gp[ecx]);
                                this->call(0x18ed45u, 0x18ed4au, logic::kPlayTransitionTarget,
                                           [&](auto &v) { invoke(v, logic::kPlayTransitionTarget, 0x18ed45u); });
                            }
                        }

                        this->store(0x18ed4au, gp[ebx], 4, gp[edi]);
                    }
                    gp[ebx] = this->read(0x18ed4cu, gp[esp] + 0x18u, 4);
                    gp[edi] = this->read(0x18ed50u, gp[esp] + 0x1cu, 4);
                }
            }

            gp[edi] = flags.plus(gp[edi], 0x48u, 4);
            gp[ebx] = flags.increment(gp[ebx], 4, false);
            flags.minus(gp[edi], 0x120u, 4);
            this->store(0x18ed5eu, gp[esp] + 0x18u, 4, gp[ebx]);
            this->store(0x18ed62u, gp[esp] + 0x1cu, 4, gp[edi]);
            if (flags.sf == flags.of) break;
        }

        gp[edi] = this->pop(0x18ed6cu);
        gp[esi] = this->pop(0x18ed6du);
        gp[ebp] = this->pop(0x18ed6eu);
        gp[ebx] = this->pop(0x18ed6fu);
        gp[esp] = flags.plus(gp[esp], 0x148u, 4);
        this->ret(0x18ed76u, 4u);
        this->publish(0x18ed76u);
        return outcome;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_update_listener_reverb::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Invoke>
inline bool bridge(State &s, Reference reference, Invoke invoke) {
    return run_owner(
        s, 0x18e970u, 0x18ed76u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Invoke>{v, c, t, invoke}; });
}
} // namespace halo2::native_object_loop_audio_update_listener_reverb_detail

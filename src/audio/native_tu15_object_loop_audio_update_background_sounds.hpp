#pragma once
// Boundary adapter for object loop audio background sound updater (18DC70).
// ABI: stdcall(6 args: bsp, listener_idx, pos_ptr, cluster_idx, override_tag, dt), RET 24.
#include "audio/native_tu15_object_loop_audio_update_background_sounds_systems.hpp"
#include "audio/native_tu15_object_loop_audio_x87.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_update_background_sounds_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_update_background_sounds;
namespace x87 = halo2::native_object_loop_audio_x87;
using Outcome = logic::object_loop_audio_update_background_sounds::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_UPDATE_BACKGROUND_SOUNDS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_BACKGROUND_SOUNDS");
    return v;
}
enum Branch : unsigned {
    invalid_cluster_no_sounds,
    override_env_added_and_allocated,
    existing_loop_blended_and_decayed,
    stale_loop_marked_stopped,
    background_transition_portal_used,
    cluster_ambient_allocated,
    branch_count,
};
static_assert(unsigned(Outcome::cluster_ambient_allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio update background sounds"}; return v; }

template<class State, class Invoke>
struct Adapter : Port<State> {
    Invoke &invoke;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Invoke &inv)
        : Port<State>(s, c, t, {}), invoke(inv) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(std::bit_cast<float>(bits)); }
    static std::uint32_t sign_ext8(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(v))));
    }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    void eval_exp2_steps() {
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
    }

    void fcomip_pop(long double other) {
        this->s.flags = this->flags;
        this->s.compare_and_pop(other);
        this->flags = this->s.flags;
    }

    void eval_20_log10(std::uint32_t load_pc, std::uint32_t load_addr,
                       std::uint32_t mul_pc, std::uint32_t spill_pc, std::uint32_t spill_addr,
                       std::uint32_t min_db_pc) {
        auto &fp = this->s.fp;
        fp.push(ext_f32(this->read(load_pc, load_addr, 4)));
        fp.status &= ~0x200u;
        fp.push(x87::fldlg2());
        fp.status &= ~0x200u;
        std::swap(fp.st(0), fp.st(1));
        fp.status &= ~0x200u;
        {
            std::uint16_t st{};
            fp.st(1) = x87::fyl2x(fp.st(1), fp.st(0), st);
            fp.pop();
            fp.status = std::uint16_t((fp.status & ~0x200u) | (st & 0x200u));
        }
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(mul_pc, logic::globals::kTwenty, 4)));
        this->store(spill_pc, spill_addr, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
        fp.push(ext_f32(this->read(min_db_pc, logic::globals::kMinDb, 4)));
        fp.status &= ~0x200u;
        this->fcomip_pop(fp.st(1));
        fp.status &= ~0x200u;
        fp.pop();
    }

    Outcome update_background_sounds() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[esp] = flags.minus(gp[esp], 0x4e0u, 4);
        gp[eax] = this->read(0x18dc76u, gp[esp] + 0x4f0u, 4);
        this->push(0x18dc7du, gp[ebx]);
        this->push(0x18dc7eu, gp[ebp]);
        this->push(0x18dc7fu, gp[esi]);
        gp[esi] = flags.logic(gp[esi] ^ gp[esi], 4);
        flags.minus(gp[eax], 0xffffffffu, 4);
        this->push(0x18dc85u, gp[edi]);
        this->store(0x18dc86u, gp[esp] + 0x88u, 4, gp[esi]);
        this->store(0x18dc8du, gp[esp] + 0x28u, 4, 0xffffffffu);

        Outcome outcome = Outcome::invalid_cluster_no_sounds;
        if (flags.zf) {
            xmm[5] = _mm_set_ss(as_f32(this->read(0x18e11cu, logic::globals::kOne, 4)));
        } else {
            gp[ecx] = gp[esp] + 0x10u;
            this->push(0x18dc9fu, gp[ecx]);
            gp[edx] = gp[esp] + 0x3f4u;
            this->push(0x18dca7u, gp[edx]);
            gp[ecx] = gp[esp] + 0x2f8u;
            this->push(0x18dcafu, gp[ecx]);
            gp[edx] = gp[esp] + 0xf8u;
            this->push(0x18dcb7u, gp[edx]);
            gp[edx] = this->read(0x18dcb8u, gp[esp] + 0x50cu, 4);
            gp[ecx] = gp[esp] + 0x200u;
            this->push(0x18dcc6u, gp[ecx]);
            this->push(0x18dcc7u, 0x41a00000u);
            this->push(0x18dcccu, gp[edx]);
            this->push(0x18dccdu, gp[eax]);
            gp[eax] = this->read(0x18dcceu, gp[esp] + 0x514u, 4);
            this->push(0x18dcd5u, gp[eax]);
            this->store(0x18dcd6u, gp[esp] + 0x34u, 4, gp[esi]);
            this->call(0x18dcdau, 0x18dcdfu, logic::kFindBackgroundClustersTarget,
                       [&](auto &v) { invoke(v, logic::kFindBackgroundClustersTarget, 0x18dcdau); });

            gp[eax] = this->read(0x18dcdfu, gp[esp] + 0x10u, 4);
            gp[edi] = flags.logic(gp[edi] ^ gp[edi], 4);
            flags.minus(gp[eax], gp[esi], 4);
            this->store(0x18dce7u, gp[esp] + 0x34u, 4, gp[esi]);
            this->store(0x18dcebu, gp[esp] + 0x14u, 4, gp[edi]);
            if (!flags.zf && (flags.sf == flags.of)) {
                xmm[7] = _mm_set_ss(as_f32(this->read(0x18dcf5u, logic::globals::kUnderwaterScale, 4)));
                for (;;) {
                    flags.minus(gp[esi], 2u, 4);
                    if (flags.zf) break;
                    gp[ebx] = this->read(0x18dd09u, gp[esp] + 0x1f0u + gp[edi] * 4u, 4);
                    flags.minus(gp[ebx], 0xffffffffu, 4);
                    if (!flags.zf) {
                        gp[edx] = this->read(0x18dd19u, gp[esp] + 0x4f4u, 4);
                        gp[eax] = this->read(0x18dd20u, gp[edx] + 0xd8u, 4);
                        gp[ecx] = flags.product(gp[ebx], 0x64u);
                        gp[ebp] = gp[ecx] + gp[eax];
                        gp[ecx] = this->read(0x18dd2eu, gp[ebp] + 0x24u, 4);
                        flags.minus(gp[ecx], 0xffffffffu, 4);
                        if (!flags.zf) {
                            set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) ^ (gp[edx] & 0xffu), 1));
                            gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                            flags.logic(gp[esi] & gp[esi], 4);
                            bool duplicate = false;
                            if (!flags.zf && (flags.sf == flags.of)) {
                                gp[edi] = gp[esp] + 0x4cu;
                                for (;;) {
                                    flags.logic((gp[edx] & 0xffu) & (gp[edx] & 0xffu), 1);
                                    if (!flags.zf) {
                                        duplicate = true;
                                        break;
                                    }
                                    flags.minus(this->read(0x18dd4eu, gp[edi], 4), gp[ecx], 4);
                                    set_low_byte(gp[edx], flags.zf ? 1u : 0u);
                                    gp[eax] = flags.increment(gp[eax], 4, false);
                                    gp[edi] = flags.plus(gp[edi], 0x28u, 4);
                                    flags.minus(gp[eax], gp[esi], 4);
                                    if (flags.sf == flags.of) break;
                                }
                                if (!duplicate) {
                                    flags.logic((gp[edx] & 0xffu) & (gp[edx] & 0xffu), 1);
                                    if (!flags.zf) duplicate = true;
                                }
                                gp[edi] = this->read(duplicate ? 0x18de3eu : 0x18dd63u, gp[esp] + 0x14u, 4);
                            }
                            if (!duplicate) {
                                gp[eax] = this->read(0x18dd67u, gp[ebp] + 0x48u, 4);
                                gp[edx] = this->read(0x18dd6au, gp[esp] + 0x3f0u + gp[edi] * 4u, 4);
                                gp[esi] = flags.increment(gp[esi], 4, false);
                                flags.logic((gp[eax] & 0xffu) & 1u, 1);
                                this->store(0x18dd74u, gp[esp] + 0x34u, 4, gp[esi]);
                                gp[esi] = gp[esi] + gp[esi] * 4u;
                                gp[esi] = gp[esp] + 0x10u + gp[esi] * 8u;
                                this->store(0x18dd7fu, gp[esi] + 0x14u, 4, gp[ecx]);
                                gp[ecx] = this->read(0x18dd82u, gp[esp] + 0xecu + gp[edi] * 4u, 4);
                                this->store(0x18dd89u, gp[esi] + 0x10u, 4, gp[ebx]);
                                this->store(0x18dd8cu, gp[esi] + 0x20u, 4, gp[ecx]);
                                this->store(0x18dd8fu, gp[esi] + 0x18u, 4, gp[edx]);
                                if (!flags.zf) {
                                    gp[ecx] = this->read(0x18dd94u, gp[ebp] + 0x4cu, 4);
                                    gp[edx] = this->read(0x18dd97u, gp[ebp] + 0x50u, 4);
                                    this->store(0x18dd9au, gp[esi] + 4u, 4, gp[ecx]);
                                    gp[ecx] = this->read(0x18dd9du, gp[ebp] + 0x54u, 4);
                                    this->store(0x18dda0u, gp[esi] + 8u, 4, gp[edx]);
                                    this->store(0x18dda3u, gp[esi] + 0xcu, 4, gp[ecx]);
                                } else {
                                    xmm[0] = _mm_set_ss(as_f32(this->read(0x18dda8u, logic::globals::kOne, 4)));
                                    this->store(0x18ddb0u, gp[esi] + 4u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                    this->store(0x18ddb5u, gp[esi] + 8u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                    this->store(0x18ddbau, gp[esi] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                }

                                flags.logic((gp[eax] & 0xffu) & 8u, 1);
                                if (!flags.zf) {
                                    xmm[1] = _mm_set_ss(as_f32(this->read(0x18ddc3u, gp[esi] + 4u, 4)));
                                    gp[eax] = this->read(0x18ddc8u, logic::globals::kUnderwaterFlagPtr, 4);
                                    xmm[0] = xmm[7];
                                    xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                                    this->store(0x18ddd4u, gp[esi] + 4u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                                    xmm[1] = _mm_set_ss(as_f32(this->read(0x18ddd9u, gp[esi] + 8u, 4)));
                                    flags.logic(gp[eax] & gp[eax], 4);
                                    xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                                    xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x18dde4u, gp[esi] + 0xcu, 4))));
                                    set_low_byte(gp[edx], flags.zf ? 1u : 0u);
                                    this->store(0x18ddecu, gp[esi] + 0x24u, 1, gp[edx] & 0xffu);
                                    this->store(0x18ddefu, gp[esi] + 8u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                                    this->store(0x18ddf4u, gp[esi] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                } else {
                                    this->store(0x18ddfbu, gp[esi] + 0x24u, 1, 0u);
                                }

                                gp[eax] = this->read(0x18ddffu, gp[esp] + 0x2f0u + gp[edi] * 4u, 4);
                                flags.minus(gp[eax], 0xffffffffu, 4);
                                if (!flags.zf) {
                                    gp[ecx] = gp[eax] + gp[eax] * 8u;
                                    gp[eax] = this->read(0x18de0eu, gp[esp] + 0x4f4u, 4);
                                    gp[edx] = this->read(0x18de15u, gp[eax] + 0x60u, 4);
                                    gp[ecx] = gp[edx] + gp[ecx] * 4u;
                                    gp[edx] = this->read(0x18de1bu, gp[esp] + 0x4fcu, 4);
                                    this->call(0x18de22u, 0x18de27u, logic::kPortalDistanceTarget,
                                               [&](auto &v) { invoke(v, logic::kPortalDistanceTarget, 0x18de22u); });
                                    this->store(0x18de27u, gp[esi], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                    gp[esi] = this->read(0x18de2bu, gp[esp] + 0x34u, 4);
                                } else {
                                    xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                                    this->store(0x18de34u, gp[esi], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                    gp[esi] = this->read(0x18de38u, gp[esp] + 0x34u, 4);
                                }
                            }
                        }
                    }

                    gp[eax] = this->read(0x18de42u, gp[esp] + 0x10u, 4);
                    gp[edi] = flags.increment(gp[edi], 4, false);
                    flags.minus(gp[edi], gp[eax], 4);
                    this->store(0x18de49u, gp[esp] + 0x14u, 4, gp[edi]);
                    if (flags.sf == flags.of) break;
                }
            }

            gp[eax] = this->read(0x18de53u, gp[esp] + 0x500u, 4);
            gp[edx] = this->read(0x18de5au, gp[esp] + 0x3f0u, 4);
            gp[ecx] = this->read(0x18de61u, gp[esp] + 0x10u, 4);
            flags.minus(gp[eax], gp[edx], 4);
            set_low_byte(gp[eax], flags.zf ? 1u : 0u);
            flags.minus(gp[ecx], 1u, 4);
            this->store(0x18de6du, gp[esp] + 0x1fu, 1, gp[eax] & 0xffu);

            bool did_transition_portal = false;
            if (!flags.zf && (flags.sf == flags.of)) {
                flags.logic(gp[esi] & gp[esi], 4);
                if (!flags.zf) {
                    flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
                    if (!flags.zf) {
                        gp[ebp] = this->read(0x18de7bu, gp[esp] + 0x48u, 4);
                        gp[ecx] = this->read(0x18de7fu, gp[esp] + 0x4f4u, 4);
                        gp[ebp] = flags.product(gp[ebp], 0x64u);
                        gp[ecx] = this->read(0x18de89u, gp[ecx] + 0xd8u, 4);
                        gp[edx] = this->read(0x18de8fu, gp[esp] + 0x10u, 4);
                        gp[eax] = 1u;
                        gp[ebp] = flags.plus(gp[ebp], gp[ecx], 4);
                        flags.minus(gp[edx], gp[eax], 4);
                        if (!flags.zf && (flags.sf == flags.of)) {
                            gp[edx] = this->read(0x18de9eu, gp[esp] + 0x4cu, 4);
                            for (;;) {
                                gp[edi] = this->read(0x18dea2u, gp[esp] + 0x1f0u + gp[eax] * 4u, 4);
                                flags.minus(gp[edi], 0xffffffffu, 4);
                                if (!flags.zf) {
                                    gp[ebx] = flags.product(gp[edi], 0x64u);
                                    flags.minus(this->read(0x18deb3u, gp[ebx] + gp[ecx] + 0x24u, 4), gp[edx], 4);
                                    if (flags.zf) {
                                        gp[eax] = this->read(0x18df58u, gp[esp] + 0x2f0u + gp[eax] * 4u, 4);
                                        gp[ebx] = this->read(0x18df5fu, gp[esp] + 0x4f4u, 4);
                                        gp[edx] = gp[eax] + gp[eax] * 8u;
                                        gp[eax] = this->read(0x18df69u, gp[ebx] + 0x60u, 4);
                                        gp[ecx] = gp[eax] + gp[edx] * 4u;
                                        gp[edx] = this->read(0x18df6fu, gp[esp] + 0x4fcu, 4);
                                        gp[eax] = gp[ebx];
                                        this->call(0x18df78u, 0x18df7du, logic::kPortalDistanceTarget,
                                                   [&](auto &v) { invoke(v, logic::kPortalDistanceTarget, 0x18df78u); });
                                        gp[ecx] = this->read(0x18df7du, gp[ebp] + 0x48u, 4);
                                        gp[eax] = flags.logic(gp[ecx] & 4u, 4);
                                        this->store(0x18df85u, gp[esp] + 0x38u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                        bool has_bit4 = !flags.zf;
                                        bool has_bit2 = false;
                                        if (!has_bit4) {
                                            flags.logic((gp[ecx] & 0xffu) & 2u, 1);
                                            has_bit2 = !flags.zf;
                                        }
                                        if (has_bit4 || has_bit2) {
                                            did_transition_portal = true;
                                            outcome = Outcome::background_transition_portal_used;
                                            gp[ebp] = this->read(0x18df96u, gp[ebx] + 0xd8u, 4);
                                            gp[edi] = flags.product(gp[edi], 0x64u);
                                            xmm[5] = _mm_set_ss(as_f32(this->read(0x18df9fu, logic::globals::kOne, 4)));
                                            gp[edi] = flags.plus(gp[edi], gp[ebp], 4);
                                            flags.logic(gp[eax] & gp[eax], 4);
                                            if (!flags.zf) {
                                                flags.logic(this->read(0x18dfadu, gp[edi] + 0x48u, 1) & 1u, 1);
                                                xmm[0] = !flags.zf ? _mm_set_ss(as_f32(this->read(0x18dfb3u, gp[edi] + 0x4cu, 4))) : xmm[5];
                                                this->store(0x18dfbdu, gp[esp] + 0x44u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                            }
                                            flags.logic((gp[ecx] & 0xffu) & 2u, 1);
                                            if (!flags.zf) {
                                                flags.logic(this->read(0x18dfccu, gp[edi] + 0x48u, 1) & 1u, 1);
                                                if (!flags.zf) {
                                                    xmm[0] = _mm_set_ss(as_f32(this->read(0x18dfd2u, gp[edi] + 0x4cu, 4)));
                                                    this->store(0x18dfd7u, gp[esp] + 0x40u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                                } else {
                                                    xmm[0] = xmm[5];
                                                    this->store(0x18dfe5u, gp[esp] + 0x40u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                                                }
                                            }
                                        }
                                        break;
                                    }
                                }
                                gp[edi] = this->read(0x18debdu, gp[esp] + 0x10u, 4);
                                gp[eax] = flags.increment(gp[eax], 4, false);
                                flags.minus(gp[eax], gp[edi], 4);
                                if (flags.sf == flags.of) break;
                            }
                        }
                    }
                }
            }

            if (!did_transition_portal) {
                xmm[5] = _mm_set_ss(as_f32(this->read(0x18dec6u, logic::globals::kOne, 4)));
                gp[ebx] = this->read(0x18deceu, gp[esp] + 0x4f4u, 4);
            }

            gp[edi] = flags.logic(gp[edi] ^ gp[edi], 4);
            flags.logic(gp[esi] & gp[esi], 4);
            this->store(0x18ded9u, gp[esp] + 0x10u, 4, gp[esi]);
            if (!flags.zf && (flags.sf == flags.of)) {
                gp[ecx] = this->read(0x18dee3u, gp[ebx] + 0xd8u, 4);
                gp[edx] = this->read(0x18dee9u, logic::globals::kBspStatePtr, 4);
                gp[ebx] = this->read(0x18deefu, gp[edx] + 0xd8u, 4);
                xmm[4] = _mm_set_ss(as_f32(this->read(0x18def5u, logic::globals::kThree, 4)));
                this->store(0x18defdu, gp[esp] + 0x18u, 4, gp[ecx]);

                for (;;) {
                    gp[edx] = this->read(0x18df01u, gp[esp] + 0x18u, 4);
                    gp[eax] = this->read(0x18df05u, gp[esp] + 0x88u, 4);
                    gp[ecx] = gp[edi] + gp[edi] * 4u;
                    gp[ebp] = this->read(0x18df0fu, gp[esp] + 0x48u + gp[ecx] * 8u, 4);
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x18df13u, gp[esp] + 0x38u + gp[ecx] * 8u, 4)));
                    gp[ecx] = gp[esp] + 0x38u + gp[ecx] * 8u;
                    gp[esi] = flags.product(gp[ebp], 0x64u);
                    fp.push(ext_f32(this->read(0x18df22u, gp[esi] + gp[edx] + 0x44u, 4)));
                    fp.status &= ~0x200u;
                    this->store(0x18df26u, gp[esp] + 0x14u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
                    fp.st(0) = -fp.st(0);
                    fp.status &= ~0x200u;
                    fp.st(0) = std::fabs(fp.st(0));
                    fp.status &= ~0x200u;
                    fp.push(ext_f32(this->read(0x18df2eu, logic::globals::kSmallEps, 4)));
                    fp.status &= ~0x200u;
                    this->fcomip_pop(fp.st(1));
                    fp.status &= ~0x200u;
                    fp.pop();

                    if (!flags.cf && !flags.zf) {
                        xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
                        flags.scalar_compare(xmm[1], xmm[0], false);
                        xmm[0] = (!flags.cf && !flags.zf) ? xmm[1] : xmm[5];
                    } else {
                        xmm[0] = _mm_div_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x18df3eu, gp[esp] + 0x14u, 4))));
                        xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
                        flags.scalar_compare(xmm[1], xmm[0], false);
                        if (!flags.cf && !flags.zf) {
                            xmm[0] = xmm[1];
                        } else {
                            flags.scalar_compare(xmm[0], xmm[5], false);
                            if (!flags.cf && !flags.zf) {
                                xmm[0] = xmm[5];
                            }
                        }
                    }

                    xmm[3] = _mm_set_ss(as_f32(this->read(0x18e005u, logic::globals::kTwo, 4)));
                    xmm[2] = _mm_mul_ss(xmm[0], xmm[0]);
                    xmm[0] = _mm_mul_ss(xmm[0], xmm[2]);
                    xmm[1] = xmm[2];
                    xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
                    xmm[1] = _mm_mul_ss(xmm[1], xmm[4]);
                    xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
                    xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
                    flags.scalar_compare(xmm[0], xmm[1], false);
                    if (!flags.cf && !flags.zf) {
                        xmm[1] = xmm[0];
                    } else {
                        flags.scalar_compare(xmm[1], xmm[5], false);
                        if (!flags.cf && !flags.zf) {
                            xmm[1] = xmm[5];
                        }
                    }

                    set_low_byte(gp[edx], this->read(0x18e03cu, gp[esp] + 0x1fu, 1));
                    flags.logic((gp[edx] & 0xffu) & (gp[edx] & 0xffu), 1);
                    xmm[0] = !flags.zf ? _mm_set_ss(as_f32(this->read(0x18e044u, gp[ecx] + 4u, 4)))
                                       : _mm_set_ss(as_f32(this->read(0x18e04bu, gp[ecx] + 0xcu, 4)));
                    gp[edx] = this->read(0x18e050u, gp[ecx] + 0x14u, 4);
                    xmm[2] = _mm_set_ss(as_f32(this->read(0x18e053u, gp[ecx] + 8u, 4)));
                    gp[eax] = flags.increment(gp[eax], 4, false);
                    this->store(0x18e059u, gp[esp] + 0x88u, 4, gp[eax]);
                    gp[eax] = flags.shift(gp[eax], 5u, 4);
                    flags.logic(gp[edi] & gp[edi], 4);
                    gp[eax] = gp[esp] + 0x6cu + gp[eax];
                    xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
                    this->store(0x18e06du, gp[eax], 4, gp[edx]);
                    gp[edx] = this->read(0x18e06fu, gp[ecx] + 0x20u, 4);
                    xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
                    xmm[0] = _mm_add_ss(xmm[0], xmm[2]);
                    this->store(0x18e07au, gp[ecx] + 0x1cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    this->store(0x18e07fu, gp[eax] + 0xcu, 4, gp[edx]);
                    this->store(0x18e082u, gp[eax] + 4u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));

                    bool set_primary = false;
                    if (flags.zf) {
                        gp[edx] = this->read(0x18e089u, logic::globals::kEnvOverridePtr, 4);
                        flags.logic(gp[edx] & gp[edx], 4);
                        if (flags.zf) {
                            set_primary = true;
                        } else {
                            flags.minus(this->read(0x18e093u, gp[edx] + 5u, 1), 0u, 1);
                            if (flags.zf) {
                                set_primary = true;
                            } else {
                                gp[edx] = this->read(0x18e099u, logic::globals::kEnvHistoryPtr, 4);
                                flags.minus(this->read(0x18e09fu, gp[edx] + 0x240u, 1), 0u, 1);
                                if (!flags.zf) set_primary = true;
                            }
                        }
                    }
                    gp[edx] = set_primary ? 1u : flags.logic(gp[edx] ^ gp[edx], 4);

                    fp.push(ext_f32(this->read(0x18e0b1u, gp[ebx] + gp[esi] + 0x58u, 4)));
                    fp.status &= ~0x200u;
                    this->store(0x18e0b5u, gp[eax] + 0x1cu, 1, gp[edx] & 0xffu);
                    gp[edx] = this->read(0x18e0b8u, gp[ecx] + 0x18u, 4);
                    fp.st(0) = std::fabs(fp.st(0));
                    fp.status &= ~0x200u;
                    this->store(0x18e0bdu, gp[eax] + 0x14u, 4, gp[edx]);
                    gp[edx] = gp[ebx] + gp[esi] + 0x58u;
                    fp.push(ext_f32(this->read(0x18e0c4u, logic::globals::kSmallEps, 4)));
                    fp.status &= ~0x200u;
                    this->fcomip_pop(fp.st(1));
                    fp.status &= ~0x200u;
                    fp.pop();
                    this->store(0x18e0ceu, gp[eax] + 0x10u, 4, gp[edi]);
                    this->store(0x18e0d1u, gp[eax] + 0x18u, 4, gp[ebp]);
                    xmm[0] = xmm[3];
                    if (flags.cf || flags.zf) {
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x18e0d9u, gp[edx], 4)));
                    }
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x18e0ddu, gp[esp] + 0x508u, 4)));
                    set_low_byte(gp[ecx], this->read(0x18e0e6u, gp[ecx] + 0x24u, 1));
                    xmm[1] = _mm_div_ss(xmm[1], xmm[0]);
                    this->store(0x18e0edu, gp[eax] + 8u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                    this->store(0x18e0f2u, gp[eax] + 0x1du, 1, gp[ecx] & 0xffu);

                    gp[eax] = this->read(0x18e0f5u, gp[esp] + 0x10u, 4);
                    gp[edi] = flags.increment(gp[edi], 4, false);
                    flags.minus(gp[edi], gp[eax], 4);
                    if (flags.sf == flags.of) break;
                }
                gp[esi] = this->read(0x18e102u, gp[esp] + 0x34u, 4);
            }

            set_low_byte(gp[eax], this->read(0x18e106u, gp[esp] + 0x1fu, 1));
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            if (!flags.zf) {
                flags.logic(gp[esi] & gp[esi], 4);
                if (!flags.zf) {
                    gp[edx] = this->read(0x18e112u, gp[esp] + 0x48u, 4);
                    this->store(0x18e116u, gp[esp] + 0x28u, 4, gp[edx]);
                }
            }
        }

        // Environment override sound handling
        gp[eax] = this->read(0x18e124u, gp[esp] + 0x504u, 4);
        flags.minus(gp[eax], 0xffffffffu, 4);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x18e12eu, logic::globals::kMinDb, 4)));
        if (flags.zf) {
            xmm[2] = _mm_xor_ps(xmm[2], xmm[2]);
        } else {
            gp[ecx] = this->read(0x18e13cu, logic::globals::kTagTablePtr, 4);
            gp[edx] = this->read(0x18e142u, gp[esp] + 0x88u, 4);
            gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
            gp[eax] = flags.shift(gp[eax], 4u, 4);
            gp[esi] = this->read(0x18e151u, gp[eax] + gp[ecx] + 8u, 4);
            gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
            flags.logic(gp[edx] & gp[edx], 4);
            if (!flags.zf && (flags.sf == flags.of)) {
                xmm[1] = _mm_sub_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x18e162u, gp[esi] + 0x48u, 4))));
                gp[eax] = gp[esp] + 0x98u;
                for (;;) {
                    xmm[2] = _mm_xor_ps(xmm[2], xmm[2]);
                    flags.scalar_compare(xmm[2], xmm[1], false);
                    if (!flags.cf && !flags.zf) {
                        this->store(0x18e178u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                    } else {
                        flags.scalar_compare(xmm[1], xmm[5], false);
                        this->store(0x18e183u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
                        if (flags.cf || flags.zf) {
                            this->store(0x18e18bu, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                        }
                    }
                    flags.scalar_compare(xmm[1], xmm[2], false);
                    if (flags.cf || flags.zf) {
                        xmm[0] = xmm[4];
                    } else {
                        eval_20_log10(0x18e196u, gp[esp] + 0x14u, 0x18e1a0u, 0x18e1a6u, gp[esp] + 0x10u, 0x18e1aau);
                        if (!flags.cf && !flags.zf) {
                            xmm[0] = xmm[4];
                        } else {
                            xmm[0] = _mm_set_ss(as_f32(this->read(0x18e1b6u, gp[esp] + 0x10u, 4)));
                            flags.scalar_compare(xmm[0], xmm[2], false);
                            if (!flags.cf && !flags.zf) xmm[0] = xmm[2];
                        }
                    }
                    flags.scalar_compare(xmm[4], xmm[0], false);
                    this->store(0x18e1ccu, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    if (!flags.cf && !flags.zf) {
                        gp[edx] = 0xc2800000u;
                    } else {
                        flags.scalar_compare(xmm[0], xmm[2], false);
                        if (!flags.cf && !flags.zf) {
                            gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
                        } else {
                            gp[edx] = this->read(0x18e1e4u, gp[esp] + 0x18u, 4);
                        }
                    }
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x18e1e8u, gp[eax], 4)));
                    this->store(0x18e1ecu, gp[esp] + 0x10u, 4, gp[edx]);
                    xmm[0] = _mm_add_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x18e1f0u, gp[esp] + 0x10u, 4))));
                    this->store(0x18e1f6u, gp[eax], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    gp[edx] = this->read(0x18e1fau, gp[esp] + 0x88u, 4);
                    gp[ecx] = flags.increment(gp[ecx], 4, false);
                    gp[eax] = flags.plus(gp[eax], 0x20u, 4);
                    flags.minus(gp[ecx], gp[edx], 4);
                    if (flags.sf == flags.of) break;
                }
            } else {
                xmm[2] = _mm_xor_ps(xmm[2], xmm[2]);
            }

            gp[ecx] = this->read(0x18e212u, gp[esi] + 0x3cu, 4);
            flags.minus(gp[ecx], 0xffffffffu, 4);
            if (!flags.zf) {
                outcome = Outcome::override_env_added_and_allocated;
                xmm[0] = _mm_set_ss(as_f32(this->read(0x18e21eu, gp[esi] + 0x4cu, 4)));
                gp[edx] = flags.increment(gp[edx], 4, false);
                this->store(0x18e224u, gp[esp] + 0x88u, 4, gp[edx]);
                gp[edx] = flags.shift(gp[edx], 5u, 4);
                flags.scalar_compare(xmm[2], xmm[0], false);
                gp[eax] = gp[esp] + 0x6cu + gp[edx];
                this->store(0x18e235u, gp[eax], 4, gp[ecx]);
                if (!flags.cf && !flags.zf) {
                    this->store(0x18e239u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                } else {
                    flags.scalar_compare(xmm[0], xmm[5], false);
                    this->store(0x18e244u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
                    if (flags.cf || flags.zf) {
                        this->store(0x18e24cu, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    }
                }
                flags.scalar_compare(xmm[0], xmm[2], false);
                if (flags.cf || flags.zf) {
                    xmm[0] = xmm[4];
                } else {
                    eval_20_log10(0x18e257u, gp[esp] + 0x14u, 0x18e261u, 0x18e267u, gp[esp] + 0x14u, 0x18e26bu);
                    if (!flags.cf && !flags.zf) {
                        xmm[0] = xmm[4];
                    } else {
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x18e277u, gp[esp] + 0x14u, 4)));
                        flags.scalar_compare(xmm[0], xmm[2], false);
                        if (!flags.cf && !flags.zf) xmm[0] = xmm[2];
                    }
                }
                flags.scalar_compare(xmm[4], xmm[0], false);
                this->store(0x18e28du, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                if (!flags.cf && !flags.zf) {
                    gp[ecx] = 0xc2800000u;
                } else {
                    flags.scalar_compare(xmm[0], xmm[2], false);
                    if (!flags.cf && !flags.zf) {
                        gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                    } else {
                        gp[ecx] = this->read(0x18e2a5u, gp[esp] + 0x18u, 4);
                    }
                }
                this->store(0x18e2a9u, gp[eax] + 0xcu, 4, gp[ecx]);
                this->store(0x18e2acu, gp[eax] + 4u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
                this->store(0x18e2b1u, gp[eax] + 0x1cu, 1, 1u);
                this->store(0x18e2b5u, gp[eax] + 0x10u, 4, 2u);
            }
        }

        // Collect existing background looping sounds (type == 0, bg_idx != -1)
        gp[edi] = this->read(0x18e2c1u, logic::globals::kLoopingSoundsArrayPtr, 4);
        gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
        this->store(0x18e2c9u, gp[esp] + 0x2cu, 4, gp[edx]);
        this->store(0x18e2cdu, gp[esp] + 0xecu, 4, 0u);
        this->store(0x18e2d8u, gp[esp] + 0x30u, 4, gp[edx]);
        gp[esi] = flags.logic(gp[esi] | 0xffffffffu, 4);
        gp[ebp] = 0xfdffu;

        for (;;) {
            gp[esi] = flags.increment(gp[esi], 4, false);
            if (flags.sf) break;
            gp[edx] = this->read(0x18e2e7u, gp[edi] + 0x38u, 4);
            flags.minus(gp[esi], gp[edx], 4);
            if (flags.sf == flags.of) break;
            gp[eax] = this->read(0x18e2eeu, gp[edi] + 0x48u, 4);

            bool found_bit = false;
            for (;;) {
                gp[ecx] = flags.logic(gp[esi] & 0x1fu, 4);
                gp[ebx] = 1u;
                gp[ebx] = flags.shift(gp[ebx], gp[ecx] & 0xffu, 4);
                gp[ecx] = flags.right(gp[esi], 5u, 4, true);
                flags.logic(this->read(0x18e302u, gp[eax] + gp[ecx] * 4u, 4) & gp[ebx], 4);
                if (!flags.zf) {
                    found_bit = true;
                    break;
                }
                gp[esi] = flags.increment(gp[esi], 4, false);
                flags.minus(gp[esi], gp[edx], 4);
                if (flags.sf == flags.of) break;
            }
            if (!found_bit) break;
            flags.minus(gp[esi], 0xffffffffu, 4);
            if (flags.zf) break;

            gp[eax] = this->read(0x18e443u, gp[edi] + 0x24u, 4);
            gp[ebx] = this->read(0x18e446u, gp[edi] + 0x44u, 4);
            gp[eax] = flags.product(gp[eax], gp[esi]);
            gp[ecx] = sign_ext16(this->read(0x18e44cu, gp[eax] + gp[ebx], 2));
            set_low_byte(gp[edx], this->read(0x18e450u, gp[eax] + gp[ebx] + 3u, 1));
            gp[eax] = flags.plus(gp[eax], gp[ebx], 4);
            gp[ecx] = flags.shift(gp[ecx], 0x10u, 4);
            gp[ecx] = flags.logic(gp[ecx] | gp[esi], 4);
            flags.logic((gp[edx] & 0xffu) & (gp[edx] & 0xffu), 1);
            if (flags.zf) {
                gp[edx] = sign_ext8(this->read(0x18e463u, gp[eax] + 0x14u, 1));
                flags.minus(gp[edx], 0xffffffffu, 4);
                if (!flags.zf) {
                    gp[edx] = this->read(0x18e470u, gp[esp] + 0xecu, 4);
                    const auto cleared = flags.logic(this->read(0x18e477u, gp[eax] + 4u, 2) & (gp[ebp] & 0xffffu), 2);
                    this->store(0x18e477u, gp[eax] + 4u, 2, cleared);
                    xmm[4] = _mm_set_ss(as_f32(this->read(0x18e47bu, logic::globals::kMinDb, 4)));
                    gp[eax] = gp[edx];
                    gp[edx] = flags.increment(gp[edx], 4, false);
                    this->store(0x18e486u, gp[esp] + 0xecu, 4, gp[edx]);
                    this->store(0x18e48du, gp[esp] + 0xf0u + gp[eax] * 4u, 4, gp[ecx]);
                }
            }
        }

        // Update/allocate desired background sounds
        gp[eax] = this->read(0x18e310u, gp[esp] + 0x88u, 4);
        gp[ebx] = flags.logic(gp[ebx] | 0xffffffffu, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        if (!flags.zf && (flags.sf == flags.of)) {
            gp[ebp] = gp[esp] + 0x8cu;
            this->store(0x18e329u, gp[esp] + 0x18u, 4, gp[eax]);
            for (;;) {
                gp[eax] = this->read(0x18e330u, gp[esp] + 0xecu, 4);
                gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                flags.logic(gp[eax] & gp[eax], 4);
                bool matched_existing = false;
                if (!flags.zf && (flags.sf == flags.of)) {
                    for (;;) {
                        gp[esi] = this->read(0x18e340u, gp[esp] + 0xf0u + gp[ecx] * 4u, 4);
                        flags.minus(gp[esi], gp[ebx], 4);
                        if (!flags.zf) {
                            gp[eax] = flags.logic(gp[esi] & 0xffffu, 4);
                            gp[edx] = gp[eax] + gp[eax] * 2u;
                            gp[eax] = this->read(0x18e355u, gp[edi] + 0x44u, 4);
                            gp[edx] = this->read(0x18e358u, gp[eax] + gp[edx] * 8u + 0xcu, 4);
                            flags.minus(gp[edx], this->read(0x18e35cu, gp[ebp], 4), 4);
                            if (flags.zf) {
                                matched_existing = true;
                                gp[eax] = flags.right(gp[ecx], 5u, 4, true);
                                gp[ecx] = flags.logic(gp[ecx] & 0x1fu, 4);
                                gp[edx] = 1u;
                                gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
                                gp[ecx] = this->read(0x18e4a8u, gp[esp] + 0x2cu + gp[eax] * 4u, 4);
                                gp[eax] = gp[esp] + 0x2cu + gp[eax] * 4u;
                                gp[ecx] = flags.logic(gp[ecx] | gp[edx], 4);
                                this->store(0x18e4b2u, gp[eax], 4, gp[ecx]);
                                break;
                            }
                        }
                        gp[eax] = this->read(0x18e365u, gp[esp] + 0xecu, 4);
                        gp[ecx] = flags.increment(gp[ecx], 4, false);
                        flags.minus(gp[ecx], gp[eax], 4);
                        if (flags.sf == flags.of) break;
                    }
                }

                bool have_handle = matched_existing;
                if (!matched_existing) {
                    gp[esi] = this->read(0x18e371u, gp[ebp], 4);
                    flags.minus(gp[esi], gp[ebx], 4);
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x18e376u, gp[ebp] + 4u, 4)));
                    gp[ecx] = gp[ebx];
                    if (!flags.zf) {
                        gp[edx] = gp[edi];
                        this->call(0x18e381u, 0x18e386u, logic::kAllocDatumTarget,
                                   [&](auto &v) { invoke(v, logic::kAllocDatumTarget, 0x18e381u); });
                        flags.minus(gp[eax], gp[ebx], 4);
                        if (!flags.zf) {
                            gp[edx] = this->read(0x18e38au, gp[edi] + 0x44u, 4);
                            gp[ecx] = flags.logic(gp[eax] & 0xffffu, 4);
                            gp[ecx] = gp[ecx] + gp[ecx] * 2u;
                            gp[ecx] = gp[edx] + gp[ecx] * 8u;
                            this->store(0x18e39bu, gp[ecx] + 0xcu, 4, gp[esi]);
                            this->store(0x18e39eu, gp[ecx] + 2u, 1, 3u);
                            gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
                            this->store(0x18e3a4u, gp[ecx] + 4u, 2, gp[edx] & 0xffffu);
                            const auto fl5 = flags.logic(this->read(0x18e3a8u, gp[ecx] + 5u, 1) | 1u, 1);
                            this->store(0x18e3a8u, gp[ecx] + 5u, 1, fl5);
                            this->store(0x18e3acu, gp[ecx] + 6u, 2, gp[ebx] & 0xffffu);
                            this->store(0x18e3b0u, gp[ecx] + 3u, 1, gp[edx] & 0xffu);
                            this->store(0x18e3b3u, gp[ecx] + 0x10u, 4, gp[edx]);
                            this->store(0x18e3b6u, gp[ecx] + 0x14u, 1, 0xffu);
                            this->store(0x18e3bau, gp[ecx] + 0x16u, 2, gp[ebx] & 0xffffu);
                        }
                        flags.minus(gp[eax], gp[ebx], 4);
                        gp[ecx] = gp[eax];
                        if (!flags.zf) {
                            gp[edx] = this->read(0x18e3c4u, gp[edi] + 0x44u, 4);
                            gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
                            gp[eax] = gp[eax] + gp[eax] * 2u;
                            const auto fl4 = flags.logic(this->read(0x18e3cfu, gp[edx] + gp[eax] * 8u + 4u, 1) | 1u, 1);
                            this->store(0x18e3cfu, gp[edx] + gp[eax] * 8u + 4u, 1, fl4);
                            gp[eax] = gp[edx] + gp[eax] * 8u;
                            this->store(0x18e3d7u, gp[eax] + 8u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                        }
                        xmm[4] = _mm_set_ss(as_f32(this->read(0x18e3dcu, logic::globals::kMinDb, 4)));
                    }
                    flags.minus(gp[ecx], gp[ebx], 4);
                    gp[esi] = gp[ecx];
                    if (!flags.zf) {
                        have_handle = true;
                        gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4);
                        gp[eax] = gp[ecx] + gp[ecx] * 2u;
                        gp[ecx] = this->read(0x18e3f7u, gp[edi] + 0x44u, 4);
                        this->store(0x18e3fau, gp[ecx] + gp[eax] * 8u + 0x10u, 4, 0xc2800000u);
                        xmm[4] = _mm_set_ss(as_f32(this->read(0x18e402u, logic::globals::kMinDb, 4)));
                    }
                }

                if (have_handle) {
                    if (outcome == Outcome::invalid_cluster_no_sounds) {
                        outcome = matched_existing ? Outcome::existing_loop_blended_and_decayed
                                                   : Outcome::override_env_added_and_allocated;
                    }
                    gp[eax] = this->read(0x18e40au, gp[edi] + 0x44u, 4);
                    gp[esi] = flags.logic(gp[esi] & 0xffffu, 4);
                    gp[edx] = gp[esi] + gp[esi] * 2u;
                    gp[ecx] = this->read(0x18e416u, gp[eax] + gp[edx] * 8u + 0x10u, 4);
                    gp[eax] = gp[eax] + gp[edx] * 8u;
                    this->store(0x18e41du, gp[esp] + 0x10u, 4, gp[ecx]);
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x18e421u, gp[esp] + 0x10u, 4)));
                    flags.scalar_compare(xmm[4], xmm[0], false);
                    if (!flags.cf && !flags.zf) {
                        gp[ecx] = 0xc2800000u;
                    } else {
                        flags.scalar_compare(xmm[0], xmm[2], false);
                        if (!flags.cf && !flags.zf) {
                            gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                        }
                    }
                    this->store(0x18e4c0u, gp[esp] + 0x10u, 4, gp[ecx]);
                    fp.push(ext_f32(this->read(0x18e4c4u, gp[esp] + 0x10u, 4)));
                    fp.status &= ~0x200u;
                    fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x18e4c8u, logic::globals::kInvTwenty, 4)));
                    gp[ecx] = this->read(0x18e4ceu, gp[ebp] + 0xcu, 4);
                    this->store(0x18e4d1u, gp[esp] + 0x20u, 4, gp[ecx]);
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x18e4d5u, gp[esp] + 0x20u, 4)));
                    flags.scalar_compare(xmm[4], xmm[0], false);
                    fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x18e4deu, logic::globals::kLn10, 4)));
                    fp.push(x87::fldl2e());
                    fp.status &= ~0x200u;
                    eval_exp2_steps();
                    this->store(0x18e4fau, gp[esp] + 0x10u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
                    fp.pop();

                    if (!flags.cf && !flags.zf) {
                        gp[ecx] = 0xc2800000u;
                    } else {
                        flags.scalar_compare(xmm[0], xmm[2], false);
                        if (!flags.cf && !flags.zf) {
                            gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                        }
                    }
                    this->store(0x18e50eu, gp[esp] + 0x20u, 4, gp[ecx]);
                    fp.push(ext_f32(this->read(0x18e512u, gp[esp] + 0x20u, 4)));
                    fp.status &= ~0x200u;
                    fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x18e516u, logic::globals::kInvTwenty, 4)));
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x18e51cu, gp[ebp] + 8u, 4)));
                    xmm[0] = _mm_sub_ss(xmm[2], xmm[1]);
                    fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x18e528u, logic::globals::kLn10, 4)));
                    fp.push(x87::fldl2e());
                    fp.status &= ~0x200u;
                    eval_exp2_steps();
                    fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x18e544u, gp[esp] + 0x10u, 4)));
                    this->store(0x18e548u, gp[esp] + 0x20u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
                    fp.pop();

                    xmm[3] = _mm_set_ss(as_f32(this->read(0x18e54cu, gp[esp] + 0x20u, 4)));
                    flags.scalar_compare(xmm[0], xmm[3], false);
                    if (flags.cf || flags.zf) {
                        flags.scalar_compare(xmm[3], xmm[1], false);
                        xmm[0] = xmm[1];
                        if (flags.cf || flags.zf) xmm[0] = xmm[3];
                    }
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x18e562u, gp[esp] + 0x10u, 4)));
                    xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
                    flags.scalar_compare(xmm[2], xmm[1], false);
                    if (!flags.cf && !flags.zf) {
                        this->store(0x18e571u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                    } else {
                        flags.scalar_compare(xmm[1], xmm[5], false);
                        this->store(0x18e57cu, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
                        if (flags.cf || flags.zf) {
                            this->store(0x18e584u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                        }
                    }
                    flags.scalar_compare(xmm[1], xmm[2], false);
                    if (flags.cf || flags.zf) {
                        xmm[0] = xmm[4];
                    } else {
                        eval_20_log10(0x18e58fu, gp[esp] + 0x14u, 0x18e599u, 0x18e59fu, gp[esp] + 0x10u, 0x18e5a3u);
                        if (!flags.cf && !flags.zf) {
                            xmm[0] = xmm[4];
                        } else {
                            xmm[0] = _mm_set_ss(as_f32(this->read(0x18e5afu, gp[esp] + 0x10u, 4)));
                            flags.scalar_compare(xmm[0], xmm[2], false);
                            if (!flags.cf && !flags.zf) xmm[0] = xmm[2];
                        }
                    }
                    flags.scalar_compare(xmm[4], xmm[0], false);
                    this->store(0x18e5c5u, gp[esp] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    if (!flags.cf && !flags.zf) {
                        gp[ecx] = 0xc2800000u;
                    } else {
                        flags.scalar_compare(xmm[0], xmm[2], false);
                        if (!flags.cf && !flags.zf) {
                            gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
                        } else {
                            gp[ecx] = this->read(0x18e5ddu, gp[esp] + 0x24u, 4);
                        }
                    }
                    this->store(0x18e5e1u, gp[eax] + 0x10u, 4, gp[ecx]);

                    set_low_byte(gp[ecx], this->read(0x18e5e4u, gp[ebp] + 0x1cu, 1));
                    const auto fl5 = flags.logic(this->read(0x18e5e7u, gp[eax] + 5u, 1) | 2u, 1);
                    this->store(0x18e5e7u, gp[eax] + 5u, 1, fl5);
                    flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                    if (flags.zf) {
                        const auto fl4 = flags.logic(this->read(0x18e5efu, gp[eax] + 4u, 1) | 0x80u, 1);
                        this->store(0x18e5efu, gp[eax] + 4u, 1, fl4);
                    } else {
                        const auto fl4 = flags.logic(this->read(0x18e5f5u, gp[eax] + 4u, 1) & 0x7fu, 1);
                        this->store(0x18e5f5u, gp[eax] + 4u, 1, fl4);
                    }
                    set_low_byte(gp[ecx], this->read(0x18e5f9u, gp[ebp] + 0x1du, 1));
                    flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
                    if (!flags.zf) {
                        const auto fl4 = flags.logic(this->read(0x18e600u, gp[eax] + 4u, 1) | 0x10u, 1);
                        this->store(0x18e600u, gp[eax] + 4u, 1, fl4);
                    } else {
                        const auto fl4 = flags.logic(this->read(0x18e606u, gp[eax] + 4u, 1) & 0xefu, 1);
                        this->store(0x18e606u, gp[eax] + 4u, 1, fl4);
                    }

                    set_low_byte(gp[ecx], this->read(0x18e60au, logic::globals::kDefaultListenerIndex, 1));
                    gp[edx] = (gp[edx] & 0xffff0000u) | (this->read(0x18e610u, gp[ebp] + 0x14u, 2) & 0xffffu);
                    xmm[3] = _mm_set_ss(as_f32(this->read(0x18e614u, gp[ebp] + 8u, 4)));
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x18e619u, gp[ebp] + 4u, 4)));
                    this->store(0x18e61eu, gp[eax] + 0x15u, 1, gp[ecx] & 0xffu);
                    this->store(0x18e621u, gp[eax] + 0x16u, 2, gp[edx] & 0xffffu);
                    xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x18e625u, gp[eax] + 8u, 4))));
                    xmm[1] = _mm_sub_ss(xmm[2], xmm[3]);
                    flags.scalar_compare(xmm[1], xmm[0], false);
                    if (!flags.cf && !flags.zf) {
                        xmm[0] = xmm[1];
                    } else {
                        flags.scalar_compare(xmm[0], xmm[3], false);
                        if (!flags.cf && !flags.zf) xmm[0] = xmm[3];
                    }
                    xmm[0] = _mm_add_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x18e643u, gp[eax] + 8u, 4))));
                    set_low_byte(gp[ecx], this->read(0x18e648u, gp[ebp] + 0x18u, 1));
                    this->store(0x18e64bu, gp[eax] + 8u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    this->store(0x18e650u, gp[eax] + 0x14u, 1, gp[ecx] & 0xffu);
                    xmm[4] = _mm_set_ss(as_f32(this->read(0x18e653u, logic::globals::kMinDb, 4)));
                }

                gp[eax] = this->read(0x18e65bu, gp[esp] + 0x18u, 4);
                gp[ebp] = flags.plus(gp[ebp], 0x20u, 4);
                gp[eax] = flags.increment(gp[eax], 4, true);
                this->store(0x18e663u, gp[esp] + 0x18u, 4, gp[eax]);
                if (flags.zf) break;
            }
        }

        // Decay unmatched background loops
        gp[ebp] = gp[ebx];
        gp[ebx] = this->read(0x18e66fu, logic::globals::kBspStatePtr, 4);
        for (;;) {
            gp[eax] = gp[ebp] + 1u;
            flags.logic(gp[eax] & gp[eax], 4);
            if (flags.sf != flags.of) break;
            gp[esi] = this->read(0x18e67cu, gp[edi] + 0x38u, 4);
            flags.minus(gp[eax], gp[esi], 4);
            if (flags.sf == flags.of) break;
            gp[edx] = this->read(0x18e683u, gp[edi] + 0x48u, 4);

            bool found_bit = false;
            for (;;) {
                gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
                gp[ebp] = 1u;
                gp[ebp] = flags.shift(gp[ebp], gp[ecx] & 0xffu, 4);
                gp[ecx] = flags.right(gp[eax], 5u, 4, true);
                flags.logic(this->read(0x18e697u, gp[edx] + gp[ecx] * 4u, 4) & gp[ebp], 4);
                if (!flags.zf) {
                    found_bit = true;
                    break;
                }
                gp[eax] = flags.increment(gp[eax], 4, false);
                flags.minus(gp[eax], gp[esi], 4);
                if (flags.sf == flags.of) break;
            }
            if (!found_bit) break;
            flags.minus(gp[eax], 0xffffffffu, 4);
            if (flags.zf) break;

            gp[ecx] = this->read(0x18e773u, gp[edi] + 0x24u, 4);
            gp[esi] = this->read(0x18e776u, gp[edi] + 0x44u, 4);
            gp[ecx] = flags.product(gp[ecx], gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], gp[esi], 4);
            gp[esi] = sign_ext16(this->read(0x18e77eu, gp[ecx], 2));
            gp[esi] = flags.shift(gp[esi], 0x10u, 4);
            gp[esi] = flags.logic(gp[esi] | gp[eax], 4);
            gp[ebp] = gp[eax];
            set_low_byte(gp[eax], this->read(0x18e788u, gp[ecx] + 3u, 1));
            flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
            if (!flags.zf) continue;
            gp[eax] = sign_ext8(this->read(0x18e793u, gp[ecx] + 0x14u, 1));
            flags.minus(gp[eax], 0xffffffffu, 4);
            if (flags.zf) continue;
            gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
            gp[edx] = (gp[edx] & 0xffff0000u) | (this->read(0x18e7a2u, gp[ecx] + 4u, 2) & 0xffffu);
            gp[edx] = flags.right(gp[edx], 9u, 4, false);
            flags.logic((gp[edx] & 0xffu) & 1u, 1);
            if (!flags.zf) continue;

            gp[edx] = this->read(0x18e7b2u, gp[ebx] + 0xd8u, 4);
            gp[eax] = flags.product(gp[eax], 0x64u);
            fp.push(ext_f32(this->read(0x18e7bbu, gp[eax] + gp[edx] + 0x58u, 4)));
            fp.status &= ~0x200u;
            fp.st(0) = std::fabs(fp.st(0));
            fp.status &= ~0x200u;
            xmm[0] = _mm_set_ss(as_f32(this->read(0x18e7c1u, logic::globals::kTwo, 4)));
            gp[eax] = flags.plus(gp[eax], gp[edx], 4);
            fp.push(ext_f32(this->read(0x18e7cbu, logic::globals::kSmallEps, 4)));
            fp.status &= ~0x200u;
            this->fcomip_pop(fp.st(1));
            fp.status &= ~0x200u;
            fp.pop();
            if (flags.cf || flags.zf) {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x18e7d7u, gp[eax] + 0x58u, 4)));
            }
            gp[eax] = this->read(0x18e7dcu, gp[ecx] + 0x10u, 4);
            xmm[3] = _mm_set_ss(as_f32(this->read(0x18e7dfu, gp[esp] + 0x508u, 4)));
            xmm[3] = _mm_div_ss(xmm[3], xmm[0]);
            this->store(0x18e7ecu, gp[esp] + 0x24u, 4, gp[eax]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x18e7f0u, gp[esp] + 0x24u, 4)));
            flags.scalar_compare(xmm[4], xmm[0], false);
            if (!flags.cf && !flags.zf) {
                gp[eax] = 0xc2800000u;
            } else {
                flags.scalar_compare(xmm[0], xmm[2], false);
                if (!flags.cf && !flags.zf) {
                    gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                }
            }
            this->store(0x18e809u, gp[esp] + 0x24u, 4, gp[eax]);
            fp.push(ext_f32(this->read(0x18e80du, gp[esp] + 0x24u, 4)));
            fp.status &= ~0x200u;
            fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x18e811u, logic::globals::kInvTwenty, 4)));
            xmm[0] = xmm[2];
            xmm[1] = _mm_sub_ss(xmm[2], xmm[3]);
            fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x18e821u, logic::globals::kLn10, 4)));
            fp.push(x87::fldl2e());
            fp.status &= ~0x200u;
            eval_exp2_steps();
            this->store(0x18e83du, gp[esp] + 0x14u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();

            xmm[4] = _mm_set_ss(as_f32(this->read(0x18e841u, gp[esp] + 0x14u, 4)));
            xmm[0] = _mm_sub_ss(xmm[0], xmm[4]);
            flags.scalar_compare(xmm[1], xmm[0], false);
            if (!flags.cf && !flags.zf) {
                xmm[0] = xmm[1];
            } else {
                flags.scalar_compare(xmm[0], xmm[3], false);
                if (!flags.cf && !flags.zf) xmm[0] = xmm[3];
            }
            xmm[0] = _mm_add_ss(xmm[0], xmm[4]);
            xmm[4] = xmm[0];
            xmm[0] = _mm_sub_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x18e867u, gp[ecx] + 8u, 4))));
            flags.scalar_compare(xmm[1], xmm[0], false);
            this->store(0x18e86fu, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
            if (!flags.cf && !flags.zf) {
                xmm[0] = xmm[1];
            } else {
                flags.scalar_compare(xmm[0], xmm[3], false);
                if (!flags.cf && !flags.zf) xmm[0] = xmm[3];
            }
            fp.push(ext_f32(this->read(0x18e884u, gp[esp] + 0x14u, 4)));
            fp.status &= ~0x200u;
            xmm[1] = _mm_set_ss(as_f32(this->read(0x18e888u, gp[ecx] + 8u, 4)));
            fp.st(0) = std::fabs(fp.st(0));
            fp.status &= ~0x200u;
            xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
            fp.push(ext_f32(this->read(0x18e893u, logic::globals::kSmallEps, 4)));
            fp.status &= ~0x200u;
            this->fcomip_pop(fp.st(1));
            fp.status &= ~0x200u;
            fp.pop();
            this->store(0x18e89du, gp[ecx] + 8u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            if (!flags.cf && !flags.zf) {
                outcome = Outcome::stale_loop_marked_stopped;
                gp[ecx] = this->read(0x18e8a4u, gp[edi] + 0x44u, 4);
                gp[esi] = flags.logic(gp[esi] & 0xffffu, 4);
                gp[eax] = gp[esi] + gp[esi] * 2u;
                const auto fl4 = flags.logic(this->read(0x18e8b0u, gp[ecx] + gp[eax] * 8u + 4u, 1) | 2u, 1);
                this->store(0x18e8b0u, gp[ecx] + gp[eax] * 8u + 4u, 1, fl4);
                xmm[4] = _mm_set_ss(as_f32(this->read(0x18e8b5u, logic::globals::kMinDb, 4)));
                gp[eax] = gp[ecx] + gp[eax] * 8u + 4u;
            } else {
                if (outcome == Outcome::invalid_cluster_no_sounds) {
                    outcome = Outcome::existing_loop_blended_and_decayed;
                }
                flags.scalar_compare(xmm[2], xmm[4], false);
                if (!flags.cf && !flags.zf) {
                    this->store(0x18e8cbu, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                } else {
                    flags.scalar_compare(xmm[4], xmm[5], false);
                    this->store(0x18e8d6u, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
                    if (flags.cf || flags.zf) {
                        this->store(0x18e8deu, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
                    }
                }
                flags.scalar_compare(xmm[4], xmm[2], false);
                xmm[1] = _mm_set_ss(as_f32(this->read(0x18e8e7u, logic::globals::kMinDb, 4)));
                if (flags.cf || flags.zf) {
                    xmm[0] = xmm[1];
                } else {
                    eval_20_log10(0x18e8f1u, gp[esp] + 0x10u, 0x18e8fbu, 0x18e901u, gp[esp] + 0x18u, 0x18e905u);
                    if (!flags.cf && !flags.zf) {
                        xmm[0] = xmm[1];
                    } else {
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x18e911u, gp[esp] + 0x18u, 4)));
                        flags.scalar_compare(xmm[0], xmm[2], false);
                        if (!flags.cf && !flags.zf) xmm[0] = xmm[2];
                    }
                }
                flags.scalar_compare(xmm[1], xmm[0], false);
                this->store(0x18e927u, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                if (!flags.cf && !flags.zf) {
                    gp[eax] = 0xc2800000u;
                    this->store(0x18e934u, gp[ecx] + 0x10u, 4, gp[eax]);
                } else {
                    flags.scalar_compare(xmm[0], xmm[2], false);
                    if (!flags.cf && !flags.zf) {
                        gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                        this->store(0x18e94bu, gp[ecx] + 0x10u, 4, gp[eax]);
                    } else {
                        gp[eax] = this->read(0x18e95bu, gp[esp] + 0x20u, 4);
                        this->store(0x18e95fu, gp[ecx] + 0x10u, 4, gp[eax]);
                    }
                }
                xmm[4] = _mm_set_ss(as_f32(this->read(0x18e962u, logic::globals::kMinDb, 4)));
            }
        }

        // Update cluster ambient loop slot for listener
        gp[eax] = this->read(0x18e6a5u, gp[esp] + 0x28u, 4);
        gp[ebp] = flags.logic(gp[ebp] | 0xffffffffu, 4);
        flags.minus(gp[eax], 0xffffffffu, 4);
        if (!flags.zf) {
            gp[edx] = this->read(0x18e6b1u, gp[esp] + 0x4f4u, 4);
            gp[eax] = flags.product(gp[eax], 0x64u);
            gp[ecx] = this->read(0x18e6bbu, gp[edx] + 0xd8u, 4);
            gp[ebp] = this->read(0x18e6c1u, gp[ecx] + gp[eax] + 0x2cu, 4);
        }

        gp[esi] = this->read(0x18e6c5u, gp[esp] + 0x4f8u, 4);
        gp[ebx] = this->read(0x18e6ccu, logic::globals::kEnvHistoryPtr, 4);
        gp[eax] = this->read(0x18e6d2u, gp[ebx] + gp[esi] * 8u, 4);
        flags.minus(gp[eax], 0xffffffffu, 4);
        bool keep_existing_ambient = false;
        if (!flags.zf) {
            gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
            gp[edx] = gp[eax] + gp[eax] * 2u;
            gp[eax] = this->read(0x18e6e2u, gp[edi] + 0x44u, 4);
            gp[ecx] = this->read(0x18e6e5u, gp[eax] + gp[edx] * 8u + 0xcu, 4);
            flags.minus(gp[ecx], gp[ebp], 4);
            gp[eax] = gp[eax] + gp[edx] * 8u;
            if (flags.zf) {
                keep_existing_ambient = true;
            } else {
                const auto fl4 = flags.logic(this->read(0x18e6f0u, gp[eax] + 4u, 1) | 2u, 1);
                this->store(0x18e6f0u, gp[eax] + 4u, 1, fl4);
                this->store(0x18e6f4u, gp[ebx] + gp[esi] * 8u, 4, 0xffffffffu);
            }
        }
        if (!keep_existing_ambient) {
            flags.minus(gp[ebp], 0xffffffffu, 4);
            if (!flags.zf) {
                outcome = Outcome::cluster_ambient_allocated;
                gp[edx] = gp[edi];
                this->call(0x18e702u, 0x18e707u, logic::kAllocDatumTarget,
                           [&](auto &v) { invoke(v, logic::kAllocDatumTarget, 0x18e702u); });
                flags.minus(gp[eax], 0xffffffffu, 4);
                if (!flags.zf) {
                    gp[ecx] = flags.logic(gp[eax] & 0xffffu, 4);
                    gp[esi] = gp[ecx] + gp[ecx] * 2u;
                    gp[ecx] = this->read(0x18e717u, gp[edi] + 0x44u, 4);
                    gp[esi] = flags.shift(gp[esi], 3u, 4);
                    gp[ecx] = flags.plus(gp[ecx], gp[esi], 4);
                    this->store(0x18e71fu, gp[ecx] + 0xcu, 4, gp[ebp]);
                    this->store(0x18e722u, gp[ecx] + 2u, 1, 3u);
                    gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
                    this->store(0x18e728u, gp[ecx] + 4u, 2, gp[edx] & 0xffffu);
                    const auto fl5 = flags.logic(this->read(0x18e72cu, gp[ecx] + 5u, 1) | 1u, 1);
                    this->store(0x18e72cu, gp[ecx] + 5u, 1, fl5);
                    gp[ebp] = flags.logic(gp[ebp] | 0xffffffffu, 4);
                    this->store(0x18e733u, gp[ecx] + 6u, 2, gp[ebp] & 0xffffu);
                    this->store(0x18e737u, gp[ecx] + 3u, 1, gp[edx] & 0xffu);
                    this->store(0x18e73au, gp[ecx] + 0x10u, 4, gp[edx]);
                    this->store(0x18e73du, gp[ecx] + 0x14u, 1, 0xffu);
                    this->store(0x18e741u, gp[ecx] + 0x16u, 2, gp[ebp] & 0xffffu);
                    gp[ecx] = this->read(0x18e745u, gp[edi] + 0x44u, 4);
                    gp[ecx] = flags.plus(gp[ecx], gp[esi], 4);
                    const auto fl4 = flags.logic(this->read(0x18e74au, gp[ecx] + 4u, 1) | 1u, 1);
                    this->store(0x18e74au, gp[ecx] + 4u, 1, fl4);
                    gp[esi] = this->read(0x18e74eu, gp[esp] + 0x4f8u, 4);
                    this->store(0x18e755u, gp[ecx] + 8u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
                }
                this->store(0x18e75au, gp[ebx] + gp[esi] * 8u, 4, gp[eax]);
            }
        }

        gp[edi] = this->pop(0x18e75du);
        gp[esi] = this->pop(0x18e75eu);
        gp[ebp] = this->pop(0x18e75fu);
        gp[ebx] = this->pop(0x18e760u);
        gp[esp] = flags.plus(gp[esp], 0x4e0u, 4);
        this->ret(0x18e767u, 24u);
        this->publish(0x18e767u);
        return outcome;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_update_background_sounds::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Invoke>
inline bool bridge(State &s, Reference reference, Invoke invoke) {
    return run_owner(
        s, 0x18dc70u, 0x18e767u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Invoke>{v, c, t, invoke}; });
}
} // namespace halo2::native_object_loop_audio_update_background_sounds_detail

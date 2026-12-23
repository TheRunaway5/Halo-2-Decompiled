#pragma once
// Boundary adapter for object loop audio portal arc projection (18D960).
// ABI: custom(eax=bsp, ecx=portal_idx, esi=listener, bl=flag, [esp+4]=point, [esp+8]=radius, [esp+c]=out_arc), RET 12.
#include "audio/native_tu15_object_loop_audio_project_portal_arc_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_project_portal_arc_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_project_portal_arc;
using Outcome = logic::object_loop_audio_project_portal_arc::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_PROJECT_PORTAL_ARC");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_PROJECT_PORTAL_ARC");
    return v;
}
enum Branch : unsigned {
    invalid_portal_or_beyond_radius,
    occluded_flag_zero,
    projected_direct_wrapped_low,
    projected_direct_wrapped_high,
    projected_direct_in_range,
    projected_attenuated,
    branch_count,
};
static_assert(unsigned(Outcome::projected_attenuated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio project portal arc"}; return v; }

inline std::uint32_t single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1" : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    throw std::runtime_error("Required x87 FSTP32 backend unavailable");
#endif
}

inline long double fpatan(long double y, long double x) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fpatan" : "=t"(result) : "0"(x), "u"(y) : "st(1)");
    return result;
#else
    throw std::runtime_error("Required x87 FPATAN backend unavailable");
#endif
}

template<class State, class Invoke>
struct Adapter : Port<State> {
    Invoke &invoke;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Invoke &inv)
        : Port<State>(s, c, t, {}), invoke(inv) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(std::bit_cast<float>(bits)); }

    Outcome write_fallback() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
        const bool flag_zero = flags.zf;
        xmm[0] = _mm_set_ss(as_f32(this->read(0x18dc0cu, logic::globals::kTwoPi, 4)));
        xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
        this->store(0x18dc17u, gp[ebp] + 4u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x18dc1cu, logic::globals::kOne, 4)));
        this->store(0x18dc24u, gp[ebp], 4, bits_f32(_mm_cvtss_f32(xmm[1])));
        if (flags.zf) {
            xmm[0] = xmm[1];
        }
        gp[edi] = this->pop(0x18dc2eu);
        this->store(0x18dc2fu, gp[ebp] + 8u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x18dc34u, gp[ebp] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
        gp[ebp] = this->pop(0x18dc39u);
        gp[esp] = flags.plus(gp[esp], 0x14u, 4);
        this->ret(0x18dc3du, 12u);
        this->publish(0x18dc3du);
        return flag_zero ? Outcome::occluded_flag_zero : Outcome::invalid_portal_or_beyond_radius;
    }

    void fcomip_pop(long double other) {
        this->s.flags = this->flags;
        this->s.compare_and_pop(other);
        this->flags = this->s.flags;
    }

    Outcome project_portal_arc() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[edx] = this->read(0x18d960u, gp[esp] + 4u, 4);
        gp[esp] = flags.minus(gp[esp], 0x14u, 4);
        flags.minus(gp[ecx], 0xffffffffu, 4);
        this->push(0x18d96au, gp[ebp]);
        gp[ebp] = this->read(0x18d96bu, gp[esp] + 0x24u, 4);
        this->push(0x18d96fu, gp[edi]);
        if (flags.zf) {
            return write_fallback();
        }

        gp[edi] = this->read(0x18d976u, gp[eax] + logic::kPortalTableOff, 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x18d979u, gp[edx], 4)));
        xmm[7] = _mm_set_ss(as_f32(this->read(0x18d97du, gp[edx] + 4u, 4)));
        gp[ecx] = gp[ecx] + gp[ecx] * 8u;
        xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x18d985u, gp[edi] + gp[ecx] * 4u + 8u, 4))));
        xmm[7] = _mm_sub_ss(xmm[7], _mm_set_ss(as_f32(this->read(0x18d98bu, gp[edi] + gp[ecx] * 4u + 0xcu, 4))));
        gp[edi] = gp[edi] + gp[ecx] * 4u;
        this->store(0x18d994u, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x18d99au, gp[edx] + 8u, 4)));
        xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x18d99fu, gp[edi] + 0x10u, 4))));
        gp[ecx] = gp[edi];
        this->store(0x18d9a6u, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->call(0x18d9acu, 0x18d9b1u, logic::kPortalDistanceTarget,
                   [&](auto &v) { invoke(v, logic::kPortalDistanceTarget, 0x18d9acu); });

        xmm[4] = _mm_set_ss(as_f32(this->read(0x18d9b1u, gp[esp] + 0x18u, 4)));
        xmm[5] = _mm_set_ss(as_f32(this->read(0x18d9b7u, gp[esp] + 0x10u, 4)));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x18d9bdu, gp[esi] + 0x14u, 4)));
        xmm[2] = _mm_set_ss(as_f32(this->read(0x18d9c2u, gp[esi] + 0x10u, 4)));
        xmm[3] = _mm_set_ss(as_f32(this->read(0x18d9c7u, gp[esi] + 0x20u, 4)));
        xmm[6] = _mm_set_ss(as_f32(this->read(0x18d9ccu, gp[esi] + 0x24u, 4)));
        xmm[2] = _mm_mul_ss(xmm[2], xmm[7]);
        xmm[1] = _mm_mul_ss(xmm[1], xmm[4]);
        xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x18d9ddu, gp[esi] + 0xcu, 4)));
        xmm[2] = _mm_mul_ss(xmm[2], xmm[5]);
        xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x18d9eau, gp[esi] + 0x18u, 4)));
        xmm[3] = _mm_mul_ss(xmm[3], xmm[4]);
        xmm[2] = _mm_mul_ss(xmm[2], xmm[5]);
        xmm[2] = _mm_add_ss(xmm[2], xmm[3]);
        xmm[3] = _mm_set_ss(as_f32(this->read(0x18d9fbu, gp[esi] + 0x1cu, 4)));
        xmm[3] = _mm_mul_ss(xmm[3], xmm[7]);
        xmm[2] = _mm_add_ss(xmm[2], xmm[3]);
        xmm[3] = _mm_set_ss(as_f32(this->read(0x18da08u, gp[esi] + 0x28u, 4)));
        xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x18da11u, gp[esi] + 0x2cu, 4)));
        xmm[3] = _mm_mul_ss(xmm[3], xmm[7]);
        xmm[5] = _mm_mul_ss(xmm[5], xmm[4]);
        xmm[3] = _mm_add_ss(xmm[3], xmm[6]);
        xmm[3] = _mm_add_ss(xmm[3], xmm[5]);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x18da26u, gp[esp] + 0x24u, 4)));
        flags.scalar_compare(xmm[5], xmm[0], false);
        this->store(0x18da2fu, gp[esp] + 8u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x18da35u, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
        this->store(0x18da3bu, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
        this->store(0x18da41u, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
        if (flags.cf || flags.zf) {
            return write_fallback();
        }

        flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
        if (!flags.zf) {
            xmm[1] = _mm_xor_ps(xmm[1], xmm[1]);
            xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
            xmm[0] = xmm[1];
            this->store(0x18da5bu, gp[esp] + 8u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        } else {
            xmm[4] = _mm_xor_ps(xmm[4], xmm[4]);
            xmm[6] = xmm[4];
            xmm[6] = _mm_sub_ss(xmm[6], xmm[1]);
            xmm[1] = xmm[4];
            xmm[1] = _mm_sub_ss(xmm[1], xmm[2]);
            xmm[4] = _mm_sub_ss(xmm[4], xmm[3]);
            this->store(0x18da78u, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
            this->store(0x18da7eu, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            this->store(0x18da84u, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
        }

        xmm[1] = _mm_set_ss(as_f32(this->read(0x18da8au, logic::globals::kEpsilon, 4)));
        flags.scalar_compare(xmm[5], xmm[1], false);
        if (flags.cf || flags.zf) {
            xmm[5] = xmm[1];
        }
        xmm[1] = _mm_set_ss(as_f32(this->read(0x18da9au, logic::globals::kNegOne, 4)));
        xmm[0] = _mm_div_ss(xmm[0], xmm[5]);
        flags.scalar_compare(xmm[1], xmm[0], false);
        this->store(0x18daa9u, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        if (!flags.cf && !flags.zf) {
            xmm[0] = xmm[1];
            this->store(0x18dab4u, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x18daecu, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        } else {
            xmm[2] = _mm_set_ss(as_f32(this->read(0x18dabcu, logic::globals::kOne, 4)));
            flags.scalar_compare(xmm[0], xmm[2], false);
            if (!flags.cf && !flags.zf) {
                xmm[0] = xmm[2];
                this->store(0x18daccu, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                this->store(0x18daecu, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            } else {
                flags.scalar_compare(xmm[1], xmm[0], false);
                if (!flags.cf && !flags.zf) {
                    this->store(0x18dad9u, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                } else {
                    flags.scalar_compare(xmm[0], xmm[2], false);
                    this->store(0x18dae4u, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                    if (flags.cf || flags.zf) {
                        this->store(0x18daecu, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                    }
                }
            }
        }

        fp.push(ext_f32(this->read(0x18daf2u, gp[esp] + 0x20u, 4)));
        fp.status &= ~0x200u;
        this->call(0x18daf6u, 0x18dafbu, logic::kAsinTarget,
                   [&](auto &v) { invoke(v, logic::kAsinTarget, 0x18daf6u); });
        flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
        this->store(0x18dafdu, gp[esp] + 0x24u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_f32(this->read(0x18db01u, gp[edi] + 0x14u, 4)));
        fp.status &= ~0x200u;
        fp.push(ext_f32(this->read(0x18db04u, gp[esp] + 8u, 4)));
        fp.status &= ~0x200u;
        fp.st(1) = fpatan(fp.st(1), fp.st(0));
        fp.pop();
        this->store(0x18db0au, gp[esp] + 8u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_f32(this->read(0x18db0eu, gp[esp] + 0x14u, 4)));
        fp.status &= ~0x200u;
        fp.push(ext_f32(this->read(0x18db12u, gp[esp] + 0x10u, 4)));
        fp.status &= ~0x200u;
        fp.st(1) = fpatan(fp.st(1), fp.st(0));
        fp.pop();
        this->store(0x18db18u, gp[esp] + 0xcu, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        bool attenuated = false;
        if (!flags.zf) {
            xmm[1] = _mm_set_ss(as_f32(this->read(0x18db1eu, gp[esp] + 0x24u, 4)));
        } else {
            attenuated = true;
            fp.push(ext_f32(this->read(0x18db26u, gp[esp] + 0x28u, 4)));
            fp.status &= ~0x200u;
            fp.st(0) = std::fabs(fp.st(0));
            fp.status &= ~0x200u;
            fp.st(0) = physics_step_detail::sub(ext_f32(this->read(0x18db2cu, logic::globals::kOne, 4)), fp.st(0));
            this->store(0x18db32u, gp[esp] + 0x20u, 4, single_spill(fp.st(0), fp.status));
            fp.push(ext_f32(this->read(0x18db36u, logic::globals::kZero, 4)));
            fp.status &= ~0x200u;
            this->fcomip_pop(fp.st(1));
            fp.status &= ~0x200u;
            fp.pop();
            if (!flags.cf && !flags.zf) {
                xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
            } else {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x18db47u, gp[esp] + 0x20u, 4)));
                xmm[1] = _mm_set_ss(as_f32(this->read(0x18db4du, logic::globals::kOne, 4)));
                flags.scalar_compare(xmm[0], xmm[1], false);
                if (!flags.cf && !flags.zf) {
                    xmm[0] = xmm[1];
                }
            }
            xmm[1] = _mm_set_ss(as_f32(this->read(0x18db5du, gp[esp] + 8u, 4)));
            xmm[2] = _mm_set_ss(as_f32(this->read(0x18db63u, gp[esp] + 0x24u, 4)));
            flags.scalar_compare(xmm[1], xmm[2], false);
            if (flags.cf || flags.zf) {
                xmm[1] = xmm[2];
            }
            xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        }

        xmm[2] = _mm_set_ss(as_f32(this->read(0x18db75u, gp[esp] + 0xcu, 4)));
        xmm[0] = xmm[2];
        xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);
        xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x18db86u, logic::globals::kNegPi, 4)));
        flags.scalar_compare(xmm[2], xmm[0], false);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x18db91u, logic::globals::kTwoPi, 4)));
        this->store(0x18db99u, gp[ebp], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x18db9eu, gp[ebp] + 4u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));

        Outcome outcome = attenuated ? Outcome::projected_attenuated : Outcome::projected_direct_in_range;
        if (!flags.cf && !flags.zf) {
            xmm[0] = _mm_add_ss(xmm[0], xmm[2]);
            xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
            this->store(0x18dbbcu, gp[ebp], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x18dbc1u, gp[ebp] + 4u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            if (!attenuated) outcome = Outcome::projected_direct_wrapped_low;
        } else {
            flags.scalar_compare(xmm[1], xmm[2], false);
            if (!flags.cf && !flags.zf) {
                xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
                xmm[1] = _mm_sub_ss(xmm[1], xmm[2]);
                this->store(0x18dbbcu, gp[ebp], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
                this->store(0x18dbc1u, gp[ebp] + 4u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                if (!attenuated) outcome = Outcome::projected_direct_wrapped_high;
            }
        }

        flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
        fp.push(ext_f32(this->read(0x18dbc8u, gp[esp] + 0x28u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        if (!flags.zf) {
            fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x18dbd0u, logic::globals::kOne, 4)));
        } else {
            fp.st(0) = physics_step_detail::sub(ext_f32(this->read(0x18dbd8u, logic::globals::kOne, 4)), fp.st(0));
        }
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x18dbdeu, logic::globals::kHalf, 4)));
        gp[edi] = this->pop(0x18dbe4u);
        this->store(0x18dbe5u, gp[ebp] + 0xcu, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_f32(this->read(0x18dbe8u, gp[esp] + 0x14u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x18dbf0u, gp[ebp] + 0xcu, 4)));
        this->store(0x18dbf3u, gp[ebp] + 0xcu, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_f32(this->read(0x18dbf6u, logic::globals::kOne, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), fp.st(1));
        this->store(0x18dbfeu, gp[ebp] + 8u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();
        gp[ebp] = this->pop(0x18dc01u);
        fp.status &= ~0x200u;
        fp.pop();
        gp[esp] = flags.plus(gp[esp], 0x14u, 4);
        this->ret(0x18dc07u, 12u);
        this->publish(0x18dc07u);
        return outcome;
    }

    void run() {
        const auto outcome = logic::object_loop_audio_project_portal_arc::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Invoke>
inline bool bridge(State &s, Reference reference, Invoke invoke) {
    return run_owner(
        s, 0x18d960u, 0x18dc07u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Invoke>{v, c, t, invoke}; });
}
} // namespace halo2::native_object_loop_audio_project_portal_arc_detail

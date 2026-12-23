#pragma once
// Boundary adapter for portal plane side classification, 176720
// (native_tu15_light_portal_classify_plane_side_systems.hpp).
// ABI: custom register call (EAX=context, ESI=portal_rec, EBX=mode, EDI=out_hit), RET 0.
// HALO2_REFERENCE_LIGHT_PORTAL_CLASSIFY_PLANE_SIDE=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_CLASSIFY_PLANE_SIDE=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_classify_plane_side_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_light_portal_classify_plane_side_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_classify_plane_side;
using Outcome = logic::light_portal_classify_plane_side::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_CLASSIFY_PLANE_SIDE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_CLASSIFY_PLANE_SIDE");
    return v;
}
enum Branch : unsigned {
    far_nonpositive_mode,
    far_low_mode,
    far_negative_side,
    far_nonnegative_side,
    near_hit,
    near_miss_nonpositive_mode,
    near_miss_positive_mode,
    branch_count,
};
static_assert(unsigned(Outcome::near_miss_positive_mode) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal classify plane side"}; return v; }

inline std::uint32_t single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

template<class State, class NearTestFn>
struct Adapter : Port<State> {
    NearTestFn &near_test_fn;
    std::uint32_t ret_pc = 0x17679fu;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, NearTestFn &nf)
        : Port<State>(s, c, t, {}), near_test_fn(nf) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(as_f32(bits)); }

    bool evaluate_plane_distance_is_far() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;

        this->push(0x176720u, gp[ecx]);
        gp[edx] = this->read(0x176721u, gp[eax] + 4u, 4);
        gp[ecx] = this->read(0x176724u, gp[esi] + 4u, 4);
        this->push(0x176727u, gp[ebp]);
        gp[ebp] = this->read(0x176728u, gp[edx] + 0xcu, 4);
        gp[edx] = this->read(0x17672bu, gp[eax] + 8u, 4);
        fp.push(ext_f32(this->read(0x17672eu, gp[edx] + 0x68u, 4)));
        fp.status &= ~0x200u;
        gp[edx] = flags.plus(gp[edx], 0x60u, 4);
        gp[ecx] = flags.shift(gp[ecx], 4u, 4);
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x176737u, 8u + gp[ecx] + gp[ebp], 4)));
        gp[ecx] = flags.plus(gp[ecx], gp[ebp], 4);
        fp.push(ext_f32(this->read(0x17673du, gp[edx] + 4u, 4)));
        fp.status &= ~0x200u;
        gp[ebp] = this->pop(0x176740u);
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x176741u, gp[ecx] + 4u, 4)));
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.push(ext_f32(this->read(0x176746u, gp[ecx], 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x176748u, gp[edx], 4)));
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x17674cu, gp[ecx] + 0xcu, 4)));
        this->store(0x17674fu, gp[esp], 4, single_spill(fp.st(0), fp.status));
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        const std::uint64_t eps_bits = this->read64(0x176754u, logic::globals::kPlaneEpsilonDouble);
        fp.push(static_cast<long double>(std::bit_cast<double>(eps_bits)));
        fp.status &= ~0x200u;
        std::swap(fp.st(0), fp.st(1));
        fp.status &= ~0x200u;
        this->s.flags = flags;
        this->s.compare_and_pop(fp.st(1));
        flags = this->s.flags;
        fp.status &= ~0x200u;
        fp.pop();
        return !flags.cf && !flags.zf;
    }

    void clear_hit_flag() {
        this->flags.logic(this->gp[ebx], 4);
        this->store(0x176764u, this->gp[edi], 1, 0u);
    }

    bool mode_is_positive() const {
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    bool mode_is_below_3() {
        this->flags.minus(this->gp[ebx], 3u, 4);
        return this->flags.sf != this->flags.of;
    }

    bool spilled_distance_is_negative() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        const float d = as_f32(this->read(0x176775u, this->gp[esp], 4));
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(d), false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool invoke_near_plane_test() {
        this->push(0x176789u, this->gp[esi]);
        this->call(0x17678au, 0x17678fu, logic::kNearPlaneCheckTarget, near_test_fn);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        this->store(0x176791u, this->gp[edi], 1, this->gp[eax] & 0xffu);
        return !this->flags.zf;
    }

    bool mode_is_positive_after_miss() {
        this->flags.logic(this->gp[ebx], 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    void return_code_0() {
        this->gp[eax] = this->flags.logic(0u, 4);
        this->gp[ecx] = this->pop(0x17676bu);
        ret_pc = 0x17676cu;
    }

    void return_code_1() {
        this->gp[eax] = 1u;
        this->gp[ecx] = this->pop(0x176780u);
        ret_pc = 0x176781u;
    }

    void return_code_2() {
        this->gp[eax] = 2u;
        this->gp[ecx] = this->pop(0x176787u);
        ret_pc = 0x176788u;
    }

    void return_code_3() {
        this->gp[eax] = 3u;
        this->gp[ecx] = this->pop(0x17679eu);
        ret_pc = 0x17679fu;
    }

    void run() {
        const auto outcome = logic::light_portal_classify_plane_side::classify(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 0u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference, class NearTestFn>
inline bool bridge(State &s, Reference &&reference, NearTestFn &&near_test_fn) {
    return run_owner(
        s, 0x176720u, 0x17679fu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<NearTestFn>>{v, c, t, near_test_fn};
        });
}
} // namespace halo2::native_light_portal_classify_plane_side_detail

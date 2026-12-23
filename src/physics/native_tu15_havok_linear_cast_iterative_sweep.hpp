#pragma once
// Boundary adapter for Havok iterative linear cast sweep, 308CA0
// (native_tu15_havok_linear_cast_iterative_sweep_systems.hpp).
// ABI: __thiscall(this=ECX, bodyA=[ESP+4], bodyB=[ESP+8], input=[ESP+C], collector=[ESP+10], startCollector=[ESP+14]), RET 0x14.
// HALO2_REFERENCE_HAVOK_LINEAR_CAST_ITERATIVE_SWEEP=1 restores the translated body.
// HALO2_VERIFY_HAVOK_LINEAR_CAST_ITERATIVE_SWEEP=1 records the native run and
// replays the unmodified translated body against it.
#include "physics/native_tu15_havok_linear_cast_iterative_sweep_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_havok_linear_cast_iterative_sweep_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_linear_cast_iterative_sweep;
using Outcome = logic::havok_linear_cast_iterative_sweep::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_HAVOK_LINEAR_CAST_ITERATIVE_SWEEP");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_HAVOK_LINEAR_CAST_ITERATIVE_SWEEP");
    return v;
}
enum Branch : unsigned {
    initial_miss,
    non_approaching,
    projected_miss,
    direct_fraction_miss,
    direct_fraction_hit,
    zero_distance_hit,
    iterative_abort,
    iterative_hit,
    branch_count,
};
static_assert(unsigned(Outcome::iterative_hit) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok linearCast iterative sweep"}; return v; }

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

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(as_f32(bits)); }
    static void set_low_word(std::uint32_t &reg, std::uint32_t value) {
        reg = (reg & 0xffff0000u) | (value & 0xffffu);
    }

    void install_seh_and_initial_query() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        this->push(0x308ca0u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        this->push(0x308ca6u, 0xffffffffu);
        this->push(0x308ca8u, logic::globals::kSehHandler);
        gp[eax] = this->read(0x308cadu, this->s.fs_base, 4);
        this->push(0x308cb3u, gp[eax]);
        this->store(0x308cb4u, this->s.fs_base, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameAllocBytes, 4);
        this->push(0x308cc1u, gp[ebx]);
        this->push(0x308cc2u, gp[esi]);
        this->push(0x308cc3u, gp[edi]);

        gp[ebx] = gp[ecx];
        this->store(0x308cc6u, gp[esp] + 0x30u, 4, logic::globals::kCollectorVtable);
        this->store(0x308cceu, gp[esp] + 0x38u, 1, 0u);
        this->store(0x308cd3u, gp[esp] + 0x4cu, 4, logic::kFloatMaxBits);
        this->store(0x308cdbu, gp[esp] + 0x34u, 4, logic::kFloatMaxBits);

        gp[edi] = this->read(0x308ce3u, gp[ebp] + 0x10u, 4);
        gp[esi] = this->read(0x308ce6u, gp[ebp] + 8u, 4);
        gp[eax] = gp[edi];
        gp[ecx] = this->read(0x308cebu, gp[eax], 4);
        gp[edx] = this->read(0x308cedu, gp[eax] + 4u, 4);
        this->store(0x308cf0u, gp[esp] + 0x20u, 4, gp[ecx]);
        gp[ecx] = this->read(0x308cf4u, gp[eax] + 8u, 4);
        this->store(0x308cf7u, gp[esp] + 0x28u, 4, gp[ecx]);
        fp.push(ext_f32(this->read(0x308cfbu, gp[esp] + 0x28u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x308cffu, gp[edi] + 0x24u, 4)));
        this->store(0x308d02u, gp[esp] + 0x24u, 4, gp[edx]);
        gp[edx] = this->read(0x308d06u, gp[eax] + 0xcu, 4);
        gp[eax] = this->read(0x308d09u, gp[ebx], 4);
        gp[ecx] = gp[esp] + 0x30u;
        this->store(0x308d0fu, gp[esp] + 0x28u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        this->push(0x308d13u, gp[ecx]);
        gp[ecx] = this->read(0x308d14u, gp[ebp] + 0xcu, 4);
        this->store(0x308d17u, gp[esp] + 0x30u, 4, gp[edx]);
        gp[edx] = gp[esp] + 0x24u;
        this->push(0x308d1fu, gp[edx]);
        this->push(0x308d20u, gp[ecx]);
        this->push(0x308d21u, gp[esi]);
        gp[ecx] = gp[ebx];
        this->store(0x308d24u, gp[esp] + 0x14cu, 4, 0u);
        const auto target = this->read(0x308d2fu, gp[eax] + 8u, 4);
        this->call_routed(route, 0x308d2fu, 0x308d32u, target);
    }

    bool initial_query_found_point() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        set_low_byte(gp[eax], this->read(0x308d32u, gp[esp] + 0x38u, 1));
        flags.logic(gp[eax] & 0xffu, 1);
        return !flags.zf;
    }

    void copy_initial_hit_and_maybe_report_start() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        fp.push(ext_f32(this->read(0x308d3eu, gp[esp] + 0x4cu, 4)));
        fp.status &= ~0x200u;
        gp[eax] = this->read(0x308d42u, gp[esp] + 0x4cu, 4);
        fp.comparison(ext_f32(this->read(0x308d46u, gp[edi] + 8u, 4)), 1);
        xmm[1] = this->read_vector(0x308d49u, gp[esp] + 0x40u);
        gp[edx] = this->read(0x308d4eu, gp[ebp] + 0xcu, 4);
        xmm[0] = this->read_vector(0x308d51u, gp[esp] + 0x50u);
        this->store_vector(0x308d56u, gp[esp] + 0x60u, xmm[1]);
        this->store(0x308d5bu, gp[esp] + 0x6cu, 4, gp[eax]);
        set_low_word(gp[eax], fp.word());
        this->store(0x308d61u, gp[esp] + 0x80u, 4, gp[esi]);
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
        this->store(0x308d6bu, gp[esp] + 0x84u, 4, gp[edx]);
        this->store_vector(0x308d72u, gp[esp] + 0x70u, xmm[0]);
        if (!flags.pf) {
            gp[ecx] = this->read(0x308d79u, gp[ebp] + 0x18u, 4);
            flags.logic(gp[ecx], 4);
            if (!flags.zf) {
                gp[edx] = this->read(0x308d80u, gp[ecx], 4);
                gp[eax] = gp[esp] + 0x60u;
                this->push(0x308d86u, gp[eax]);
                const auto target = this->read(0x308d87u, gp[edx] + 4u, 4);
                this->call_routed(route, 0x308d87u, 0x308d8au, target);
                xmm[0] = this->read_vector(0x308d8au, gp[esp] + 0x50u);
            }
        }
    }

    bool evaluate_approach_and_tolerance() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        xmm[1] = this->read_vector(0x308d8fu, gp[edi] + 0x10u);
        fp.push(ext_f32(this->read(0x308d93u, gp[esp] + 0x4cu, 4)));
        fp.status &= ~0x200u;
        xmm[0] = native_packed_sse::multiply(xmm[0], xmm[1]);
        xmm[1] = _mm_add_ss(_mm_shuffle_ps(xmm[0], xmm[0], 85), xmm[0]);
        xmm[0] = _mm_shuffle_ps(xmm[0], xmm[0], 170);
        gp[ecx] = gp[esp] + 0x18u;
        xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
        this->store(0x308db1u, gp[ecx], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x308db5u, gp[esp] + 0x18u, 4)));
        this->store(0x308db9u, gp[esp] + 0x14u, 4, single_spill(fp.st(0), fp.status));
        fp.comparison(ext_f32(this->read(0x308dbdu, logic::globals::kZeroFloat, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        return !flags.zf;
    }

    bool evaluate_projected_sweep_overlap() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        fp.push(ext_f32(this->read(0x308dceu, gp[esp] + 0x18u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x308dd2u, gp[edi] + 0x20u, 4)));
        fp.comparison(ext_f32(this->read(0x308dd5u, logic::globals::kZeroFloat, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 1u, 1);
        return !flags.zf;
    }

    bool initial_distance_exceeds_stop_threshold() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        gp[edx] = this->read(0x308de6u, gp[edi] + 0xcu, 4);
        fp.push(ext_f32(this->read(0x308de9u, gp[esp] + 0x4cu, 4)));
        fp.status &= ~0x200u;
        fp.comparison(ext_f32(this->read(0x308dedu, gp[edx] + 0x18u, 4)), 1);
        fp.push(ext_f32(this->read(0x308df0u, gp[esp] + 0x4cu, 4)));
        fp.status &= ~0x200u;
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        return flags.pf;
    }

    bool initial_distance_is_positive() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        fp.comparison(ext_f32(this->read(0x308dfbu, logic::globals::kZeroFloat, 4)), 1);
        gp[ecx] = this->read(0x308e01u, gp[ebp] + 0x14u, 4);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        return flags.zf;
    }

    bool evaluate_direct_toi_fraction_within_limit() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        fp.push(ext_f32(this->read(0x308e0bu, gp[esp] + 0x4cu, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x308e0fu, gp[esp] + 0x14u, 4)));
        fp.st(0) = physics_solver_detail::divide(ext_f32(this->read(0x308e13u, gp[esp] + 0x4cu, 4)), fp.st(0));
        fp.comparison(ext_f32(this->read(0x308e17u, gp[ecx] + 4u, 4)), 0);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        return !flags.zf;
    }

    void emit_direct_fraction_hit_and_epilogue() {
        auto &gp = this->gp;
        auto &fp = this->s.fp;
        gp[eax] = this->read(0x308e25u, gp[ecx], 4);
        this->store(0x308e27u, gp[esp] + 0x6cu, 4, single_spill(fp.st(0), fp.status));
        fp.pop();
        gp[edx] = gp[esp] + 0x60u;
        this->push(0x308e2fu, gp[edx]);
        const auto target = this->read(0x308e30u, gp[eax] + 4u, 4);
        this->call_routed(route, 0x308e30u, 0x308e33u, target);
        gp[ecx] = this->read(0x308e33u, gp[esp] + 0x134u, 4);
        this->store(0x308e3au, this->s.fs_base, 4, gp[ecx]);
        gp[edi] = this->pop(0x308e41u);
        gp[esi] = this->pop(0x308e42u);
        gp[ebx] = this->pop(0x308e43u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x308e46u);
        this->ret(0x308e47u, 20u);
        this->publish(0x308e47u);
    }

    void emit_zero_fraction_hit_and_epilogue() {
        auto &gp = this->gp;
        gp[eax] = this->read(0x308e4au, gp[ecx], 4);
        gp[edx] = gp[esp] + 0x60u;
        this->push(0x308e50u, gp[edx]);
        this->store(0x308e51u, gp[esp] + 0x70u, 4, 0u);
        const auto target = this->read(0x308e59u, gp[eax] + 4u, 4);
        this->call_routed(route, 0x308e59u, 0x308e5cu, target);
        gp[ecx] = this->read(0x308e5cu, gp[esp] + 0x134u, 4);
        this->store(0x308e63u, this->s.fs_base, 4, gp[ecx]);
        gp[edi] = this->pop(0x308e6au);
        gp[esi] = this->pop(0x308e6bu);
        gp[ebx] = this->pop(0x308e6cu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x308e6fu);
        this->ret(0x308e70u, 20u);
        this->publish(0x308e70u);
    }

    bool prepare_iterative_advancement() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x308e73u, gp[esp] + 0x14u, 4)));
        this->store(0x308e77u, gp[esp] + 0xa0u, 4, logic::globals::kCollectorVtable);
        this->store(0x308e82u, gp[esp] + 0xa8u, 1, 0u);
        this->store(0x308e8au, gp[esp] + 0xbcu, 4, logic::kFloatMaxBits);
        fp.st(0) = physics_solver_detail::divide(ext_f32(this->read(0x308e95u, gp[esp] + 0x4cu, 4)), fp.st(0));
        this->store(0x308e99u, gp[esp] + 0xa4u, 4, logic::kFloatMaxBits);
        this->store(0x308ea4u, gp[esp] + 0x6cu, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        gp[eax] = this->read(0x308ea8u, gp[esi] + 8u, 4);
        this->push(0x308eabu, gp[eax]);
        gp[ecx] = gp[esp] + 0xd4u;
        this->store(0x308eb3u, gp[esp] + 0x140u, 1, 1u);
        this->call_routed(route, 0x308ebbu, 0x308ec0u, logic::globals::kCopyTransformTarget);

        gp[edx] = this->read(0x308ec0u, gp[edi] + 0xcu, 4);
        gp[eax] = gp[esp] + 0xd0u;
        this->store(0x308ecau, gp[esp] + 0x98u, 4, gp[eax]);
        gp[eax] = this->read(0x308ed1u, gp[esi], 4);
        this->store(0x308ed3u, gp[esp] + 0x9cu, 4, gp[esi]);
        gp[ecx] = this->read(0x308edau, gp[esi] + 4u, 4);
        this->store(0x308eddu, gp[esp] + 0x90u, 4, gp[eax]);
        this->store(0x308ee4u, gp[esp] + 0x94u, 4, gp[ecx]);
        gp[eax] = this->read(0x308eebu, gp[edx] + 0x1cu, 4);
        gp[eax] = flags.increment(gp[eax], 4, true);
        this->store(0x308eefu, gp[esp] + 0x14u, 4, gp[eax]);
        if (flags.sf) return false;

        xmm[2] = this->read_vector(0x308ef9u, gp[edi] + 0x10u);
        return true;
    }

    void reload_collector_after_zero_iters() {
        this->gp[ecx] = this->read(0x309019u, this->gp[ebp] + 0x14u, 4);
    }

    bool step_query_and_check_positive_dot() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        gp[eax] = this->read(0x308f00u, gp[esi] + 8u, 4);
        gp[ecx] = this->read(0x308f03u, gp[esp] + 0x6cu, 4);
        gp[edx] = this->read(0x308f07u, gp[ebx], 4);
        this->store(0x308f09u, gp[esp] + 0xa8u, 1, 0u);
        this->store(0x308f11u, gp[esp] + 0xbcu, 4, logic::kFloatMaxBits);
        this->store(0x308f1cu, gp[esp] + 0xa4u, 4, logic::kFloatMaxBits);
        xmm[1] = this->read_vector(0x308f27u, gp[eax] + 0x50u);
        this->store(0x308f2bu, gp[esp] + 0x1cu, 4, gp[ecx]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x308f2fu, gp[esp] + 0x1cu, 4)));
        gp[eax] = gp[esp] + 0xa0u;
        this->push(0x308f3cu, gp[eax]);
        gp[eax] = this->read(0x308f3du, gp[ebp] + 0xcu, 4);
        gp[ecx] = gp[esp] + 0x24u;
        this->push(0x308f44u, gp[ecx]);
        this->push(0x308f45u, gp[eax]);
        gp[ecx] = gp[esp] + 0x9cu;
        xmm[0] = native_packed_sse::multiply(_mm_shuffle_ps(xmm[0], xmm[0], 0), xmm[2]);
        this->push(0x308f54u, gp[ecx]);
        xmm[1] = native_packed_sse::add(xmm[1], xmm[0]);
        gp[ecx] = gp[ebx];
        this->store_vector(0x308f5au, gp[esp] + 0x130u, xmm[1]);
        const auto target = this->read(0x308f62u, gp[edx] + 8u, 4);
        this->call_routed(route, 0x308f62u, 0x308f65u, target);

        xmm[3] = this->read_vector(0x308f65u, gp[esp] + 0xc0u);
        xmm[2] = this->read_vector(0x308f6du, gp[edi] + 0x10u);
        xmm[0] = native_packed_sse::multiply(xmm[3], xmm[2]);
        xmm[1] = _mm_add_ss(_mm_shuffle_ps(xmm[0], xmm[0], 85), xmm[0]);
        xmm[0] = _mm_shuffle_ps(xmm[0], xmm[0], 170);
        gp[edx] = gp[esp] + 0x18u;
        xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
        this->store(0x308f8eu, gp[edx], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        fp.push(ext_f32(this->read(0x308f92u, gp[esp] + 0x18u, 4)));
        fp.status &= ~0x200u;
        fp.comparison(ext_f32(this->read(0x308f96u, logic::globals::kZeroFloat, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 1u, 1);
        return !flags.zf;
    }

    bool check_step_distance_closing() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        fp.push(ext_f32(this->read(0x308fa7u, gp[esp] + 0x18u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = -fp.st(0);
        fp.status &= ~0x200u;
        fp.push(ext_f32(this->read(0x308fadu, gp[esp] + 0x6cu, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
        fp.push(ext_f32(this->read(0x308fb3u, gp[esp] + 0xbcu, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::add(fp.st(0), fp.st(1));
        fp.comparison(fp.st(2), 1);
        set_low_word(gp[eax], fp.word());
        fp.status &= ~0x200u;
        fp.pop();
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        return !flags.zf;
    }

    bool advance_toi_and_check_within_limit() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        fp.st(0) = physics_solver_detail::divide(ext_f32(this->read(0x308fc7u, gp[esp] + 0xbcu, 4)), fp.st(0));
        gp[ecx] = this->read(0x308fceu, gp[ebp] + 0x14u, 4);
        fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x308fd1u, gp[esp] + 0x6cu, 4)));
        fp.push(ext_f32(this->read(0x308fd5u, gp[ecx] + 4u, 4)));
        fp.status &= ~0x200u;
        fp.push(fp.st(1));
        fp.status &= ~0x200u;
        fp.comparison(fp.st(1), 1);
        set_low_word(gp[eax], fp.word());
        fp.status &= ~0x200u;
        fp.pop();
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        return !flags.zf;
    }

    bool commit_step_and_should_continue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        xmm[0] = this->read_vector(0x308fe5u, gp[esp] + 0xb0u);
        gp[eax] = this->read(0x308fedu, gp[edi] + 0xcu, 4);
        this->store_vector(0x308ff0u, gp[esp] + 0x60u, xmm[0]);
        this->store(0x308ff5u, gp[esp] + 0x6cu, 4, single_spill(fp.st(0), fp.status));
        fp.pop();
        fp.push(ext_f32(this->read(0x308ff9u, gp[esp] + 0xbcu, 4)));
        fp.status &= ~0x200u;
        this->store_vector(0x309000u, gp[esp] + 0x70u, xmm[3]);
        fp.comparison(ext_f32(this->read(0x309005u, gp[eax] + 0x18u, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        if (!flags.pf) return false;
        const auto cur_iter = this->read(0x30900fu, gp[esp] + 0x14u, 4);
        const auto next_iter = flags.increment(cur_iter, 4, true);
        this->store(0x30900fu, gp[esp] + 0x14u, 4, next_iter);
        if (!flags.sf) return true;
        gp[ecx] = this->read(0x309019u, gp[ebp] + 0x14u, 4);
        return false;
    }

    void emit_iterative_hit_and_epilogue() {
        auto &gp = this->gp;
        gp[edx] = this->read(0x30901cu, gp[ecx], 4);
        gp[eax] = gp[esp] + 0x60u;
        this->push(0x309022u, gp[eax]);
        this->store(0x309023u, gp[esp] + 0x140u, 1, 0u);
        const auto target = this->read(0x30902bu, gp[edx] + 4u, 4);
        this->call_routed(route, 0x30902bu, 0x30902eu, target);
        gp[ecx] = this->read(0x30902eu, gp[esp] + 0x134u, 4);
        this->store(0x309035u, this->s.fs_base, 4, gp[ecx]);
        gp[edi] = this->pop(0x30903cu);
        gp[esi] = this->pop(0x30903du);
        gp[ebx] = this->pop(0x30903eu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x309041u);
        this->ret(0x309042u, 20u);
        this->publish(0x309042u);
    }

    void pop_x87_and_epilogue_no_hit() {
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        restore_seh_and_epilogue_no_hit();
    }

    void restore_seh_and_epilogue_no_hit() {
        auto &gp = this->gp;
        gp[ecx] = this->read(0x309047u, gp[esp] + 0x134u, 4);
        gp[edi] = this->pop(0x30904eu);
        gp[esi] = this->pop(0x30904fu);
        this->store(0x309050u, this->s.fs_base, 4, gp[ecx]);
        gp[ebx] = this->pop(0x309057u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x30905au);
        this->ret(0x30905bu, 20u);
        this->publish(0x30905bu);
    }

    void run() {
        const auto outcome = logic::havok_linear_cast_iterative_sweep::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x308ca0u, 0x30905bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_havok_linear_cast_iterative_sweep_detail

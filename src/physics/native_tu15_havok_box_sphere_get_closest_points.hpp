#pragma once
// Boundary adapter for Havok box-sphere closest-point query, 2FBEC0
// (native_tu15_havok_box_sphere_get_closest_points_systems.hpp).
// ABI: stdcall(bodyA=[ESP+4], bodyB=[ESP+8], input=[ESP+C], collector=[ESP+10]), RET 0x10.
// HALO2_REFERENCE_HAVOK_BOX_SPHERE_GET_CLOSEST_POINTS=1 restores the translated body.
// HALO2_VERIFY_HAVOK_BOX_SPHERE_GET_CLOSEST_POINTS=1 records the native run and
// replays the unmodified translated body against it.
#include "physics/native_tu15_havok_box_sphere_get_closest_points_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_havok_box_sphere_get_closest_points_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_box_sphere_get_closest_points;
using Outcome = logic::box_sphere_get_closest_points::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_HAVOK_BOX_SPHERE_GET_CLOSEST_POINTS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_HAVOK_BOX_SPHERE_GET_CLOSEST_POINTS");
    return v;
}
enum Branch : unsigned {
    exterior_hit,
    exterior_miss,
    interior_x_axis,
    interior_y_axis,
    interior_z_axis,
    branch_count,
};
static_assert(unsigned(Outcome::interior_z_axis) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok box-sphere getClosestPoints"}; return v; }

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

template<class State>
inline std::uint32_t reciprocal_sqrt_estimate(State &s, std::uint32_t input) {
    if (!s.services.reciprocal_sqrt)
        throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
    return s.services.reciprocal_sqrt(input);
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

    void prologue_and_profile_begin() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x2fbec0u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameAllocBytes, 4);
        gp[ecx] = this->read(0x2fbec9u, logic::globals::kProfilerCursor, 4);
        const auto limit = this->read(0x2fbecfu, logic::globals::kProfilerLimit, 4);
        flags.minus(gp[ecx], limit, 4);
        this->push(0x2fbed5u, gp[ebx]);
        this->push(0x2fbed6u, gp[esi]);
        this->push(0x2fbed7u, gp[edi]);
        if (flags.cf) {
            this->store(0x2fbedau, gp[ecx], 4, logic::globals::kProfilerTagBegin);
            const auto ts = this->rdtsc(0x2fbee0u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2fbee2u, gp[esp] + 0x1cu, 4, gp[eax]);
            gp[eax] = this->read(0x2fbee6u, gp[esp] + 0x1cu, 4);
            this->store(0x2fbeeau, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2fbef0u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
    }

    void transform_sphere_into_box_space() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ebx] = this->read(0x2fbef6u, gp[ebp] + 8u, 4);
        gp[esi] = this->read(0x2fbef9u, gp[ebp] + 0xcu, 4);
        gp[edi] = this->read(0x2fbefcu, gp[ebx] + 8u, 4);
        gp[ecx] = this->read(0x2fbeffu, gp[esi] + 8u, 4);
        gp[edi] = flags.plus(gp[edi], 0x50u, 4);
        gp[ecx] = flags.plus(gp[ecx], 0x20u, 4);
        this->push(0x2fbf08u, gp[edi]);
        this->push(0x2fbf09u, gp[ecx]);
        gp[ecx] = gp[esp] + 0x38u;
        this->store(0x2fbf0eu, gp[esp] + 0x68u, 4, gp[ebx]);
        this->store(0x2fbf12u, gp[esp] + 0x6cu, 4, gp[esi]);
        this->call_routed(route, 0x2fbf16u, 0x2fbf1bu, logic::globals::kTransformInvPosTarget);
    }

    bool compute_box_clamp_and_test_exterior() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        xmm[1] = this->read_vector(0x2fbf1bu, logic::globals::kVecAbsMask);
        xmm[3] = this->read_vector(0x2fbf22u, gp[esp] + 0x30u);
        gp[ecx] = this->read(0x2fbf27u, gp[esi], 4);
        gp[ebx] = this->read(0x2fbf29u, gp[ebx], 4);
        xmm[0] = _mm_and_ps(xmm[3], xmm[1]);
        xmm[1] = this->read_vector(0x2fbf31u, gp[ecx] + 0x10u);
        xmm[2] = native_packed_sse::subtract(_mm_min_ps(xmm[0], xmm[1]), xmm[0]);
        gp[edx] = std::uint32_t(_mm_movemask_ps(xmm[2]));
        flags.logic(gp[edx] & 7u, 1);
        this->store_vector(0x2fbf44u, gp[esp] + 0x20u, xmm[0]);
        return !flags.zf;
    }

    bool compute_exterior_distance_within_tolerance() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        fp.push(ext_f32(this->read(0x2fbf4fu, gp[ecx] + 0xcu, 4)));
        fp.status &= ~0x200u;
        gp[ecx] = this->read(0x2fbf52u, gp[ebp] + 0x10u, 4);
        fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x2fbf55u, gp[ebx] + 0xcu, 4)));

        xmm[0] = native_packed_sse::multiply(xmm[2], xmm[2]);
        xmm[1] = _mm_add_ss(_mm_shuffle_ps(xmm[0], xmm[0], 85), xmm[0]);
        xmm[4] = _mm_shuffle_ps(xmm[0], xmm[0], 170);
        xmm[0] = _mm_add_ss(xmm[4], xmm[1]);
        this->store_vector(0x2fbf77u, gp[esp] + 0x20u, xmm[0]);

        const auto est = reciprocal_sqrt_estimate(this->s, as_u32(_mm_cvtss_f32(xmm[0])));
        xmm[1] = _mm_move_ss(xmm[1], _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(est))));
        this->store(0x2fbf80u, gp[esp] + 0x20u, 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = this->read_vector(0x2fbf86u, gp[esp] + 0x20u);
        xmm[4] = _mm_mul_ss(_mm_mul_ss(xmm[0], xmm[1]), xmm[1]);
        this->store(0x2fbf96u, gp[esp] + 0x1cu, 4, logic::kFloatThreeBits);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x2fbf9eu, gp[esp] + 0x1cu, 4)));
        xmm[5] = _mm_sub_ss(xmm[5], xmm[4]);
        this->store(0x2fbfa8u, gp[esp] + 0x1cu, 4, logic::kFloatHalfBits);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x2fbfb0u, gp[esp] + 0x1cu, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
        xmm[1] = _mm_mul_ss(xmm[4], xmm[5]);
        gp[eax] = gp[esp] + 0x1cu;
        xmm[1] = _mm_shuffle_ps(xmm[1], xmm[1], 0);
        xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
        this->store(0x2fbfcdu, gp[eax], 4, as_u32(_mm_cvtss_f32(xmm[0])));

        fp.st(0) = physics_step_detail::sub(ext_f32(this->read(0x2fbfd1u, gp[esp] + 0x1cu, 4)), fp.st(0));
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        fp.comparison(ext_f32(this->read(0x2fbfd7u, gp[ecx] + 8u, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        return !flags.zf;
    }

    void drop_exterior_distance_on_miss() {
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
    }

    void compute_exterior_world_normal() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        xmm[0] = this->read_vector(0x2fbfe5u, logic::globals::kVecSignMask);
        gp[esi] = this->read(0x2fbfecu, gp[esi] + 8u, 4);
        xmm[4] = this->read_vector(0x2fbfefu, logic::globals::kVecSignMask);
        xmm[3] = _mm_and_ps(xmm[3], xmm[0]);
        xmm[1] = native_packed_sse::multiply(xmm[1], xmm[2]);
        xmm[2] = this->read_vector(0x2fbffcu, gp[esi] + 0x40u);
        xmm[1] = _mm_xor_ps(xmm[1], xmm[3]);
        xmm[3] = this->read_vector(0x2fc003u, gp[esi] + 0x30u);
        xmm[0] = _mm_xor_ps(xmm[1], xmm[4]);
        xmm[1] = _mm_shuffle_ps(xmm[0], xmm[0], 170);
        gp[esi] = flags.plus(gp[esi], 0x20u, 4);
        xmm[2] = native_packed_sse::multiply(xmm[2], xmm[1]);
        xmm[1] = _mm_shuffle_ps(xmm[0], xmm[0], 85);
        xmm[3] = native_packed_sse::multiply(xmm[3], xmm[1]);
        xmm[1] = _mm_shuffle_ps(xmm[0], xmm[0], 0);
        xmm[0] = this->read_vector(0x2fc02bu, gp[esi]);
        xmm[0] = native_packed_sse::add(native_packed_sse::add(native_packed_sse::multiply(xmm[0], xmm[1]), xmm[3]), xmm[2]);
        this->store_vector(0x2fc037u, gp[esp] + 0x50u, xmm[0]);
    }

    unsigned compute_interior_axis_normal_and_depth() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        fp.push(ext_f32(this->read(0x2fc041u, gp[esp] + 0x20u, 4)));
        fp.status &= ~0x200u;
        gp[edx] = this->read(0x2fc045u, gp[esi] + 8u, 4);
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc048u, gp[ecx] + 0x10u, 4)));
        this->store(0x2fc04bu, gp[esp] + 0x18u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_f32(this->read(0x2fc04fu, gp[esp] + 0x24u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc053u, gp[ecx] + 0x14u, 4)));
        this->store(0x2fc056u, gp[esp] + 0x1cu, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_f32(this->read(0x2fc05au, gp[esp] + 0x28u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc05eu, gp[ecx] + 0x18u, 4)));

        fp.push(ext_f32(this->read(0x2fc061u, gp[esp] + 0x18u, 4)));
        fp.status &= ~0x200u;
        fp.comparison(ext_f32(this->read(0x2fc065u, gp[esp] + 0x1cu, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);

        unsigned axis = 2u;
        if (flags.zf) {
            fp.push(ext_f32(this->read(0x2fc070u, gp[esp] + 0x18u, 4)));
            fp.status &= ~0x200u;
            fp.comparison(fp.st(1), 1);
            set_low_word(gp[eax], fp.word());
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
            if (flags.zf) {
                xmm[0] = this->read_vector(0x2fc07du, gp[edx] + 0x20u);
                fp.status &= ~0x200u;
                fp.pop();
                fp.push(ext_f32(this->read(0x2fc083u, gp[esp] + 0x18u, 4)));
                fp.status &= ~0x200u;
                gp[eax] = flags.logic(0u, 4);
                axis = 0u;
            } else {
                xmm[0] = this->read_vector(0x2fc0a9u, gp[edx] + 0x40u);
                gp[eax] = 2u;
                axis = 2u;
            }
        } else {
            fp.push(ext_f32(this->read(0x2fc08bu, gp[esp] + 0x1cu, 4)));
            fp.status &= ~0x200u;
            fp.comparison(fp.st(1), 1);
            set_low_word(gp[eax], fp.word());
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
            if (flags.zf) {
                xmm[0] = this->read_vector(0x2fc098u, gp[edx] + 0x30u);
                fp.status &= ~0x200u;
                fp.pop();
                fp.push(ext_f32(this->read(0x2fc09eu, gp[esp] + 0x1cu, 4)));
                fp.status &= ~0x200u;
                gp[eax] = 1u;
                axis = 1u;
            } else {
                xmm[0] = this->read_vector(0x2fc0a9u, gp[edx] + 0x40u);
                gp[eax] = 2u;
                axis = 2u;
            }
        }

        fp.push(ext_f32(this->read(0x2fc0b2u, gp[esp] + 0x30u + gp[eax] * 4u, 4)));
        fp.status &= ~0x200u;
        this->store_vector(0x2fc0b6u, gp[esp] + 0x50u, xmm[0]);
        fp.comparison(ext_f32(this->read(0x2fc0bbu, logic::globals::kZeroFloat, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
        if (!flags.pf) {
            xmm[1] = this->read_vector(0x2fc0c8u, logic::globals::kVecSignMask);
            xmm[0] = _mm_xor_ps(xmm[0], xmm[1]);
            this->store_vector(0x2fc0d2u, gp[esp] + 0x50u, xmm[0]);
        }
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc0d7u, gp[ecx] + 0xcu, 4)));
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc0dau, gp[ebx] + 0xcu, 4)));
        return axis;
    }

    void emit_closest_point_to_collector() {
        auto &gp = this->gp;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        gp[ecx] = this->read(0x2fc0ddu, gp[ebp] + 0x14u, 4);
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        gp[eax] = this->read(0x2fc0e2u, gp[ecx], 4);
        fp.st(0) = -fp.st(0);
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fc0e6u, gp[ebx] + 0xcu, 4)));
        gp[edx] = gp[esp] + 0x40u;
        this->push(0x2fc0edu, gp[edx]);
        this->store(0x2fc0eeu, gp[esp] + 0x20u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        xmm[1] = _mm_set_ss(as_f32(this->read(0x2fc0f2u, gp[esp] + 0x20u, 4)));
        xmm[2] = native_packed_sse::multiply(_mm_shuffle_ps(xmm[1], xmm[1], 0), xmm[0]);
        xmm[0] = this->read_vector(0x2fc102u, gp[edi]);
        xmm[0] = native_packed_sse::add(xmm[0], xmm[2]);
        this->store_vector(0x2fc108u, gp[esp] + 0x44u, xmm[0]);
        this->store(0x2fc10du, gp[esp] + 0x50u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        const auto target = this->read(0x2fc111u, gp[eax] + 4u, 4);
        this->call_routed(route, 0x2fc111u, 0x2fc114u, target);
    }

    void profile_end_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x2fc118u, logic::globals::kProfilerCursor, 4);
        const auto limit = this->read(0x2fc11eu, logic::globals::kProfilerLimit, 4);
        flags.minus(gp[ecx], limit, 4);
        if (flags.cf) {
            this->store(0x2fc126u, gp[ecx], 4, logic::globals::kProfilerTagEnd);
            const auto ts = this->rdtsc(0x2fc12cu);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2fc12eu, gp[esp] + 0x1cu, 4, gp[eax]);
            gp[eax] = this->read(0x2fc132u, gp[esp] + 0x1cu, 4);
            this->store(0x2fc136u, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2fc13cu, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[edi] = this->pop(0x2fc142u);
        gp[esi] = this->pop(0x2fc143u);
        gp[ebx] = this->pop(0x2fc144u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2fc147u);
        this->ret(0x2fc148u, 16u);
        this->publish(0x2fc148u);
    }

    void run() {
        const auto outcome = logic::box_sphere_get_closest_points::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2fbec0u, 0x2fc148u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_havok_box_sphere_get_closest_points_detail

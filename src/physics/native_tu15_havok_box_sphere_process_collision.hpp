#pragma once
// Boundary adapter for Havok box-sphere collision processing, 2FBBA0
// (native_tu15_havok_box_sphere_process_collision_systems.hpp).
// ABI: __thiscall(this=ECX, bodyA=[ESP+4], bodyB=[ESP+8], input=[ESP+C], output=[ESP+10]), RET 0x10.
// HALO2_REFERENCE_HAVOK_BOX_SPHERE_PROCESS_COLLISION=1 restores the translated body.
// HALO2_VERIFY_HAVOK_BOX_SPHERE_PROCESS_COLLISION=1 records the native run and
// replays the unmodified translated body against it.
#include "physics/native_tu15_havok_box_sphere_process_collision_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <bit>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_havok_box_sphere_process_collision_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_box_sphere_process_collision;
using Outcome = logic::box_sphere_process_collision::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_HAVOK_BOX_SPHERE_PROCESS_COLLISION");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_HAVOK_BOX_SPHERE_PROCESS_COLLISION");
    return v;
}
enum Branch : unsigned {
    exterior_hit_new,
    exterior_hit_reuse,
    exterior_hit_full,
    exterior_miss_keep,
    exterior_miss_remove,
    interior_x_axis,
    interior_y_axis,
    interior_z_axis,
    branch_count,
};
static_assert(unsigned(Outcome::interior_z_axis) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok box-sphere processCollision"}; return v; }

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

    void prologue_and_profile_begin() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x2fbba0u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameAllocBytes, 4);
        gp[eax] = this->read(0x2fbba9u, logic::globals::kProfilerLimit, 4);
        this->push(0x2fbbaeu, gp[ebx]);
        this->store(0x2fbbafu, gp[esp] + 0x10u, 4, gp[ecx]);
        gp[ecx] = this->read(0x2fbbb3u, logic::globals::kProfilerCursor, 4);
        flags.minus(gp[ecx], gp[eax], 4);
        this->push(0x2fbbbbu, gp[esi]);
        this->push(0x2fbbbcu, gp[edi]);
        if (flags.cf) {
            this->store(0x2fbbbfu, gp[ecx], 4, logic::globals::kProfilerTagBegin);
            const auto ts = this->rdtsc(0x2fbbc5u);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2fbbc7u, gp[esp] + 0x14u, 4, gp[eax]);
            gp[eax] = this->read(0x2fbbcbu, gp[esp] + 0x14u, 4);
            this->store(0x2fbbcfu, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2fbbd5u, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
    }

    void ensure_contact_slot_and_transform_sphere() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x2fbbdbu, gp[ebp] + 0x14u, 4);
        gp[edi] = this->read(0x2fbbdeu, gp[ecx], 4);
        gp[edx] = this->read(0x2fbbe0u, gp[edi] + 8u, 4);
        gp[eax] = this->read(0x2fbbe3u, gp[edi] + 4u, 4);
        gp[edx] = flags.logic(gp[edx] & logic::kCapacityMask, 4);
        flags.minus(gp[eax], gp[edx], 4);
        if (flags.zf) {
            this->push(0x2fbbf0u, logic::kContactRecordStride);
            this->push(0x2fbbf2u, gp[edi]);
            this->call_routed(route, 0x2fbbf3u, 0x2fbbf8u, logic::globals::kGrowArrayTarget);
            gp[esp] = flags.plus(gp[esp], 8u, 4);
        }
        gp[eax] = this->read(0x2fbbfbu, gp[edi] + 4u, 4);
        gp[edx] = this->read(0x2fbbfeu, gp[edi], 4);
        gp[esi] = gp[eax] + gp[eax] * 2u;
        gp[esi] = flags.shift(gp[esi], 4u, 4);
        gp[esi] = flags.plus(gp[esi], gp[edx], 4);
        gp[eax] = flags.increment(gp[eax], 4, false);
        this->store(0x2fbc09u, gp[edi] + 4u, 4, gp[eax]);

        gp[eax] = this->read(0x2fbc0cu, gp[ebp] + 8u, 4);
        gp[ebx] = this->read(0x2fbc0fu, gp[eax] + 8u, 4);
        gp[edi] = this->read(0x2fbc12u, gp[ebp] + 0xcu, 4);
        gp[ecx] = this->read(0x2fbc15u, gp[edi] + 8u, 4);
        gp[ebx] = flags.plus(gp[ebx], 0x50u, 4);
        gp[ecx] = flags.plus(gp[ecx], 0x20u, 4);
        this->push(0x2fbc1eu, gp[ebx]);
        this->push(0x2fbc1fu, gp[ecx]);
        gp[ecx] = gp[esp] + 0x38u;
        this->call_routed(route, 0x2fbc24u, 0x2fbc29u, logic::globals::kTransformInvPosTarget);
    }

    bool compute_box_clamp_and_test_exterior() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        xmm[1] = this->read_vector(0x2fbc29u, logic::globals::kVecAbsMask);
        xmm[3] = this->read_vector(0x2fbc30u, gp[esp] + 0x30u);
        gp[ecx] = this->read(0x2fbc35u, gp[edi], 4);
        gp[edx] = this->read(0x2fbc37u, gp[ebp] + 8u, 4);
        gp[edx] = this->read(0x2fbc3au, gp[edx], 4);
        xmm[0] = _mm_and_ps(xmm[3], xmm[1]);
        xmm[1] = this->read_vector(0x2fbc42u, gp[ecx] + 0x10u);
        xmm[2] = native_packed_sse::subtract(_mm_min_ps(xmm[0], xmm[1]), xmm[0]);
        gp[eax] = std::uint32_t(_mm_movemask_ps(xmm[2]));
        flags.logic(gp[eax] & 7u, 1);
        this->store(0x2fbc54u, gp[esp] + 0x1cu, 4, gp[edx]);
        this->store_vector(0x2fbc58u, gp[esp] + 0x20u, xmm[0]);
        return !flags.zf;
    }

    bool compute_exterior_distance_within_tolerance() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        fp.push(ext_f32(this->read(0x2fbc63u, gp[ecx] + 0xcu, 4)));
        fp.status &= ~0x200u;
        gp[ecx] = this->read(0x2fbc66u, gp[ebp] + 0x10u, 4);
        fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x2fbc69u, gp[edx] + 0xcu, 4)));

        xmm[0] = native_packed_sse::multiply(xmm[2], xmm[2]);
        xmm[1] = _mm_add_ss(_mm_shuffle_ps(xmm[0], xmm[0], 85), xmm[0]);
        xmm[4] = _mm_shuffle_ps(xmm[0], xmm[0], 170);
        xmm[0] = _mm_add_ss(xmm[4], xmm[1]);
        this->store_vector(0x2fbc8bu, gp[esp] + 0x20u, xmm[0]);

        const auto est = reciprocal_sqrt_estimate(this->s, as_u32(_mm_cvtss_f32(xmm[0])));
        xmm[1] = _mm_move_ss(xmm[1], _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(est))));
        this->store(0x2fbc94u, gp[esp] + 0x20u, 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = this->read_vector(0x2fbc9au, gp[esp] + 0x20u);
        xmm[4] = _mm_mul_ss(_mm_mul_ss(xmm[0], xmm[1]), xmm[1]);
        this->store(0x2fbcaau, gp[esp] + 0x14u, 4, logic::kFloatThreeBits);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x2fbcb2u, gp[esp] + 0x14u, 4)));
        xmm[5] = _mm_sub_ss(xmm[5], xmm[4]);
        this->store(0x2fbcbcu, gp[esp] + 0x14u, 4, logic::kFloatHalfBits);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x2fbcc4u, gp[esp] + 0x14u, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
        xmm[1] = _mm_mul_ss(xmm[4], xmm[5]);
        gp[eax] = gp[esp] + 0x14u;
        xmm[1] = _mm_shuffle_ps(xmm[1], xmm[1], 0);
        xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
        this->store(0x2fbce1u, gp[eax], 4, as_u32(_mm_cvtss_f32(xmm[0])));

        fp.st(0) = physics_step_detail::sub(ext_f32(this->read(0x2fbce5u, gp[esp] + 0x14u, 4)), fp.st(0));
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        fp.comparison(ext_f32(this->read(0x2fbcebu, gp[ecx] + 8u, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        return !flags.zf;
    }

    void compute_exterior_world_normal() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        xmm[0] = this->read_vector(0x2fbcf9u, logic::globals::kVecSignMask);
        gp[eax] = this->read(0x2fbd00u, gp[edi] + 8u, 4);
        xmm[4] = this->read_vector(0x2fbd03u, logic::globals::kVecSignMask);
        xmm[3] = _mm_and_ps(xmm[3], xmm[0]);
        xmm[1] = native_packed_sse::multiply(xmm[1], xmm[2]);
        xmm[2] = this->read_vector(0x2fbd10u, gp[eax] + 0x40u);
        xmm[1] = _mm_xor_ps(xmm[1], xmm[3]);
        xmm[3] = this->read_vector(0x2fbd17u, gp[eax] + 0x30u);
        xmm[0] = _mm_xor_ps(xmm[1], xmm[4]);
        xmm[1] = _mm_shuffle_ps(xmm[0], xmm[0], 170);
        gp[eax] = flags.plus(gp[eax], 0x20u, 4);
        xmm[2] = native_packed_sse::multiply(xmm[2], xmm[1]);
        xmm[1] = _mm_shuffle_ps(xmm[0], xmm[0], 85);
        xmm[3] = native_packed_sse::multiply(xmm[3], xmm[1]);
        xmm[1] = _mm_shuffle_ps(xmm[0], xmm[0], 0);
        xmm[0] = this->read_vector(0x2fbd3fu, gp[eax]);
        xmm[0] = native_packed_sse::add(native_packed_sse::add(native_packed_sse::multiply(xmm[0], xmm[1]), xmm[3]), xmm[2]);
        this->store_vector(0x2fbd4bu, gp[esi] + 0x10u, xmm[0]);
    }

    unsigned compute_interior_axis_normal_and_depth() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        fp.push(ext_f32(this->read(0x2fbd54u, gp[esp] + 0x20u, 4)));
        fp.status &= ~0x200u;
        gp[edx] = this->read(0x2fbd58u, gp[edi] + 8u, 4);
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fbd5bu, gp[ecx] + 0x10u, 4)));
        this->store(0x2fbd5eu, gp[esp] + 0x10u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_f32(this->read(0x2fbd62u, gp[esp] + 0x24u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fbd66u, gp[ecx] + 0x14u, 4)));
        this->store(0x2fbd69u, gp[esp] + 0x14u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_f32(this->read(0x2fbd6du, gp[esp] + 0x28u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fbd71u, gp[ecx] + 0x18u, 4)));

        fp.push(ext_f32(this->read(0x2fbd74u, gp[esp] + 0x10u, 4)));
        fp.status &= ~0x200u;
        fp.comparison(ext_f32(this->read(0x2fbd78u, gp[esp] + 0x14u, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);

        unsigned axis = 2u;
        if (flags.zf) {
            fp.push(ext_f32(this->read(0x2fbd83u, gp[esp] + 0x10u, 4)));
            fp.status &= ~0x200u;
            fp.comparison(fp.st(1), 1);
            set_low_word(gp[eax], fp.word());
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
            if (flags.zf) {
                xmm[0] = this->read_vector(0x2fbd90u, gp[edx] + 0x20u);
                fp.status &= ~0x200u;
                fp.pop();
                fp.push(ext_f32(this->read(0x2fbd96u, gp[esp] + 0x10u, 4)));
                fp.status &= ~0x200u;
                gp[eax] = flags.logic(0u, 4);
                axis = 0u;
            } else {
                xmm[0] = this->read_vector(0x2fbdbcu, gp[edx] + 0x40u);
                gp[eax] = 2u;
                axis = 2u;
            }
        } else {
            fp.push(ext_f32(this->read(0x2fbd9eu, gp[esp] + 0x14u, 4)));
            fp.status &= ~0x200u;
            fp.comparison(fp.st(1), 1);
            set_low_word(gp[eax], fp.word());
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
            if (flags.zf) {
                xmm[0] = this->read_vector(0x2fbdabu, gp[edx] + 0x30u);
                fp.status &= ~0x200u;
                fp.pop();
                fp.push(ext_f32(this->read(0x2fbdb1u, gp[esp] + 0x14u, 4)));
                fp.status &= ~0x200u;
                gp[eax] = 1u;
                axis = 1u;
            } else {
                xmm[0] = this->read_vector(0x2fbdbcu, gp[edx] + 0x40u);
                gp[eax] = 2u;
                axis = 2u;
            }
        }

        fp.push(ext_f32(this->read(0x2fbdc5u, gp[esp] + 0x30u + gp[eax] * 4u, 4)));
        fp.status &= ~0x200u;
        this->store_vector(0x2fbdc9u, gp[esi] + 0x10u, xmm[0]);
        fp.comparison(ext_f32(this->read(0x2fbdcdu, logic::globals::kZeroFloat, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
        if (!flags.pf) {
            xmm[0] = this->read_vector(0x2fbddau, logic::globals::kVecSignMask);
            xmm[1] = this->read_vector(0x2fbde1u, gp[esi] + 0x10u);
            xmm[1] = _mm_xor_ps(xmm[1], xmm[0]);
            this->store_vector(0x2fbde8u, gp[esi] + 0x10u, xmm[1]);
        }
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fbdecu, gp[ecx] + 0xcu, 4)));
        gp[edx] = this->read(0x2fbdefu, gp[esp] + 0x1cu, 4);
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fbdf3u, gp[edx] + 0xcu, 4)));
        return axis;
    }

    unsigned write_contact_point_and_commit_id() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        xmm[1] = this->read_vector(0x2fbdf6u, gp[esi] + 0x10u);
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        fp.st(0) = -fp.st(0);
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2fbdfeu, gp[edx] + 0xcu, 4)));
        this->store(0x2fbe01u, gp[esp] + 0x1cu, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        xmm[0] = _mm_set_ss(as_f32(this->read(0x2fbe05u, gp[esp] + 0x1cu, 4)));
        xmm[2] = _mm_shuffle_ps(xmm[0], xmm[0], 0);
        xmm[0] = this->read_vector(0x2fbe12u, gp[ebx]);
        gp[ebx] = this->read(0x2fbe15u, gp[esp] + 0x18u, 4);
        xmm[2] = native_packed_sse::multiply(xmm[2], xmm[1]);
        xmm[0] = native_packed_sse::add(xmm[0], xmm[2]);
        this->store_vector(0x2fbe1fu, gp[esi], xmm[0]);
        this->store(0x2fbe22u, gp[esi] + 0xcu, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        const auto cur_id = this->read(0x2fbe25u, gp[ebx] + 0xcu, 2);
        flags.minus(cur_id, logic::kInvalidContactId, 2);
        bool allocated = false;
        if (flags.zf) {
            allocated = true;
            gp[edx] = this->read(0x2fbe2du, gp[ebp] + 0x10u, 4);
            gp[ecx] = this->read(0x2fbe30u, gp[ebx] + 8u, 4);
            gp[eax] = this->read(0x2fbe33u, gp[ecx], 4);
            this->push(0x2fbe35u, gp[esi]);
            this->push(0x2fbe36u, gp[edx]);
            gp[edx] = this->read(0x2fbe37u, gp[ebp] + 8u, 4);
            this->push(0x2fbe3au, gp[edi]);
            this->push(0x2fbe3bu, gp[edx]);
            const auto target = this->read(0x2fbe3cu, gp[eax] + 4u, 4);
            this->call_routed(route, 0x2fbe3cu, 0x2fbe3fu, target);
            this->store(0x2fbe3fu, gp[ebx] + 0xcu, 2, gp[eax] & 0xffffu);
        }

        const auto final_id = this->read(0x2fbe43u, gp[ebx] + 0xcu, 2);
        set_low_word(gp[ebx], final_id);
        flags.minus(gp[ebx] & 0xffffu, logic::kInvalidContactId, 2);
        if (!flags.zf) {
            this->store(0x2fbe4eu, gp[esi] + 0x20u, 2, gp[ebx] & 0xffffu);
            return allocated ? 0u : 1u;
        }
        gp[eax] = this->read(0x2fbe54u, gp[ebp] + 0x14u, 4);
        gp[eax] = this->read(0x2fbe57u, gp[eax], 4);
        const auto prev_count = this->read(0x2fbe59u, gp[eax] + 4u, 4);
        const auto dec_count = flags.increment(prev_count, 4, true);
        this->store(0x2fbe59u, gp[eax] + 4u, 4, dec_count);
        return 2u;
    }

    bool discard_contact_and_maybe_remove_id() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        gp[ecx] = this->read(0x2fbe5eu, gp[ebp] + 0x14u, 4);
        fp.status &= ~0x200u;
        fp.pop();
        gp[eax] = this->read(0x2fbe63u, gp[ecx], 4);
        gp[edx] = this->read(0x2fbe65u, gp[eax] + 4u, 4);
        gp[esi] = this->read(0x2fbe68u, gp[esp] + 0x18u, 4);
        gp[edx] = flags.increment(gp[edx], 4, true);
        this->store(0x2fbe6du, gp[eax] + 4u, 4, gp[edx]);
        gp[eax] = flags.logic(0u, 4);
        set_low_word(gp[eax], this->read(0x2fbe72u, gp[esi] + 0xcu, 2));
        flags.minus(gp[eax] & 0xffffu, logic::kInvalidContactId, 2);
        if (flags.zf) return false;

        gp[ecx] = this->read(0x2fbe7cu, gp[esi] + 8u, 4);
        gp[edx] = this->read(0x2fbe7fu, gp[ecx], 4);
        this->push(0x2fbe81u, gp[eax]);
        const auto target = this->read(0x2fbe82u, gp[edx] + 8u, 4);
        this->call_routed(route, 0x2fbe82u, 0x2fbe85u, target);
        this->store(0x2fbe85u, gp[esi] + 0xcu, 2, logic::kInvalidContactId);
        return true;
    }

    void profile_end_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x2fbe8bu, logic::globals::kProfilerCursor, 4);
        const auto limit = this->read(0x2fbe91u, logic::globals::kProfilerLimit, 4);
        flags.minus(gp[ecx], limit, 4);
        if (flags.cf) {
            this->store(0x2fbe99u, gp[ecx], 4, logic::globals::kProfilerTagEnd);
            const auto ts = this->rdtsc(0x2fbe9fu);
            gp[eax] = std::uint32_t(ts);
            gp[edx] = std::uint32_t(ts >> 32u);
            this->store(0x2fbea1u, gp[esp] + 0x1cu, 4, gp[eax]);
            gp[eax] = this->read(0x2fbea5u, gp[esp] + 0x1cu, 4);
            this->store(0x2fbea9u, gp[ecx] + 4u, 4, gp[eax]);
            gp[ecx] = flags.plus(gp[ecx], logic::kProfilerEntryStride, 4);
            this->store(0x2fbeafu, logic::globals::kProfilerCursor, 4, gp[ecx]);
        }
        gp[edi] = this->pop(0x2fbeb5u);
        gp[esi] = this->pop(0x2fbeb6u);
        gp[ebx] = this->pop(0x2fbeb7u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2fbebau);
        this->ret(0x2fbebbu, 16u);
        this->publish(0x2fbebbu);
    }

    static void set_low_word(std::uint32_t &reg, std::uint32_t value) {
        reg = (reg & 0xffff0000u) | (value & 0xffffu);
    }

    void run() {
        const auto outcome = logic::box_sphere_process_collision::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2fbba0u, 0x2fbebbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_havok_box_sphere_process_collision_detail

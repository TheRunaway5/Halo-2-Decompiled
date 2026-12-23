#pragma once
// Boundary adapter for campaign camera axis-angle basis rotation (173BD0).
// ABI: custom(eax=axis_angle_ptr, ecx=up_vec_ptr, edx=fwd_vec_ptr), RET 0.
#include "campaign/native_tu15_campaign_camera_rotate_camera_basis_by_axis_angle_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_rotate_camera_basis_by_axis_angle_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_rotate_camera_basis_by_axis_angle;
using Outcome = logic::campaign_camera_rotate_camera_basis_by_axis_angle::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_ROTATE_CAMERA_BASIS_BY_AXIS_ANGLE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_ROTATE_CAMERA_BASIS_BY_AXIS_ANGLE");
    return v;
}
enum Branch : unsigned {
    below_epsilon_unchanged,
    zero_angle_unchanged,
    rotated_basis,
    branch_count,
};
static_assert(unsigned(Outcome::rotated_basis) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera rotate camera basis by axis angle"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static void set_high_byte(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8);
    }

    void fcomip_pop(long double other) {
        this->s.flags = this->flags;
        this->s.compare_and_pop(other);
        this->flags = this->s.flags;
    }

    Outcome finish_return(Outcome outcome) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.plus(gp[esp], 0x1cu, 4);
        this->ret(0x173e26u, 0u);
        this->publish(0x173e26u);
        return outcome;
    }

    Outcome rotate_camera_basis_by_axis_angle() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[esp] = flags.minus(gp[esp], 0x1cu, 4);
        this->push(0x173bd3u, gp[esi]);
        gp[esi] = this->read(0x173bd4u, gp[eax] + 0x0u, 4);
        this->store(0x173bd6u, gp[esp] + 0x14u, 4, gp[esi]);
        gp[esi] = this->read(0x173bdau, gp[eax] + 0x4u, 4);
        gp[eax] = this->read(0x173bddu, gp[eax] + 0x8u, 4);
        this->store(0x173be0u, gp[esp] + 0x1cu, 4, gp[eax]);
        fp.push(static_cast<long double>(as_f32(this->read(0x173be4u, gp[esp] + 0x1cu, 4))));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x173be8u, gp[esp] + 0x1cu, 4))));
        this->store(0x173becu, gp[esp] + 0x18u, 4, gp[esi]);
        fp.push(static_cast<long double>(as_f32(this->read(0x173bf0u, gp[esp] + 0x14u, 4))));
        fp.status &= ~0x200u;
        gp[esi] = this->pop(0x173bf4u);
        fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x173bf5u, gp[esp] + 0x10u, 4))));
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.push(static_cast<long double>(as_f32(this->read(0x173bfbu, gp[esp] + 0x14u, 4))));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x173bffu, gp[esp] + 0x14u, 4))));
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = native_tu15_x87::root(fp.st(0));
        this->store(0x173c07u, gp[esp] + 0x0u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        fp.push(static_cast<long double>(as_f32(this->read(0x173c0cu, logic::globals::kMinAngleEpsilon, 4))));
        fp.status &= ~0x200u;
        fcomip_pop(fp.st(1));
        fp.status &= ~0x200u;
        fp.pop();
        if (!flags.cf && !flags.zf) {
            return finish_return(Outcome::below_epsilon_unchanged);
        }

        xmm[5] = _mm_set_ss(as_f32(this->read(0x173c1cu, gp[esp] + 0x0u, 4)));
        flags.scalar_compare(xmm[5], _mm_set_ss(as_f32(this->read(0x173c21u, logic::globals::kZeroFloatConst, 4))), true);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x173c28u, logic::globals::kFloatOne, 4)));
        xmm[3] = _mm_set_ss(as_f32(this->read(0x173c30u, gp[esp] + 0x18u, 4)));
        set_high_byte(gp[eax], flags.bits() | 2u);
        flags.logic(((gp[eax] >> 8) & 0xffu) & 0x44u, 1);
        xmm[4] = xmm[0];
        xmm[4] = _mm_div_ss(xmm[4], xmm[5]);
        xmm[1] = xmm[4];
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x173c44u, gp[esp] + 0x10u, 4))));
        xmm[2] = xmm[4];
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x173c4du, gp[esp] + 0x14u, 4))));
        xmm[3] = _mm_mul_ss(xmm[3], xmm[4]);
        if (!flags.pf) {
            return finish_return(Outcome::zero_angle_unchanged);
        }

        fp.push(static_cast<long double>(as_f32(this->read(0x173c5du, gp[esp] + 0x0u, 4))));
        fp.status &= ~0x200u;
        xmm[5] = xmm[3];
        {
            std::uint16_t st = 0;
            fp.st(0) = native_tu15_x87::fsin(fp.st(0), st);
            fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
        }
        xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x173c65u, gp[edx] + 0x8u, 4))));
        xmm[7] = xmm[1];
        xmm[7] = _mm_mul_ss(xmm[7], _mm_set_ss(as_f32(this->read(0x173c6du, gp[edx] + 0x4u, 4))));
        this->store(0x173c72u, gp[esp] + 0x4u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(static_cast<long double>(as_f32(this->read(0x173c76u, gp[esp] + 0x0u, 4))));
        fp.status &= ~0x200u;
        {
            std::uint16_t st = 0;
            fp.st(0) = native_tu15_x87::fcos(fp.st(0), st);
            fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
        }
        this->store(0x173c7bu, gp[esp] + 0x0u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
        fp.pop();

        xmm[6] = _mm_set_ss(as_f32(this->read(0x173c7eu, gp[esp] + 0x0u, 4)));
        xmm[0] = _mm_sub_ss(xmm[0], xmm[6]);
        xmm[4] = xmm[0];
        xmm[0] = _mm_set_ss(as_f32(this->read(0x173c8au, gp[edx] + 0x0u, 4)));
        this->store(0x173c8eu, gp[esp] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
        xmm[0] = _mm_add_ss(xmm[0], xmm[5]);
        xmm[5] = xmm[2];
        xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x173c9fu, gp[edx] + 0x4u, 4))));
        xmm[0] = _mm_add_ss(xmm[0], xmm[5]);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x173ca8u, gp[edx] + 0x0u, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
        xmm[5] = _mm_mul_ss(xmm[5], xmm[3]);
        xmm[4] = xmm[1];
        xmm[4] = _mm_mul_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x173cb7u, gp[edx] + 0x8u, 4))));
        xmm[4] = _mm_sub_ss(xmm[4], xmm[5]);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x173cc0u, gp[edx] + 0x0u, 4)));
        xmm[5] = _mm_mul_ss(xmm[5], xmm[2]);
        xmm[5] = _mm_sub_ss(xmm[5], xmm[7]);
        this->store(0x173cccu, gp[esp] + 0x8u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
        xmm[5] = _mm_set_ss(as_f32(this->read(0x173cd2u, gp[edx] + 0x0u, 4)));
        xmm[5] = _mm_mul_ss(xmm[5], xmm[6]);
        xmm[6] = xmm[0];
        xmm[6] = _mm_mul_ss(xmm[6], xmm[1]);
        xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
        xmm[6] = xmm[3];
        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x173ce8u, gp[edx] + 0x4u, 4))));
        xmm[7] = xmm[2];
        xmm[7] = _mm_mul_ss(xmm[7], _mm_set_ss(as_f32(this->read(0x173cf0u, gp[edx] + 0x8u, 4))));
        xmm[6] = _mm_sub_ss(xmm[6], xmm[7]);
        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x173cf9u, gp[esp] + 0x4u, 4))));
        xmm[5] = _mm_sub_ss(xmm[5], xmm[6]);
        xmm[6] = _mm_set_ss(as_f32(this->read(0x173d03u, gp[esp] + 0x0u, 4)));
        this->store(0x173d08u, gp[edx] + 0x0u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
        xmm[7] = xmm[0];
        xmm[7] = _mm_mul_ss(xmm[7], xmm[2]);
        xmm[5] = xmm[6];
        xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x173d16u, gp[edx] + 0x4u, 4))));
        xmm[7] = _mm_add_ss(xmm[7], xmm[5]);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x173d1fu, gp[esp] + 0x4u, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[5]);
        xmm[7] = _mm_sub_ss(xmm[7], xmm[4]);
        xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
        xmm[4] = xmm[6];
        xmm[4] = _mm_mul_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x173d34u, gp[edx] + 0x8u, 4))));
        xmm[0] = _mm_add_ss(xmm[0], xmm[4]);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x173d3du, gp[esp] + 0x8u, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[5]);
        xmm[0] = _mm_sub_ss(xmm[0], xmm[4]);
        this->store(0x173d4bu, gp[edx] + 0x8u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x173d50u, gp[edx] + 0x4u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));

        xmm[0] = _mm_set_ss(as_f32(this->read(0x173d55u, gp[ecx] + 0x8u, 4)));
        xmm[4] = _mm_set_ss(as_f32(this->read(0x173d5au, gp[ecx] + 0x4u, 4)));
        xmm[5] = _mm_set_ss(as_f32(this->read(0x173d5fu, gp[ecx] + 0x0u, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[2]);
        xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
        xmm[0] = _mm_add_ss(xmm[0], xmm[4]);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x173d6fu, gp[ecx] + 0x0u, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
        xmm[0] = _mm_add_ss(xmm[0], xmm[4]);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x173d7bu, gp[ecx] + 0x8u, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x173d80u, gp[esp] + 0xcu, 4))));
        xmm[5] = _mm_mul_ss(xmm[5], xmm[3]);
        xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
        xmm[4] = _mm_sub_ss(xmm[4], xmm[5]);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x173d92u, gp[ecx] + 0x0u, 4)));
        xmm[5] = _mm_mul_ss(xmm[5], xmm[2]);
        xmm[7] = _mm_set_ss(as_f32(this->read(0x173d9au, gp[ecx] + 0x4u, 4)));
        xmm[7] = _mm_mul_ss(xmm[7], xmm[1]);
        xmm[5] = _mm_sub_ss(xmm[5], xmm[7]);
        xmm[7] = _mm_set_ss(as_f32(this->read(0x173da7u, gp[ecx] + 0x0u, 4)));
        xmm[7] = _mm_mul_ss(xmm[7], xmm[6]);
        xmm[6] = xmm[0];
        xmm[6] = _mm_mul_ss(xmm[6], xmm[1]);
        xmm[1] = _mm_set_ss(as_f32(this->read(0x173db6u, gp[ecx] + 0x8u, 4)));
        xmm[7] = _mm_add_ss(xmm[7], xmm[6]);
        xmm[6] = _mm_set_ss(as_f32(this->read(0x173dbfu, gp[ecx] + 0x4u, 4)));
        xmm[6] = _mm_mul_ss(xmm[6], xmm[3]);
        xmm[1] = _mm_mul_ss(xmm[1], xmm[2]);
        xmm[6] = _mm_sub_ss(xmm[6], xmm[1]);
        xmm[1] = _mm_set_ss(as_f32(this->read(0x173dd0u, gp[esp] + 0x4u, 4)));
        xmm[6] = _mm_mul_ss(xmm[6], xmm[1]);
        xmm[7] = _mm_sub_ss(xmm[7], xmm[6]);
        xmm[6] = _mm_set_ss(as_f32(this->read(0x173ddeu, gp[ecx] + 0x4u, 4)));
        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x173de3u, gp[esp] + 0x0u, 4))));
        this->store(0x173de8u, gp[ecx] + 0x0u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
        xmm[7] = xmm[0];
        xmm[7] = _mm_mul_ss(xmm[7], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x173df3u, gp[ecx] + 0x8u, 4)));
        xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x173df8u, gp[esp] + 0x0u, 4))));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
        xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
        xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
        xmm[2] = _mm_add_ss(xmm[2], xmm[0]);
        xmm[5] = _mm_mul_ss(xmm[5], xmm[1]);
        xmm[6] = _mm_sub_ss(xmm[6], xmm[4]);
        xmm[2] = _mm_sub_ss(xmm[2], xmm[5]);
        this->store(0x173e19u, gp[ecx] + 0x4u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
        this->store(0x173e1eu, gp[ecx] + 0x8u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));

        return finish_return(Outcome::rotated_basis);
    }

    void run() { this->reached(unsigned(rotate_camera_basis_by_axis_angle())); }
};

template<class State, class Reference>
bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x173bd0u, 0x173e26u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_campaign_camera_rotate_camera_basis_by_axis_angle_detail

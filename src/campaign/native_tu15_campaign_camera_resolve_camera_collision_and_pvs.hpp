#pragma once
// Boundary adapter for campaign camera collision & PVS resolution (173e30).
// ABI: stdcall(uint32 player_index), RET 4.
#include "campaign/native_tu15_campaign_camera_resolve_camera_collision_and_pvs_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_resolve_camera_collision_and_pvs_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_resolve_camera_collision_and_pvs;
using Outcome = logic::campaign_camera_resolve_camera_collision_and_pvs::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_RESOLVE_CAMERA_COLLISION_AND_PVS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_RESOLVE_CAMERA_COLLISION_AND_PVS");
    return v;
}
enum Branch : unsigned {
    direct_no_bisect,
    direct_bisected,
    transformed_no_pvs,
    transformed_with_pvs,
    branch_count,
};
static_assert(unsigned(Outcome::transformed_with_pvs) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera resolve camera collision and PVS"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static long double ext(float v) { return static_cast<long double>(v); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }
    static void set_low_byte(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffffff00u) | (v & 0xffu);
    }
    static void set_high_byte(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8u);
    }
    void fcomip_pop(long double other) {
        this->s.flags = this->flags;
        this->s.compare_and_pop(other);
        this->flags = this->s.flags;
    }

    Outcome resolve_camera_collision_and_pvs() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        bool transformed = false;
        bool bisected = false;
        bool pvs_activated = false;

        gp[esp] = flags.minus(gp[esp], 0x20u, 4);
        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        this->push(0x173e36u, gp[ebx]);
        gp[ebx] = this->read(0x173e37u, gp[esp] + 0x28u, 4);
        gp[ebx] = flags.product(gp[ebx], logic::layout::kCameraSlotStride);
        gp[ebx] = flags.plus(gp[ebx], logic::globals::kCameraSlotsBase, 4);
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x173e47u, gp[ebx] + 0x12cu, 4))), false);
        gp[eax] = gp[ebx] + 0x10cu;
        gp[ecx] = this->read(0x173e54u, gp[eax], 4);
        gp[edx] = this->read(0x173e56u, gp[eax] + 0x4u, 4);
        gp[eax] = this->read(0x173e59u, gp[eax] + 0x8u, 4);
        this->store(0x173e5cu, gp[esp] + 0x18u, 4, gp[ecx]);
        this->store(0x173e60u, gp[esp] + 0x1cu, 4, gp[edx]);
        this->store(0x173e64u, gp[esp] + 0x20u, 4, gp[eax]);
        if (flags.cf || flags.zf) {
            xmm[1] = _mm_set_ss(as_f32(this->read(0x173e6au, gp[ebx] + 0x12cu, 4)));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x173e72u, logic::globals::kMaxRadius, 4)));
            flags.scalar_compare(xmm[1], xmm[0], false);
            if (flags.cf || flags.zf) {
                xmm[0] = xmm[1];
            }
        }

        this->push(0x173e82u, gp[esi]);
        this->push(0x173e83u, gp[edi]);
        gp[edi] = gp[ebx] + 0x140u;
        gp[esi] = gp[ebx] + 0x134u;
        this->store(0x173e90u, gp[esp] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->call(0x173e96u, 0x173e9bu, logic::kCheckBasisOverrideTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kCheckBasisOverrideTarget, 0x173e96u); });
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        if (flags.zf) {
            gp[ecx] = this->read(0x173e9fu, logic::globals::kDefaultForwardPtr, 4);
            gp[eax] = this->read(0x173ea5u, gp[ecx], 4);
            gp[edx] = gp[esi];
            this->store(0x173ea9u, gp[edx], 4, gp[eax]);
            gp[eax] = this->read(0x173eabu, gp[ecx] + 0x4u, 4);
            this->store(0x173eaeu, gp[edx] + 0x4u, 4, gp[eax]);
            gp[ecx] = this->read(0x173eb1u, gp[ecx] + 0x8u, 4);
            this->store(0x173eb4u, gp[edx] + 0x8u, 4, gp[ecx]);
            gp[edx] = this->read(0x173eb7u, logic::globals::kDefaultUpPtr, 4);
            gp[eax] = this->read(0x173ebdu, gp[edx], 4);
            this->store(0x173ebfu, gp[edi], 4, gp[eax]);
            gp[ecx] = this->read(0x173ec1u, gp[edx] + 0x4u, 4);
            this->store(0x173ec4u, gp[edi] + 0x4u, 4, gp[ecx]);
            gp[edx] = this->read(0x173ec7u, gp[edx] + 0x8u, 4);
            this->store(0x173ecau, gp[edi] + 0x8u, 4, gp[edx]);
        }

        xmm[0] = _mm_set_ss(as_f32(this->read(0x173ecdu, logic::globals::kMinFollowDist, 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x173ed5u, gp[ebx] + 0x130u, 4))), false);
        if (flags.cf || flags.zf) {
            xmm[1] = _mm_set_ss(as_f32(this->read(0x173edeu, gp[ebx] + 0x130u, 4)));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x173ee6u, logic::globals::kMaxFollowDist, 4)));
            flags.scalar_compare(xmm[1], xmm[0], false);
            if (flags.cf || flags.zf) {
                xmm[0] = xmm[1];
            }
        }

        xmm[5] = _mm_set_ss(as_f32(this->read(0x173ef6u, gp[esp] + 0x20u, 4)));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x173efcu, logic::globals::kWorldCoordMax, 4)));
        this->store(0x173f04u, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->store(0x173f0au, gp[ebx] + 0x130u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x173f12u, logic::globals::kWorldCoordMin, 4)));

        flags.scalar_compare(xmm[0], xmm[5], false);
        if (!flags.cf && !flags.zf) {
            xmm[5] = xmm[0];
        } else {
            flags.scalar_compare(xmm[5], xmm[1], false);
            if (!flags.cf && !flags.zf) {
                xmm[5] = xmm[1];
            }
        }

        xmm[4] = _mm_set_ss(as_f32(this->read(0x173f2cu, gp[esp] + 0x24u, 4)));
        flags.scalar_compare(xmm[0], xmm[4], false);
        if (!flags.cf && !flags.zf) {
            xmm[4] = xmm[0];
        } else {
            flags.scalar_compare(xmm[4], xmm[1], false);
            if (!flags.cf && !flags.zf) {
                xmm[4] = xmm[1];
            }
        }

        xmm[3] = _mm_set_ss(as_f32(this->read(0x173f44u, gp[esp] + 0x28u, 4)));
        flags.scalar_compare(xmm[0], xmm[3], false);
        if (!flags.cf && !flags.zf) {
            xmm[3] = xmm[0];
        } else {
            flags.scalar_compare(xmm[3], xmm[1], false);
            if (!flags.cf && !flags.zf) {
                xmm[3] = xmm[1];
            }
        }

        xmm[2] = _mm_xor_ps(xmm[2], xmm[2]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x173f5fu, gp[esp] + 0xcu, 4)));
        flags.scalar_compare(xmm[2], xmm[0], false);
        if (!flags.cf && !flags.zf) {
            this->store(0x173f6au, gp[esp] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
        } else {
            xmm[1] = _mm_set_ss(as_f32(this->read(0x173f72u, logic::globals::kMaxBlendWeight, 4)));
            flags.scalar_compare(xmm[0], xmm[1], false);
            if (!flags.cf && !flags.zf) {
                this->store(0x173f7fu, gp[esp] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            }
        }

        gp[ecx] = this->read(0x173f85u, gp[ebx] + 0x138u, 4);
        gp[eax] = this->read(0x173f8bu, gp[esi], 4);
        this->store(0x173f8du, gp[esp] + 0x1cu, 4, gp[ecx]);
        fp.push(ext(as_f32(this->read(0x173f91u, gp[esp] + 0x1cu, 4))));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext(as_f32(this->read(0x173f95u, gp[esp] + 0x1cu, 4))));
        this->store(0x173f99u, gp[esp] + 0x18u, 4, gp[eax]);
        fp.push(ext(as_f32(this->read(0x173f9du, gp[esp] + 0x18u, 4))));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext(as_f32(this->read(0x173fa1u, gp[esp] + 0x18u, 4))));
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = physics_solver_detail::root(fp.st(0));
        this->store(0x173fa9u, gp[esp] + 0x14u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        fp.push(ext(as_f32(this->read(0x173fafu, logic::globals::kNormalizeEpsilon, 4))));
        fp.status &= ~0x200u;
        fcomip_pop(fp.st(1));
        fp.st(0) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        if (flags.cf || flags.zf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x173fbbu, logic::globals::kFloatOne, 4)));
            xmm[0] = _mm_div_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x173fc3u, gp[esp] + 0x14u, 4))));
            xmm[1] = xmm[0];
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x173fccu, gp[esp] + 0x18u, 4))));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x173fd2u, gp[esp] + 0x1cu, 4))));
        } else {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x173fdau, gp[esp] + 0x1cu, 4)));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x173fe0u, gp[esp] + 0x18u, 4)));
        }

        xmm[6] = _mm_set_ss(as_f32(this->read(0x173fe6u, gp[ebx] + 0x11cu, 4)));
        xmm[7] = _mm_set_ss(as_f32(this->read(0x173feeu, gp[ebx] + 0x118u, 4)));
        gp[eax] = this->read(0x173ff6u, gp[esi], 4);
        gp[ecx] = this->read(0x173ff8u, gp[esi] + 0x4u, 4);
        xmm[6] = _mm_mul_ss(xmm[6], xmm[0]);
        xmm[7] = _mm_mul_ss(xmm[7], xmm[1]);
        xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
        xmm[6] = _mm_add_ss(xmm[6], xmm[5]);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x17400bu, gp[ebx] + 0x118u, 4)));
        xmm[5] = _mm_mul_ss(xmm[5], xmm[0]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x174017u, gp[ebx] + 0x11cu, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
        xmm[5] = _mm_sub_ss(xmm[5], xmm[0]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x174027u, gp[ebx] + 0x120u, 4)));
        xmm[0] = _mm_add_ss(xmm[0], xmm[3]);
        gp[edi] = gp[ebx] + 0xd8u;
        this->store(0x174039u, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        gp[edx] = gp[edi];
        this->store(0x174041u, gp[edx], 4, gp[eax]);
        gp[eax] = this->read(0x174043u, gp[esi] + 0x8u, 4);
        this->store(0x174046u, gp[edx] + 0x4u, 4, gp[ecx]);
        this->store(0x174049u, gp[edx] + 0x8u, 4, gp[eax]);
        gp[edx] = this->read(0x17404cu, gp[ebx] + 0x140u, 4);
        gp[eax] = this->read(0x174052u, gp[ebx] + 0x144u, 4);

        this->push(0x174058u, gp[ebp]);
        xmm[0] = xmm[2];
        xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x17405cu, gp[ebx] + 0x180u, 4))));
        this->store(0x174064u, gp[ebx] + 0xccu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        gp[ebp] = gp[ebx] + 0xe4u;
        gp[ecx] = gp[ebp];
        this->store(0x174074u, gp[ecx], 4, gp[edx]);
        gp[edx] = this->read(0x174076u, gp[ebx] + 0x148u, 4);
        xmm[0] = xmm[2];
        xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x17407fu, gp[ebx] + 0x184u, 4))));
        xmm[2] = _mm_sub_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x174087u, gp[ebx] + 0x188u, 4))));
        this->store(0x17408fu, gp[ecx] + 0x4u, 4, gp[eax]);
        gp[eax] = this->read(0x174092u, gp[ebx] + 0x124u, 4);
        this->store(0x174098u, gp[ebx] + 0xd0u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x1740a0u, gp[esp] + 0x14u, 4)));
        this->store(0x1740a6u, gp[ecx] + 0x8u, 4, gp[edx]);
        gp[ecx] = this->read(0x1740a9u, gp[ebx] + 0x128u, 4);
        this->store(0x1740afu, gp[ebx] + 0xf0u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x1740b7u, logic::globals::kDefaultClipNear, 4)));
        xmm[5] = _mm_add_ss(xmm[5], xmm[4]);
        gp[esi] = gp[ebx] + 0xb8u;
        this->store(0x1740c9u, gp[esp] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
        this->store(0x1740cfu, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
        this->store(0x1740d5u, gp[ebx] + 0xd4u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
        this->store(0x1740ddu, gp[ebx] + 0xf8u, 4, gp[eax]);
        this->store(0x1740e3u, gp[ebx] + 0xfcu, 4, gp[ecx]);
        this->store(0x1740e9u, gp[ebx] + 0xf4u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->call(0x1740f1u, 0x1740f6u, logic::kPrepareCameraPoseTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kPrepareCameraPoseTarget, 0x1740f1u); });

        set_low_byte(gp[eax], this->read(0x1740f6u, gp[ebx] + 0xb6u, 1));
        flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        xmm[1] = _mm_set_ss(as_f32(this->read(0x1740feu, gp[esp] + 0x28u, 4)));
        if (!flags.zf) {
            transformed = true;
            xmm[7] = _mm_set_ss(as_f32(this->read(0x17410au, gp[ebx] + 0x14cu, 4)));
            xmm[6] = _mm_set_ss(as_f32(this->read(0x174112u, logic::globals::kFloatOne, 4)));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x17411au, gp[esp] + 0x24u, 4)));
            xmm[2] = _mm_set_ss(as_f32(this->read(0x174120u, gp[esp] + 0x2cu, 4)));
            flags.scalar_compare(xmm[7], xmm[6], true);
            set_high_byte(gp[eax], flags.bits() | 2u);
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
            xmm[3] = xmm[0];
            xmm[4] = xmm[1];
            xmm[5] = xmm[2];
            if (flags.pf) {
                xmm[3] = xmm[7];
                xmm[4] = xmm[7];
                xmm[5] = xmm[7];
                xmm[3] = _mm_mul_ss(xmm[3], xmm[0]);
                xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
                xmm[5] = _mm_mul_ss(xmm[5], xmm[2]);
            }

            xmm[2] = _mm_set_ss(as_f32(this->read(0x17414du, gp[ebx] + 0x168u, 4)));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x174155u, gp[ebx] + 0x15cu, 4)));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x17415du, gp[ebx] + 0x16cu, 4)));
            xmm[7] = _mm_set_ss(as_f32(this->read(0x174165u, gp[ebx] + 0x14cu, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
            xmm[2] = _mm_mul_ss(xmm[2], xmm[5]);
            xmm[2] = _mm_add_ss(xmm[2], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x174179u, gp[ebx] + 0x150u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
            xmm[2] = _mm_add_ss(xmm[2], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x174189u, gp[ebx] + 0x160u, 4)));
            xmm[2] = _mm_add_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x174191u, gp[ebx] + 0x174u, 4))));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
            xmm[1] = _mm_mul_ss(xmm[1], xmm[5]);
            xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1741a5u, gp[ebx] + 0x154u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
            xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1741b5u, gp[ebx] + 0x170u, 4)));
            xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1741bdu, gp[ebx] + 0x178u, 4))));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[5]);
            xmm[5] = _mm_set_ss(as_f32(this->read(0x1741c9u, gp[ebx] + 0x164u, 4)));
            xmm[5] = _mm_mul_ss(xmm[5], xmm[4]);
            xmm[4] = _mm_set_ss(as_f32(this->read(0x1741d5u, gp[ebx] + 0x158u, 4)));
            flags.scalar_compare(xmm[7], xmm[6], true);
            xmm[0] = _mm_add_ss(xmm[0], xmm[5]);
            xmm[5] = _mm_set_ss(as_f32(this->read(0x1741e4u, gp[ebx] + 0xd4u, 4)));
            xmm[4] = _mm_mul_ss(xmm[4], xmm[3]);
            xmm[3] = _mm_set_ss(as_f32(this->read(0x1741f0u, gp[ebx] + 0xccu, 4)));
            set_high_byte(gp[eax], flags.bits() | 2u);
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
            xmm[0] = _mm_add_ss(xmm[0], xmm[4]);
            xmm[0] = _mm_add_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x174200u, gp[ebx] + 0x17cu, 4))));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x174208u, gp[ebx] + 0xd0u, 4)));
            this->store(0x174210u, gp[esp] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
            this->store(0x174216u, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            this->store(0x17421cu, gp[esp] + 0x2cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            if (flags.pf) {
                xmm[6] = xmm[7];
                xmm[6] = _mm_mul_ss(xmm[6], xmm[3]);
                xmm[3] = xmm[6];
                xmm[6] = xmm[7];
                xmm[6] = _mm_mul_ss(xmm[6], xmm[4]);
                xmm[4] = xmm[6];
                xmm[6] = xmm[7];
                xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
                xmm[5] = xmm[6];
            }

            xmm[6] = _mm_set_ss(as_f32(this->read(0x174242u, gp[ebx] + 0x168u, 4)));
            xmm[7] = _mm_set_ss(as_f32(this->read(0x17424au, gp[ebx] + 0x15cu, 4)));
            xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
            xmm[7] = _mm_mul_ss(xmm[7], xmm[4]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            xmm[7] = _mm_set_ss(as_f32(this->read(0x17425eu, gp[ebx] + 0x150u, 4)));
            xmm[7] = _mm_mul_ss(xmm[7], xmm[3]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            this->store(0x17426eu, gp[ebx] + 0xccu, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
            xmm[6] = _mm_set_ss(as_f32(this->read(0x174276u, gp[ebx] + 0x16cu, 4)));
            xmm[7] = _mm_set_ss(as_f32(this->read(0x17427eu, gp[ebx] + 0x160u, 4)));
            xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
            xmm[7] = _mm_mul_ss(xmm[7], xmm[4]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            xmm[7] = _mm_set_ss(as_f32(this->read(0x174292u, gp[ebx] + 0x154u, 4)));
            xmm[7] = _mm_mul_ss(xmm[7], xmm[3]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            this->store(0x1742a2u, gp[ebx] + 0xd0u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
            xmm[6] = _mm_set_ss(as_f32(this->read(0x1742aau, gp[ebx] + 0x170u, 4)));
            xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
            xmm[5] = _mm_set_ss(as_f32(this->read(0x1742b6u, gp[ebx] + 0x164u, 4)));
            xmm[5] = _mm_mul_ss(xmm[5], xmm[4]);
            xmm[4] = _mm_set_ss(as_f32(this->read(0x1742c2u, gp[ebx] + 0x158u, 4)));
            xmm[6] = _mm_add_ss(xmm[6], xmm[5]);
            xmm[4] = _mm_mul_ss(xmm[4], xmm[3]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[4]);
            this->store(0x1742d6u, gp[ebx] + 0xd4u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));

            xmm[6] = _mm_set_ss(as_f32(this->read(0x1742deu, gp[ebx] + 0x14cu, 4)));
            flags.scalar_compare(xmm[6], _mm_set_ss(as_f32(this->read(0x1742e6u, logic::globals::kFloatOne, 4))), true);
            xmm[3] = _mm_set_ss(as_f32(this->read(0x1742edu, gp[edi], 4)));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x1742f1u, gp[edi] + 0x4u, 4)));
            xmm[5] = _mm_set_ss(as_f32(this->read(0x1742f6u, gp[edi] + 0x8u, 4)));
            set_high_byte(gp[eax], flags.bits() | 2u);
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
            if (flags.pf) {
                xmm[3] = _mm_mul_ss(xmm[3], xmm[6]);
                xmm[4] = _mm_mul_ss(xmm[4], xmm[6]);
                xmm[5] = _mm_mul_ss(xmm[5], xmm[6]);
            }
            xmm[6] = _mm_set_ss(as_f32(this->read(0x17430du, gp[ebx] + 0x168u, 4)));
            xmm[7] = _mm_set_ss(as_f32(this->read(0x174315u, gp[ebx] + 0x15cu, 4)));
            xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
            xmm[7] = _mm_mul_ss(xmm[7], xmm[4]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            xmm[7] = _mm_set_ss(as_f32(this->read(0x174329u, gp[ebx] + 0x150u, 4)));
            xmm[7] = _mm_mul_ss(xmm[7], xmm[3]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            this->store(0x174339u, gp[edi], 4, bits_f32(_mm_cvtss_f32(xmm[6])));
            xmm[6] = _mm_set_ss(as_f32(this->read(0x17433du, gp[ebx] + 0x16cu, 4)));
            xmm[7] = _mm_set_ss(as_f32(this->read(0x174345u, gp[ebx] + 0x160u, 4)));
            xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
            xmm[7] = _mm_mul_ss(xmm[7], xmm[4]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            xmm[7] = _mm_set_ss(as_f32(this->read(0x174359u, gp[ebx] + 0x154u, 4)));
            xmm[7] = _mm_mul_ss(xmm[7], xmm[3]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            this->store(0x174369u, gp[edi] + 0x4u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
            xmm[6] = _mm_set_ss(as_f32(this->read(0x17436eu, gp[ebx] + 0x170u, 4)));
            xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
            xmm[5] = _mm_set_ss(as_f32(this->read(0x17437au, gp[ebx] + 0x164u, 4)));
            xmm[5] = _mm_mul_ss(xmm[5], xmm[4]);
            xmm[4] = _mm_set_ss(as_f32(this->read(0x174386u, gp[ebx] + 0x158u, 4)));
            xmm[6] = _mm_add_ss(xmm[6], xmm[5]);
            xmm[4] = _mm_mul_ss(xmm[4], xmm[3]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[4]);
            this->store(0x17439au, gp[edi] + 0x8u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));

            xmm[6] = _mm_set_ss(as_f32(this->read(0x17439fu, gp[ebx] + 0x14cu, 4)));
            flags.scalar_compare(xmm[6], _mm_set_ss(as_f32(this->read(0x1743a7u, logic::globals::kFloatOne, 4))), true);
            xmm[3] = _mm_set_ss(as_f32(this->read(0x1743aeu, gp[ebp], 4)));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x1743b3u, gp[ebp] + 0x4u, 4)));
            xmm[5] = _mm_set_ss(as_f32(this->read(0x1743b8u, gp[ebp] + 0x8u, 4)));
            set_high_byte(gp[eax], flags.bits() | 2u);
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
            if (flags.pf) {
                xmm[6] = _mm_mul_ss(xmm[6], xmm[3]);
                xmm[3] = xmm[6];
                xmm[6] = _mm_set_ss(as_f32(this->read(0x1743cau, gp[ebx] + 0x14cu, 4)));
                xmm[6] = _mm_mul_ss(xmm[6], xmm[4]);
                xmm[4] = xmm[6];
                xmm[6] = _mm_set_ss(as_f32(this->read(0x1743d9u, gp[ebx] + 0x14cu, 4)));
                xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
                xmm[5] = xmm[6];
            }
            xmm[6] = _mm_set_ss(as_f32(this->read(0x1743e8u, gp[ebx] + 0x168u, 4)));
            xmm[7] = _mm_set_ss(as_f32(this->read(0x1743f0u, gp[ebx] + 0x15cu, 4)));
            xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
            xmm[7] = _mm_mul_ss(xmm[7], xmm[4]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            xmm[7] = _mm_set_ss(as_f32(this->read(0x174404u, gp[ebx] + 0x150u, 4)));
            xmm[7] = _mm_mul_ss(xmm[7], xmm[3]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            this->store(0x174414u, gp[ebp], 4, bits_f32(_mm_cvtss_f32(xmm[6])));
            xmm[6] = _mm_set_ss(as_f32(this->read(0x174419u, gp[ebx] + 0x16cu, 4)));
            xmm[7] = _mm_set_ss(as_f32(this->read(0x174421u, gp[ebx] + 0x160u, 4)));
            xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
            xmm[7] = _mm_mul_ss(xmm[7], xmm[4]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            xmm[7] = _mm_set_ss(as_f32(this->read(0x174435u, gp[ebx] + 0x154u, 4)));
            xmm[7] = _mm_mul_ss(xmm[7], xmm[3]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
            this->store(0x174445u, gp[ebp] + 0x4u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
            xmm[6] = _mm_set_ss(as_f32(this->read(0x17444au, gp[ebx] + 0x170u, 4)));
            xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
            xmm[5] = _mm_set_ss(as_f32(this->read(0x174456u, gp[ebx] + 0x164u, 4)));
            xmm[5] = _mm_mul_ss(xmm[5], xmm[4]);
            xmm[4] = _mm_set_ss(as_f32(this->read(0x174462u, gp[ebx] + 0x158u, 4)));
            xmm[6] = _mm_add_ss(xmm[6], xmm[5]);
            xmm[4] = _mm_mul_ss(xmm[4], xmm[3]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[4]);
            this->store(0x174476u, gp[ebp] + 0x8u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));

            xmm[3] = _mm_set_ss(as_f32(this->read(0x17447bu, gp[ebx] + 0xccu, 4)));
            xmm[3] = _mm_add_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x174483u, gp[ebx] + 0x4cu, 4))));
            this->store(0x174488u, gp[ebx] + 0xccu, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
            xmm[3] = _mm_set_ss(as_f32(this->read(0x174490u, gp[ebx] + 0xd0u, 4)));
            xmm[3] = _mm_add_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x174498u, gp[ebx] + 0x50u, 4))));
            this->store(0x17449du, gp[ebx] + 0xd0u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
            xmm[3] = _mm_set_ss(as_f32(this->read(0x1744a5u, gp[ebx] + 0xd4u, 4)));
            xmm[3] = _mm_add_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x1744adu, gp[ebx] + 0x54u, 4))));
            this->store(0x1744b2u, gp[ebx] + 0xd4u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
        } else {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1744bcu, gp[esp] + 0x2cu, 4)));
            xmm[2] = _mm_set_ss(as_f32(this->read(0x1744c2u, gp[esp] + 0x24u, 4)));
        }

        flags.logic(this->read(0x1744c8u, gp[ebx] + 0x8u, 1) & 0x10u, 1);
        xmm[3] = _mm_set_ss(as_f32(this->read(0x1744ccu, gp[esp] + 0x10u, 4)));
        if (flags.zf) {
            flags.scalar_compare(xmm[3], _mm_set_ss(as_f32(this->read(0x1744d4u, logic::globals::kZeroThreshold, 4))), true);
            set_high_byte(gp[eax], flags.bits() | 2u);
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
            if (flags.pf) {
                bisected = true;
                this->push(0x1744e1u, logic::layout::kBisectStepBits);
                gp[edx] = gp[esp] + 0x14u;
                this->push(0x1744eau, gp[edx]);
                gp[eax] = gp[esp] + 0x2cu;
                this->push(0x1744efu, gp[eax]);
                gp[eax] = gp[ebp];
                gp[ecx] = gp[edi];
                this->call(0x1744f4u, 0x1744f9u, logic::kBisectCollisionTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kBisectCollisionTarget, 0x1744f4u); });
                xmm[0] = _mm_set_ss(as_f32(this->read(0x1744f9u, gp[esp] + 0x2cu, 4)));
                xmm[1] = _mm_set_ss(as_f32(this->read(0x1744ffu, gp[esp] + 0x28u, 4)));
                xmm[2] = _mm_set_ss(as_f32(this->read(0x174505u, gp[esp] + 0x24u, 4)));
                xmm[3] = _mm_set_ss(as_f32(this->read(0x17450bu, gp[esp] + 0x10u, 4)));
            }
        }

        xmm[4] = _mm_set_ss(as_f32(this->read(0x174511u, gp[edi], 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[3]);
        xmm[2] = _mm_sub_ss(xmm[2], xmm[4]);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x17451du, gp[ebx] + 0xdcu, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[3]);
        xmm[1] = _mm_sub_ss(xmm[1], xmm[4]);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x17452du, gp[ebx] + 0xe0u, 4)));
        xmm[4] = _mm_mul_ss(xmm[4], xmm[3]);
        xmm[3] = _mm_set_ss(as_f32(this->read(0x174539u, logic::globals::kWorldCoordMin, 4)));
        flags.scalar_compare(xmm[3], xmm[2], false);
        xmm[0] = _mm_sub_ss(xmm[0], xmm[4]);
        xmm[4] = _mm_set_ss(as_f32(this->read(0x174548u, logic::globals::kWorldCoordMax, 4)));
        this->store(0x174550u, gp[esi], 4, bits_f32(_mm_cvtss_f32(xmm[2])));
        this->store(0x174554u, gp[ebx] + 0xbcu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
        this->store(0x17455cu, gp[ebx] + 0xc0u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        gp[ebp] = this->pop(0x174564u);
        if (!flags.cf && !flags.zf) {
            xmm[2] = xmm[3];
        } else {
            flags.scalar_compare(xmm[2], xmm[4], false);
            if (!flags.cf && !flags.zf) {
                xmm[2] = xmm[4];
            }
        }

        flags.scalar_compare(xmm[3], xmm[1], false);
        this->store(0x174577u, gp[esi], 4, bits_f32(_mm_cvtss_f32(xmm[2])));
        if (!flags.cf && !flags.zf) {
            xmm[1] = xmm[3];
        } else {
            flags.scalar_compare(xmm[1], xmm[4], false);
            if (!flags.cf && !flags.zf) {
                xmm[1] = xmm[4];
            }
        }

        flags.scalar_compare(xmm[3], xmm[0], false);
        this->store(0x17458du, gp[ebx] + 0xbcu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
        if (!flags.cf && !flags.zf) {
            xmm[0] = xmm[3];
        } else {
            flags.scalar_compare(xmm[0], xmm[4], false);
            if (!flags.cf && !flags.zf) {
                xmm[0] = xmm[4];
            }
        }

        gp[edx] = gp[esi];
        gp[esi] = gp[esp] + 0x18u;
        this->store(0x1745aau, gp[ebx] + 0xc0u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        this->call(0x1745b2u, 0x1745b7u, logic::kResolveClusterLocationTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kResolveClusterLocationTarget, 0x1745b2u); });

        gp[esi] = this->read(0x1745b7u, gp[esp] + 0x1cu, 4);
        flags.minus(gp[esi] & 0xffffu, logic::layout::kInvalidCluster, 2);
        if (!flags.zf) {
            flags.minus(gp[esi] & 0xffffu, this->read(0x1745c1u, gp[ebx] + 0xc8u, 2), 2);
            if (!flags.zf) {
                gp[eax] = sign_ext16(gp[esi]);
                flags.logic(gp[eax] & gp[eax], 4);
                if (flags.sf == flags.of) {
                    gp[ecx] = this->read(0x1745d1u, logic::globals::kBspGlobalsPtr, 4);
                    flags.minus(gp[eax], this->read(0x1745d7u, gp[ecx] + 0x9cu, 4), 4);
                    if (flags.sf != flags.of) {
                        pvs_activated = true;
                        this->call(0x1745dfu, 0x1745e4u, logic::kActivateClusterPvsTarget,
                                   [&](auto &v) { dispatch_fn(v, logic::kActivateClusterPvsTarget, 0x1745dfu); });
                    }
                }
            }
            gp[edx] = this->read(0x1745e4u, gp[esp] + 0x18u, 4);
            this->store(0x1745e8u, gp[ebx] + 0xc4u, 4, gp[edx]);
            this->store(0x1745eeu, gp[ebx] + 0xc8u, 4, gp[esi]);
        }

        gp[ecx] = this->read(0x1745f4u, gp[esp] + 0x30u, 4);
        gp[eax] = flags.logic(gp[eax] | logic::layout::kInvalidIndex, 4);
        flags.minus(gp[ecx], logic::layout::kInvalidIndex, 4);
        if (!flags.zf) {
            gp[eax] = this->read(0x174600u, logic::globals::kPlayerSlotTablePtr, 4);
            gp[eax] = this->read(0x174605u, gp[eax] + 0xcu + gp[ecx] * 4u, 4);
        }
        gp[edx] = this->read(0x174609u, logic::globals::kPlayerDataArrayPtr, 4);
        gp[esi] = this->read(0x17460fu, gp[edx] + 0x44u, 4);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = flags.product(gp[eax], logic::layout::kPlayerRecordStride);
        gp[edx] = this->read(0x17461du, gp[eax] + gp[esi] + 0x2cu, 4);
        gp[eax] = flags.plus(gp[eax], gp[esi], 4);
        flags.minus(gp[edx], logic::layout::kInvalidIndex, 4);
        if (flags.zf) {
            flags.logic(this->read(0x174628u, gp[eax] + 0x2u, 1) & 0x8u, 1);
            if (flags.zf) {
                gp[edx] = sign_ext16(this->read(0x17462eu, logic::globals::kCurrentBspIndex, 2));
                gp[eax] = this->read(0x174635u, logic::globals::kClusterCachePtr, 4);
                flags.minus(this->read(0x17463au, gp[eax], 4), gp[edx], 4);
                if (flags.zf) {
                    gp[eax] = this->read(0x17463eu, gp[eax] + 0x4u + gp[ecx] * 4u, 4);
                    flags.logic(gp[eax] & gp[eax], 4);
                    if (flags.sf == flags.of) {
                        gp[ecx] = this->read(0x174646u, logic::globals::kBspGlobalsPtr, 4);
                        flags.minus(gp[eax], this->read(0x17464cu, gp[ecx] + 0x9cu, 4), 4);
                        if (flags.sf != flags.of) {
                            pvs_activated = true;
                            this->call(0x174654u, 0x174659u, logic::kActivateClusterPvsTarget,
                                       [&](auto &v) { dispatch_fn(v, logic::kActivateClusterPvsTarget, 0x174654u); });
                        }
                    }
                }
            }
        }

        fp.push(static_cast<long double>(std::bit_cast<double>(this->read64(0x174659u, logic::globals::kVerticalOffsetDouble))));
        fp.status &= ~0x200u;
        gp[edi] = this->pop(0x17465fu);
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        gp[esi] = this->pop(0x174662u);
        fp.push(ext(as_f32(this->read(0x174663u, logic::globals::kVerticalOffsetEpsilon, 4))));
        fp.status &= ~0x200u;
        fcomip_pop(fp.st(1));
        fp.st(0) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        if (!flags.cf && !flags.zf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x17466fu, gp[ebx] + 0xc0u, 4)));
            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x174677u, logic::globals::kMaxRadius, 4))));
            this->store(0x17467fu, gp[ebx] + 0xc0u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        }

        gp[ebx] = this->pop(0x174687u);
        gp[esp] = flags.plus(gp[esp], 0x20u, 4);
        this->ret(0x17468bu, 4u);
        this->publish(0x17468bu);

        if (transformed) {
            return pvs_activated ? Outcome::transformed_with_pvs : Outcome::transformed_no_pvs;
        }
        return bisected ? Outcome::direct_bisected : Outcome::direct_no_bisect;
    }

    void run() { this->reached(unsigned(resolve_camera_collision_and_pvs())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, logic::kEntryAddress, logic::kMaxSiteAddress,
        reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>{v, c, t, dispatch};
        });
}

} // namespace halo2::native_campaign_camera_resolve_camera_collision_and_pvs_detail

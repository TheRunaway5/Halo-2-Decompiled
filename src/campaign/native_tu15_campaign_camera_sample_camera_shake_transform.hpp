#pragma once
// Boundary adapter for campaign camera shake random transform sampling (157010).
// ABI: custom(ecx=out_transform_ptr, [esp+4]=translation_amp, [esp+8]=rotation_amp), RET 8.
#include "campaign/native_tu15_campaign_camera_sample_camera_shake_transform_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_sample_camera_shake_transform_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_sample_camera_shake_transform;
using Outcome = logic::campaign_camera_sample_camera_shake_transform::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_SAMPLE_CAMERA_SHAKE_TRANSFORM");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_SAMPLE_CAMERA_SHAKE_TRANSFORM");
    return v;
}
enum Branch : unsigned {
    no_shake,
    rotation_only,
    translation_only,
    rotation_and_translation,
    branch_count,
};
static_assert(unsigned(Outcome::rotation_and_translation) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera sample camera shake transform"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }
    static void set_high_byte(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8);
    }

    Outcome sample_camera_shake_transform() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        xmm[1] = _mm_set_ss(as_f32(this->read(0x157010u, gp[esp] + 0x8u, 4)));
        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        gp[edx] = this->read(0x157019u, logic::globals::kRandomSeedGlobalsPtr, 4);
        gp[esp] = flags.minus(gp[esp], 0x1cu, 4);
        flags.scalar_compare(xmm[1], xmm[0], true);
        set_high_byte(gp[eax], flags.bits() | 2u);
        flags.logic(((gp[eax] >> 8) & 0xffu) & 0x44u, 1);

        const bool did_rot = flags.pf;
        if (did_rot) {
            fp.push(static_cast<long double>(as_f32(this->read(0x15702fu, gp[esp] + 0x24u, 4))));
            fp.status &= ~0x200u;
            gp[eax] = this->read(0x157033u, gp[edx] + logic::layout::kRandomSeedOffset, 4);
            {
                std::uint16_t st = 0;
                fp.st(0) = native_tu15_x87::fsin(fp.st(0), st);
                fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
            }
            gp[eax] = flags.product(gp[eax], logic::layout::kLcgMultiplier);
            gp[eax] = flags.plus(gp[eax], logic::layout::kLcgIncrement, 4);
            this->store(0x157043u, gp[edx] + logic::layout::kRandomSeedOffset, 4, gp[eax]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x157046u, logic::globals::kFloatOne, 4)));
            gp[eax] = flags.right(gp[eax], 0x10u, 4, false);
            this->push(0x157051u, gp[esi]);
            xmm[2] = xmm[0];
            gp[eax] = flags.product(gp[eax], logic::layout::kUnitSphereTableCount);
            this->store(0x15705bu, gp[esp] + 0x4u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            gp[eax] = flags.right(gp[eax], 0x10u, 4, false);
            fp.push(static_cast<long double>(as_f32(this->read(0x157062u, gp[esp] + 0x28u, 4))));
            fp.status &= ~0x200u;
            gp[eax] = sign_ext16(gp[eax]);
            {
                std::uint16_t st = 0;
                fp.st(0) = native_tu15_x87::fcos(fp.st(0), st);
                fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
            }
            gp[eax] = gp[eax] + gp[eax] * 2u;
            gp[eax] = logic::globals::kUnitSphereTableBase + gp[eax] * 4u;
            gp[esi] = this->read(0x157075u, gp[eax] + 0x0u, 4);
            this->store(0x157077u, gp[esp] + 0x8u, 4, gp[esi]);
            gp[esi] = this->read(0x15707bu, gp[eax] + 0x4u, 4);
            xmm[6] = _mm_set_ss(as_f32(this->read(0x15707eu, gp[esp] + 0x8u, 4)));
            gp[eax] = this->read(0x157084u, gp[eax] + 0x8u, 4);
            xmm[1] = xmm[6];
            xmm[1] = _mm_mul_ss(xmm[1], xmm[6]);
            xmm[2] = _mm_sub_ss(xmm[2], xmm[1]);
            this->store(0x157092u, gp[esp] + 0xcu, 4, gp[esi]);
            xmm[3] = _mm_set_ss(as_f32(this->read(0x157096u, gp[esp] + 0xcu, 4)));
            this->store(0x15709cu, gp[esp] + 0x10u, 4, gp[eax]);
            xmm[5] = _mm_set_ss(as_f32(this->read(0x1570a0u, gp[esp] + 0x10u, 4)));
            xmm[4] = xmm[5];
            xmm[4] = _mm_mul_ss(xmm[4], xmm[5]);
            xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x1570adu, gp[esp] + 0x4u, 4))));
            xmm[3] = _mm_mul_ss(xmm[3], xmm[3]);
            this->store(0x1570b7u, gp[ecx] + 0x0u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x1570bbu, gp[esp] + 0x28u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            xmm[7] = _mm_set_ss(as_f32(this->read(0x1570bfu, gp[esp] + 0x28u, 4)));
            fp.push(static_cast<long double>(as_f32(this->read(0x1570c5u, gp[esp] + 0x8u, 4))));
            fp.status &= ~0x200u;
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x1570c9u, gp[esp] + 0x4u, 4))));
            xmm[2] = _mm_mul_ss(xmm[2], xmm[7]);
            xmm[2] = _mm_add_ss(xmm[2], xmm[1]);
            this->store(0x1570d5u, gp[ecx] + 0x4u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
            xmm[2] = xmm[0];
            this->store(0x1570ddu, gp[esp] + 0x14u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            fp.push(static_cast<long double>(as_f32(this->read(0x1570e1u, gp[esp] + 0xcu, 4))));
            fp.status &= ~0x200u;
            xmm[2] = _mm_sub_ss(xmm[2], xmm[7]);
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x1570e9u, gp[esp] + 0x4u, 4))));
            xmm[1] = xmm[2];
            xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x1570f0u, gp[esp] + 0x10u, 4))));
            xmm[1] = _mm_mul_ss(xmm[1], xmm[6]);
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1570fau, gp[esp] + 0xcu, 4))));
            this->store(0x157100u, gp[esp] + 0x18u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            xmm[7] = xmm[1];
            xmm[1] = _mm_add_ss(xmm[1], xmm[5]);
            this->store(0x15710bu, gp[ecx] + 0x8u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            xmm[1] = xmm[0];
            xmm[1] = _mm_sub_ss(xmm[1], xmm[3]);
            xmm[7] = _mm_sub_ss(xmm[7], xmm[5]);
            xmm[5] = _mm_set_ss(as_f32(this->read(0x15711bu, gp[esp] + 0x28u, 4)));
            xmm[1] = _mm_mul_ss(xmm[1], xmm[5]);
            xmm[1] = _mm_add_ss(xmm[1], xmm[3]);
            xmm[3] = _mm_set_ss(as_f32(this->read(0x157129u, gp[esp] + 0x18u, 4)));
            this->store(0x15712fu, gp[ecx] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            xmm[1] = xmm[2];
            xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x157137u, gp[esp] + 0xcu, 4))));
            xmm[1] = _mm_mul_ss(xmm[1], xmm[6]);
            xmm[6] = xmm[1];
            xmm[0] = _mm_sub_ss(xmm[0], xmm[4]);
            xmm[1] = _mm_sub_ss(xmm[1], xmm[3]);
            xmm[0] = _mm_mul_ss(xmm[0], xmm[5]);
            xmm[6] = _mm_add_ss(xmm[6], xmm[3]);
            this->store(0x157154u, gp[ecx] + 0xcu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            xmm[0] = _mm_add_ss(xmm[0], xmm[4]);
            this->store(0x15715du, gp[ecx] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
            this->store(0x157162u, gp[ecx] + 0x1cu, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
            this->store(0x157167u, gp[ecx] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            xmm[1] = xmm[2];
            xmm[0] = _mm_set_ss(as_f32(this->read(0x15716fu, gp[esp] + 0x14u, 4)));
            xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
            xmm[2] = _mm_add_ss(xmm[2], xmm[0]);
            xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
            this->store(0x157180u, gp[ecx] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            this->store(0x157185u, gp[ecx] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
            this->store(0x15718au, gp[ecx] + 0x30u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x15718fu, gp[ecx] + 0x2cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x157194u, gp[ecx] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            gp[esi] = this->pop(0x157199u);
        }

        xmm[1] = _mm_set_ss(as_f32(this->read(0x15719au, gp[esp] + 0x20u, 4)));
        flags.scalar_compare(xmm[1], xmm[0], true);
        set_high_byte(gp[eax], flags.bits() | 2u);
        flags.logic(((gp[eax] >> 8) & 0xffu) & 0x44u, 1);

        const bool did_trans = flags.pf;
        if (did_trans) {
            gp[eax] = this->read(0x1571a9u, gp[edx] + logic::layout::kRandomSeedOffset, 4);
            gp[eax] = flags.product(gp[eax], logic::layout::kLcgMultiplier);
            gp[eax] = flags.plus(gp[eax], logic::layout::kLcgIncrement, 4);
            this->store(0x1571b7u, gp[edx] + logic::layout::kRandomSeedOffset, 4, gp[eax]);
            gp[eax] = flags.right(gp[eax], 0x10u, 4, false);
            gp[eax] = flags.product(gp[eax], logic::layout::kUnitSphereTableCount);
            gp[eax] = flags.right(gp[eax], 0x10u, 4, false);
            gp[eax] = sign_ext16(gp[eax]);
            gp[edx] = gp[eax] + gp[eax] * 2u;
            gp[eax] = logic::globals::kUnitSphereTableBase + gp[edx] * 4u;
            gp[edx] = this->read(0x1571d3u, gp[eax] + 0x0u, 4);
            this->store(0x1571d5u, gp[esp] + 0x4u, 4, gp[edx]);
            gp[edx] = this->read(0x1571d9u, gp[eax] + 0x4u, 4);
            gp[eax] = this->read(0x1571dcu, gp[eax] + 0x8u, 4);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1571dfu, gp[esp] + 0x4u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
            this->store(0x1571e9u, gp[ecx] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x1571eeu, gp[esp] + 0x8u, 4, gp[edx]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1571f2u, gp[esp] + 0x8u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
            this->store(0x1571fcu, gp[ecx] + 0x2cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            this->store(0x157201u, gp[esp] + 0xcu, 4, gp[eax]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x157205u, gp[esp] + 0xcu, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
            this->store(0x15720fu, gp[ecx] + 0x30u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
        }

        gp[esp] = flags.plus(gp[esp], 0x1cu, 4);
        this->ret(0x157217u, 8u);
        this->publish(0x157217u);
        if (did_rot && did_trans) return Outcome::rotation_and_translation;
        if (did_rot) return Outcome::rotation_only;
        if (did_trans) return Outcome::translation_only;
        return Outcome::no_shake;
    }
    void run() { this->reached(unsigned(sample_camera_shake_transform())); }
};

template<class State, class Reference>
bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x157010u, 0x157217u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_campaign_camera_sample_camera_shake_transform_detail

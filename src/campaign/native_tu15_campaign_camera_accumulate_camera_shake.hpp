#pragma once
// Boundary adapter for campaign camera shake accumulation (157220).
// ABI: stdcall(uint32 player_index, transform *in_out_xform), RET 8.
#include "campaign/native_tu15_campaign_camera_accumulate_camera_shake_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_accumulate_camera_shake_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_accumulate_camera_shake;
using Outcome = logic::campaign_camera_accumulate_camera_shake::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_ACCUMULATE_CAMERA_SHAKE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_ACCUMULATE_CAMERA_SHAKE");
    return v;
}
enum Branch : unsigned {
    invalid_player,
    applied_global_shake,
    applied_no_per_player_shake,
    applied_per_player_shake,
    branch_count,
};
static_assert(unsigned(Outcome::applied_per_player_shake) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera accumulate camera shake"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::int32_t as_i32(std::uint32_t v) { return std::bit_cast<std::int32_t>(v); }
    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff0000u) | (v & 0xffffu);
    }

    Outcome finish_multiply_and_exit(Outcome outcome) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x157881u, gp[esp] + 0xb0u, 4);
        this->push(0x157888u, gp[ecx]);
        this->call(0x157889u, 0x15788eu, logic::kMultiplyMatrixTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kMultiplyMatrixTarget, 0x157889u); });
        gp[edi] = this->pop(0x15788eu);
        gp[esi] = this->pop(0x15788fu);
        gp[ebx] = this->pop(0x157890u);
        gp[ebp] = this->pop(0x157891u);
        gp[esp] = flags.plus(gp[esp], 0x98u, 4);
        this->ret(0x157898u, 8u);
        this->publish(0x157898u);
        return outcome;
    }

    Outcome accumulate_camera_shake() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[esp] = flags.minus(gp[esp], 0x98u, 4);
        this->push(0x157226u, gp[ebp]);
        gp[ebp] = this->read(0x157227u, gp[esp] + 0xa0u, 4);
        flags.minus(gp[ebp], logic::layout::kInvalidPlayer, 4);
        if (flags.zf) {
            gp[ebp] = this->pop(0x157891u);
            gp[esp] = flags.plus(gp[esp], 0x98u, 4);
            this->ret(0x157898u, 8u);
            this->publish(0x157898u);
            return Outcome::invalid_player;
        }

        gp[edx] = this->read(0x157237u, logic::globals::kCameraShakeGlobalsPtr, 4);
        this->push(0x15723du, gp[ebx]);
        gp[ebx] = this->read(0x15723eu, gp[edx] + 0x28u, 4);
        flags.logic((gp[ebx] & 0xffu) & 1u, 1);
        this->push(0x157244u, gp[esi]);
        this->push(0x157245u, gp[edi]);
        if (!flags.zf) {
            set_low_word(gp[eax], this->read(0x15724cu, gp[edx] + 0x24u, 2));
            flags.logic((gp[eax] & 0xffffu) & (gp[eax] & 0xffffu), 2);
            gp[esi] = this->read(0x157253u, logic::globals::kIdentityTransformPtr, 4);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x157259u, gp[edx] + 0x20u, 4)));
            gp[ecx] = logic::layout::kTransformDwordCount;
            gp[edi] = gp[esp] + 0x1cu;
            this->store(0x157267u, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            while (gp[ecx]) {
                const std::uint32_t x = this->read(0x15726du, gp[esi], 4);
                this->store(0x15726du, gp[edi], 4, x);
                const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
                gp[esi] += delta;
                gp[edi] += delta;
                --gp[ecx];
            }
            if (!flags.zf && (flags.sf == flags.of)) {
                flags.logic((gp[ebx] & 0xffu) & 2u, 1);
                gp[ecx] = sign_ext16(this->read(0x157274u, gp[edx] + 0x26u, 2));
                gp[eax] = sign_ext16(gp[eax]);
                if (!flags.zf) {
                    xmm[1] = _mm_cvtsi32_ss(xmm[1], as_i32(gp[eax]));
                    xmm[2] = _mm_cvtsi32_ss(xmm[2], as_i32(gp[ecx]));
                    xmm[1] = _mm_div_ss(xmm[1], xmm[2]);
                    xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                    this->store(0x15728du, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                    xmm[0] = xmm[1];
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x157296u, logic::globals::kFloatOne, 4)));
                } else {
                    xmm[1] = _mm_cvtsi32_ss(xmm[1], as_i32(gp[ecx]));
                    xmm[2] = _mm_cvtsi32_ss(xmm[2], as_i32(gp[eax]));
                    xmm[2] = _mm_div_ss(xmm[2], xmm[1]);
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x1572bau, logic::globals::kFloatOne, 4)));
                    xmm[3] = xmm[1];
                    xmm[3] = _mm_sub_ss(xmm[3], xmm[2]);
                    xmm[3] = _mm_mul_ss(xmm[3], xmm[0]);
                    this->store(0x1572cdu, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
                    xmm[0] = xmm[3];
                }
            } else {
                xmm[1] = _mm_set_ss(as_f32(this->read(0x157296u, logic::globals::kFloatOne, 4)));
            }

            xmm[2] = _mm_xor_ps(xmm[2], xmm[2]);
            flags.scalar_compare(xmm[2], xmm[0], false);
            if (!flags.cf && !flags.zf) {
                this->store(0x1572a6u, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                xmm[0] = _mm_set_ss(as_f32(this->read(0x1572e3u, gp[esp] + 0x10u, 4)));
            } else {
                flags.scalar_compare(xmm[0], xmm[1], false);
                if (!flags.cf && !flags.zf) {
                    this->store(0x1572ddu, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x1572e3u, gp[esp] + 0x10u, 4)));
                }
            }

            gp[ecx] = this->read(0x1572e9u, logic::globals::kRandomSeedGlobalsPtr, 4);
            gp[eax] = this->read(0x1572efu, logic::globals::kRumbleGlobalsPtr, 4);
            this->store(0x1572f4u, gp[eax] + 0x228u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            gp[eax] = this->read(0x1572fcu, gp[ecx] + 0x4u, 4);
            gp[eax] = flags.product(gp[eax], logic::layout::kLcgMultiplier);
            gp[eax] = flags.plus(gp[eax], logic::layout::kLcgIncrement, 4);
            this->store(0x15730au, gp[ecx] + 0x4u, 4, gp[eax]);
            gp[eax] = flags.product(gp[eax], logic::layout::kLcgMultiplier);
            xmm[2] = _mm_set_ss(as_f32(this->read(0x157313u, logic::globals::kInvUint16Scale, 4)));
            xmm[3] = _mm_set_ss(as_f32(this->read(0x15731bu, logic::globals::kFloatTwo, 4)));
            gp[eax] = flags.plus(gp[eax], logic::layout::kLcgIncrement, 4);
            this->store(0x157328u, gp[ecx] + 0x4u, 4, gp[eax]);
            gp[eax] = flags.product(gp[eax], logic::layout::kLcgMultiplier);
            gp[eax] = flags.plus(gp[eax], logic::layout::kLcgIncrement, 4);
            this->store(0x157336u, gp[ecx] + 0x4u, 4, gp[eax]);
            gp[esi] = this->read(0x157339u, gp[ecx] + 0x6u, 2);
            xmm[4] = _mm_cvtsi32_ss(xmm[4], as_i32(gp[esi]));
            gp[esi] = this->read(0x157341u, gp[ecx] + 0x6u, 2);
            xmm[4] = _mm_mul_ss(xmm[4], xmm[2]);
            xmm[4] = _mm_mul_ss(xmm[4], xmm[3]);
            xmm[4] = _mm_sub_ss(xmm[4], xmm[1]);
            xmm[4] = _mm_mul_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x157351u, gp[edx] + 0x1cu, 4))));
            xmm[4] = _mm_mul_ss(xmm[4], xmm[0]);
            gp[esp] = flags.minus(gp[esp], 0xcu, 4);
            this->store(0x15735du, gp[esp] + 0x8u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
            xmm[4] = _mm_cvtsi32_ss(xmm[4], as_i32(gp[esi]));
            xmm[4] = _mm_mul_ss(xmm[4], xmm[2]);
            xmm[4] = _mm_mul_ss(xmm[4], xmm[3]);
            gp[eax] = flags.right(gp[eax], 0x10u, 4, false);
            flags.logic(gp[eax] & gp[eax], 4);
            xmm[4] = _mm_sub_ss(xmm[4], xmm[1]);
            xmm[4] = _mm_mul_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x157378u, gp[edx] + 0x18u, 4))));
            this->store(0x15737du, gp[esp] + 0x24u, 4, gp[eax]);
            fp.push(static_cast<long double>(as_i32(this->read(0x157381u, gp[esp] + 0x24u, 4))));
            fp.status &= ~0x200u;
            xmm[4] = _mm_mul_ss(xmm[4], xmm[0]);
            this->store(0x157389u, gp[esp] + 0x4u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
            if (flags.sf != flags.of) {
                fp.st(0) = physics_step_detail::add(fp.st(0), static_cast<long double>(as_f32(this->read(0x157391u, logic::globals::kUint32SignBias, 4))));
            }
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x157397u, logic::globals::kInvUint16Scale, 4))));
            gp[eax] = gp[esp] + 0x28u;
            fp.st(0) = physics_step_detail::add(fp.st(0), fp.st(0));
            fp.st(0) = physics_step_detail::sub(fp.st(0), static_cast<long double>(as_f32(this->read(0x1573a3u, logic::globals::kFloatOne, 4))));
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x1573a9u, gp[edx] + 0x14u, 4))));
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x1573acu, gp[esp] + 0x1cu, 4))));
            this->store(0x1573b0u, gp[esp] + 0x0u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            this->call(0x1573b3u, 0x1573b8u, logic::kEulerToMatrixTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kEulerToMatrixTarget, 0x1573b3u); });

            gp[eax] = this->read(0x1573b8u, gp[ecx] + 0x4u, 4);
            gp[eax] = flags.product(gp[eax], logic::layout::kLcgMultiplier);
            gp[eax] = flags.plus(gp[eax], logic::layout::kLcgIncrement, 4);
            this->store(0x1573c6u, gp[ecx] + 0x4u, 4, gp[eax]);
            gp[eax] = flags.product(gp[eax], logic::layout::kLcgMultiplier);
            xmm[2] = _mm_set_ss(as_f32(this->read(0x1573cfu, logic::globals::kInvUint16Scale, 4)));
            xmm[3] = _mm_set_ss(as_f32(this->read(0x1573d7u, logic::globals::kFloatTwo, 4)));
            xmm[5] = _mm_set_ss(as_f32(this->read(0x1573dfu, logic::globals::kFloatOne, 4)));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x1573e7u, gp[esp] + 0x10u, 4)));
            gp[eax] = flags.plus(gp[eax], logic::layout::kLcgIncrement, 4);
            this->store(0x1573f2u, gp[ecx] + 0x4u, 4, gp[eax]);
            gp[eax] = flags.product(gp[eax], logic::layout::kLcgMultiplier);
            gp[eax] = flags.plus(gp[eax], logic::layout::kLcgIncrement, 4);
            this->store(0x157400u, gp[ecx] + 0x4u, 4, gp[eax]);
            gp[esi] = this->read(0x157403u, gp[ecx] + 0x6u, 2);
            gp[ecx] = this->read(0x157407u, gp[ecx] + 0x6u, 2);
            xmm[0] = _mm_cvtsi32_ss(xmm[0], as_i32(gp[esi]));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[2]);
            xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
            xmm[1] = _mm_cvtsi32_ss(xmm[1], as_i32(gp[ecx]));
            xmm[1] = _mm_mul_ss(xmm[1], xmm[2]);
            xmm[1] = _mm_mul_ss(xmm[1], xmm[3]);
            gp[eax] = flags.right(gp[eax], 0x10u, 4, false);
            flags.logic(gp[eax] & gp[eax], 4);
            xmm[0] = _mm_sub_ss(xmm[0], xmm[5]);
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x15742cu, gp[edx] + 0x10u, 4))));
            xmm[1] = _mm_sub_ss(xmm[1], xmm[5]);
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x157435u, gp[edx] + 0x8u, 4))));
            this->store(0x15743au, gp[esp] + 0x18u, 4, gp[eax]);
            fp.push(static_cast<long double>(as_i32(this->read(0x15743eu, gp[esp] + 0x18u, 4))));
            fp.status &= ~0x200u;
            xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
            xmm[1] = _mm_mul_ss(xmm[1], xmm[4]);
            if (flags.sf != flags.of) {
                fp.st(0) = physics_step_detail::add(fp.st(0), static_cast<long double>(as_f32(this->read(0x15744cu, logic::globals::kUint32SignBias, 4))));
            }
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x157452u, logic::globals::kInvUint16Scale, 4))));
            this->store(0x157458u, gp[esp] + 0x48u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            this->store(0x15745eu, gp[esp] + 0x4cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            fp.st(0) = physics_step_detail::add(fp.st(0), fp.st(0));
            fp.st(0) = physics_step_detail::sub(fp.st(0), static_cast<long double>(as_f32(this->read(0x157466u, logic::globals::kFloatOne, 4))));
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x15746cu, gp[edx] + 0xcu, 4))));
            gp[edx] = gp[esp] + 0x1cu;
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x157473u, gp[esp] + 0x10u, 4))));
            this->store(0x157477u, gp[esp] + 0x44u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            return finish_multiply_and_exit(Outcome::applied_global_shake);
        }

        gp[eax] = gp[ebp] + gp[ebp] * 4u;
        gp[eax] = flags.shift(gp[eax], 5u, 4);
        gp[ebx] = gp[eax] + gp[edx] + 0x30u;
        set_low_word(gp[eax], this->read(0x15748bu, gp[ebx] + 0x80u, 2));
        flags.logic((gp[eax] & 0xffffu) & (gp[eax] & 0xffffu), 2);
        set_low_byte(gp[ecx], 2u);
        bool do_impulse = (!flags.zf && (flags.sf == flags.of));
        if (!do_impulse) {
            flags.logic(this->read(0x157499u, gp[ebx] + 0x88u, 1) & (gp[ecx] & 0xffu), 1);
            do_impulse = !flags.zf;
        }
        bool any_per_player = false;
        if (do_impulse) {
            any_per_player = true;
            flags.logic(this->read(0x1574a5u, gp[ebx] + 0x88u, 1) & (gp[ecx] & 0xffu), 1);
            if (!flags.zf) {
                xmm[6] = _mm_set_ss(as_f32(this->read(0x1574adu, logic::globals::kFloatOne, 4)));
                this->store(0x1574b5u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
            } else {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x1574bdu, gp[ebx] + 0x38u, 4)));
                gp[ecx] = sign_ext16(gp[eax]);
                xmm[1] = xmm[0];
                xmm[2] = _mm_cvtsi32_ss(xmm[2], as_i32(gp[ecx]));
                xmm[1] = _mm_sub_ss(xmm[1], xmm[2]);
                xmm[2] = _mm_set_ss(as_f32(this->read(0x1574d0u, gp[ebx] + 0x9cu, 4)));
                xmm[1] = _mm_div_ss(xmm[1], xmm[0]);
                xmm[0] = _mm_set_ss(as_f32(this->read(0x1574dcu, logic::globals::kFloatOne, 4)));
                gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                set_low_word(gp[eax], this->read(0x1574e6u, gp[ebx] + 0x3cu, 2));
                this->store(0x1574eau, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);
                this->call(0x1574f4u, 0x1574f9u, logic::kEvalFalloffCurveTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kEvalFalloffCurveTarget, 0x1574f4u); });
                xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1574f9u, gp[esp] + 0x18u, 4))));
                xmm[6] = _mm_set_ss(as_f32(this->read(0x1574ffu, logic::globals::kFloatOne, 4)));
                this->store(0x157507u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            }

            fp.push(static_cast<long double>(as_f32(this->read(0x15750du, gp[esp] + 0x14u, 4))));
            fp.status &= ~0x200u;
            gp[eax] = this->read(0x157511u, logic::globals::kDefaultUpPtr, 4);
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x157516u, gp[ebx] + 0x40u, 4))));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x157519u, gp[eax] + 0x4u, 4)));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x15751eu, gp[eax] + 0x8u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x157523u, gp[ebx] + 0x4u, 4))));
            fp.push(fp.st(0));
            fp.status &= ~0x200u;
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x15752au, gp[ebx] + 0x8u, 4))));
            {
                std::uint16_t st = 0;
                fp.st(0) = native_tu15_x87::fsin(fp.st(0), st);
                fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
            }
            xmm[3] = _mm_set_ss(as_f32(this->read(0x157531u, gp[eax] + 0x0u, 4)));
            xmm[2] = _mm_set_ss(as_f32(this->read(0x157535u, gp[ebx] + 0x0u, 4)));
            xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x157539u, gp[eax] + 0x8u, 4))));
            xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x15753eu, gp[ebx] + 0x4u, 4))));
            xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x157547u, gp[ebx] + 0x8u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x15754cu, gp[eax] + 0x0u, 4))));
            xmm[2] = _mm_sub_ss(xmm[2], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x157554u, gp[ebx] + 0x0u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x157558u, gp[eax] + 0x4u, 4))));
            xmm[3] = _mm_sub_ss(xmm[3], xmm[0]);
            xmm[4] = xmm[2];
            xmm[4] = _mm_mul_ss(xmm[4], xmm[2]);
            this->store(0x157568u, gp[esp] + 0x60u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
            xmm[4] = xmm[3];
            xmm[4] = _mm_mul_ss(xmm[4], xmm[3]);
            this->store(0x157575u, gp[esp] + 0x64u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
            xmm[0] = xmm[1];
            xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
            xmm[5] = xmm[6];
            xmm[5] = _mm_sub_ss(xmm[5], xmm[0]);
            this->store(0x157589u, gp[esp] + 0x50u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            xmm[7] = xmm[3];
            this->store(0x157592u, gp[esp] + 0x54u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
            this->store(0x157598u, gp[esp] + 0x1cu, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
            this->store(0x15759eu, gp[esp] + 0x10u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            xmm[7] = _mm_mul_ss(xmm[7], _mm_set_ss(as_f32(this->read(0x1575a2u, gp[esp] + 0x10u, 4))));
            {
                std::uint16_t st = 0;
                fp.st(0) = native_tu15_x87::fcos(fp.st(0), st);
                fp.status = std::uint16_t((fp.status & ~0x600u) | (st & 0x600u));
            }
            this->store(0x1575aau, gp[esp] + 0x18u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            xmm[4] = _mm_set_ss(as_f32(this->read(0x1575aeu, gp[esp] + 0x18u, 4)));
            fp.push(static_cast<long double>(as_f32(this->read(0x1575b4u, gp[esp] + 0x10u, 4))));
            fp.status &= ~0x200u;
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x1575b8u, gp[esp] + 0x50u, 4))));
            xmm[5] = _mm_mul_ss(xmm[5], xmm[4]);
            xmm[5] = _mm_add_ss(xmm[5], xmm[0]);
            this->store(0x1575c4u, gp[esp] + 0x20u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
            xmm[5] = xmm[6];
            this->store(0x1575cdu, gp[esp] + 0x68u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            fp.push(static_cast<long double>(as_f32(this->read(0x1575d1u, gp[esp] + 0x54u, 4))));
            fp.status &= ~0x200u;
            xmm[5] = _mm_sub_ss(xmm[5], xmm[4]);
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x1575d9u, gp[esp] + 0x10u, 4))));
            xmm[4] = xmm[5];
            xmm[4] = _mm_mul_ss(xmm[4], xmm[2]);
            xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
            xmm[0] = xmm[4];
            this->store(0x1575ebu, gp[esp] + 0x6cu, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            xmm[0] = _mm_sub_ss(xmm[0], xmm[7]);
            xmm[4] = _mm_add_ss(xmm[4], xmm[7]);
            this->store(0x1575f7u, gp[esp] + 0x2cu, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1575fdu, gp[esp] + 0x60u, 4)));
            xmm[7] = xmm[6];
            xmm[7] = _mm_sub_ss(xmm[7], xmm[0]);
            xmm[5] = _mm_mul_ss(xmm[5], xmm[3]);
            this->store(0x15760eu, gp[esp] + 0x24u, 4, bits_f32(_mm_cvtss_f32(xmm[4])));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x157614u, gp[esp] + 0x18u, 4)));
            xmm[7] = _mm_mul_ss(xmm[7], xmm[4]);
            xmm[7] = _mm_add_ss(xmm[7], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x157622u, gp[esp] + 0x6cu, 4)));
            xmm[3] = xmm[5];
            xmm[3] = _mm_mul_ss(xmm[3], xmm[1]);
            xmm[1] = xmm[3];
            xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
            xmm[3] = _mm_sub_ss(xmm[3], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x15763au, gp[esp] + 0x64u, 4)));
            xmm[6] = _mm_sub_ss(xmm[6], xmm[0]);
            this->store(0x157644u, gp[esp] + 0x30u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
            this->store(0x15764au, gp[esp] + 0x38u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            this->store(0x157650u, gp[esp] + 0x28u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
            xmm[6] = _mm_mul_ss(xmm[6], xmm[4]);
            xmm[3] = _mm_set_ss(as_f32(this->read(0x15765au, gp[ebx] + 0x4u, 4)));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x15765fu, gp[ebx] + 0x8u, 4)));
            gp[ecx] = this->read(0x157664u, gp[esp] + 0xb0u, 4);
            xmm[5] = _mm_mul_ss(xmm[5], xmm[2]);
            xmm[2] = _mm_set_ss(as_f32(this->read(0x15766fu, gp[ebx] + 0x0u, 4)));
            xmm[6] = _mm_add_ss(xmm[6], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x157677u, gp[esp] + 0x68u, 4)));
            xmm[1] = xmm[5];
            xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
            this->store(0x157684u, gp[esp] + 0x3cu, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x15768au, gp[ebx] + 0x44u, 4)));
            xmm[5] = _mm_add_ss(xmm[5], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x157693u, gp[esp] + 0x14u, 4)));
            xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
            xmm[2] = _mm_mul_ss(xmm[2], xmm[1]);
            xmm[3] = _mm_mul_ss(xmm[3], xmm[1]);
            xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x1576a9u, gp[ebx] + 0xcu, 4)));
            xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
            xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
            this->store(0x1576b6u, gp[esp] + 0x44u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x1576bcu, gp[ebx] + 0x10u, 4)));
            xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
            xmm[1] = _mm_add_ss(xmm[1], xmm[3]);
            this->store(0x1576c9u, gp[esp] + 0x48u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x1576cfu, gp[ebx] + 0x14u, 4)));
            xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
            xmm[1] = _mm_add_ss(xmm[1], xmm[4]);
            this->push(0x1576dcu, gp[ecx]);
            gp[edx] = gp[esp] + 0x20u;
            this->store(0x1576e1u, gp[esp] + 0x44u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
            this->store(0x1576e7u, gp[esp] + 0x38u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
            this->store(0x1576edu, gp[esp] + 0x50u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
            this->call(0x1576f3u, 0x1576f8u, logic::kMultiplyMatrixTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kMultiplyMatrixTarget, 0x1576f3u); });
        }

        set_low_word(gp[eax], this->read(0x1576f8u, gp[ebx] + 0x82u, 2));
        flags.logic((gp[eax] & 0xffffu) & (gp[eax] & 0xffffu), 2);
        set_low_byte(gp[edx], 4u);
        bool do_wobble = (!flags.zf && (flags.sf == flags.of));
        if (!do_wobble) {
            flags.logic(this->read(0x157706u, gp[ebx] + 0x88u, 1) & (gp[edx] & 0xffu), 1);
            do_wobble = !flags.zf;
        }
        if (do_wobble) {
            gp[esi] = this->read(0x157712u, logic::globals::kIdentityTransformPtr, 4);
            gp[ecx] = logic::layout::kTransformDwordCount;
            gp[edi] = gp[esp] + 0x74u;
            while (gp[ecx]) {
                const std::uint32_t x = this->read(0x157721u, gp[esi], 4);
                this->store(0x157721u, gp[edi], 4, x);
                const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
                gp[esi] += delta;
                gp[edi] += delta;
                --gp[ecx];
            }
            flags.logic(this->read(0x157723u, gp[ebx] + 0x88u, 1) & (gp[edx] & 0xffu), 1);
            gp[esi] = this->read(0x157729u, logic::globals::kGameTimeGlobalsPtr, 4);
            if (!flags.zf) {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x157731u, logic::globals::kFloatOne, 4)));
            } else {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x15773bu, gp[ebx] + 0x50u, 4)));
                gp[edx] = sign_ext16(gp[eax]);
                xmm[1] = xmm[0];
                xmm[2] = _mm_cvtsi32_ss(xmm[2], as_i32(gp[edx]));
                xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x15774au, gp[esi] + 0x4u, 4))));
                xmm[1] = _mm_sub_ss(xmm[1], xmm[2]);
                xmm[2] = _mm_set_ss(as_f32(this->read(0x157753u, gp[ebx] + 0x98u, 4)));
                xmm[1] = _mm_div_ss(xmm[1], xmm[0]);
                xmm[0] = _mm_set_ss(as_f32(this->read(0x15775fu, logic::globals::kFloatOne, 4)));
                gp[eax] = flags.logic(gp[eax] ^ gp[eax], 4);
                set_low_word(gp[eax], this->read(0x157769u, gp[ebx] + 0x54u, 2));
                this->store(0x15776du, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
                xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);
                this->call(0x157777u, 0x15777cu, logic::kEvalFalloffCurveTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kEvalFalloffCurveTarget, 0x157777u); });
                xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x15777cu, gp[esp] + 0x18u, 4))));
            }
            gp[eax] = sign_ext16(this->read(0x157782u, gp[ebx] + 0x82u, 2));
            this->store(0x157789u, gp[esp] + 0x14u, 4, gp[eax]);
            set_low_word(gp[eax], this->read(0x15778du, gp[ebx] + 0x60u, 2));
            this->store(0x157791u, gp[esp] + 0x18u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            fp.push(static_cast<long double>(as_i32(this->read(0x157797u, gp[esp] + 0x14u, 4))));
            fp.status &= ~0x200u;
            fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(as_f32(this->read(0x15779bu, gp[esi] + 0x4u, 4))));
            fp.st(0) = physics_step_detail::sub(static_cast<long double>(as_f32(this->read(0x15779eu, gp[ebx] + 0x50u, 4))), fp.st(0));
            fp.st(0) = physics_solver_detail::divide(fp.st(0), static_cast<long double>(as_f32(this->read(0x1577a1u, gp[ebx] + 0x64u, 4))));
            this->store(0x1577a4u, gp[esp] + 0x14u, 4, native_tu15_x87::single_spill(fp.st(0), fp.status));
            fp.pop();
            gp[ecx] = this->read(0x1577a8u, gp[esp] + 0x14u, 4);
            this->push(0x1577acu, gp[ecx]);
            this->call(0x1577adu, 0x1577b2u, logic::kEvalPeriodicWaveTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kEvalPeriodicWaveTarget, 0x1577adu); });

            xmm[1] = _mm_set_ss(as_f32(this->read(0x1577b2u, gp[ebx] + 0x68u, 4)));
            xmm[2] = _mm_xor_ps(xmm[2], xmm[2]);
            xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1577beu, logic::globals::kFloatOne, 4)));
            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1577c6u, gp[ebx] + 0x68u, 4))));
            xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1577cfu, gp[esp] + 0x18u, 4))));
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1577d5u, gp[ebx] + 0x58u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
            flags.scalar_compare(xmm[0], xmm[2], false);
            xmm[3] = xmm[0];
            if (flags.cf || flags.zf) xmm[3] = xmm[2];
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1577e9u, gp[ebx] + 0x5cu, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
            flags.scalar_compare(xmm[0], xmm[2], false);
            this->store(0x1577f5u, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
            if (!flags.cf && !flags.zf) xmm[2] = xmm[0];
            set_low_word(gp[eax], this->read(0x157800u, gp[ebx] + 0x7cu, 2));
            flags.logic((gp[eax] & 0xffffu) & (gp[eax] & 0xffffu), 2);
            this->store(0x157807u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
            if (!flags.zf && (flags.sf == flags.of)) {
                xmm[1] = _mm_set_ss(as_f32(this->read(0x15780fu, gp[ebx] + 0x74u, 4)));
                gp[ebp] = flags.product(gp[ebp], logic::layout::kRumblePlayerStride);
                gp[edx] = sign_ext16(gp[eax]);
                gp[eax] = this->read(0x15781du, logic::globals::kRumbleGlobalsPtr, 4);
                xmm[0] = _mm_cvtsi32_ss(xmm[0], as_i32(gp[edx]));
                xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x157826u, gp[esi] + 0x4u, 4))));
                xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x15782bu, logic::globals::kFloatTwo, 4))));
                xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                xmm[1] = _mm_add_ss(xmm[1], xmm[3]);
                this->store(0x15783bu, gp[esp] + 0x10u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                xmm[1] = _mm_set_ss(as_f32(this->read(0x157841u, gp[ebx] + 0x78u, 4)));
                gp[ebp] = flags.plus(gp[ebp], gp[eax], 4);
                gp[eax] = this->read(0x157848u, gp[ebx] + 0x6cu, 4);
                xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                xmm[0] = _mm_set_ss(as_f32(this->read(0x15784fu, gp[ebx] + 0x70u, 4)));
                xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
                this->store(0x157858u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
                this->store(0x15785eu, gp[ebp] + 0x80u, 4, gp[eax]);
                this->store(0x157864u, gp[ebp] + 0x84u, 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            }
            gp[ecx] = this->read(0x15786cu, gp[esp] + 0x14u, 4);
            gp[edx] = this->read(0x157870u, gp[esp] + 0x10u, 4);
            this->push(0x157874u, gp[ecx]);
            this->push(0x157875u, gp[edx]);
            gp[ecx] = gp[esp] + 0x7cu;
            this->call(0x15787au, 0x15787fu, logic::kSampleShakeTransformTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kSampleShakeTransformTarget, 0x15787au); });
            gp[edx] = gp[ecx];
            return finish_multiply_and_exit(Outcome::applied_per_player_shake);
        }

        gp[edi] = this->pop(0x15788eu);
        gp[esi] = this->pop(0x15788fu);
        gp[ebx] = this->pop(0x157890u);
        gp[ebp] = this->pop(0x157891u);
        gp[esp] = flags.plus(gp[esp], 0x98u, 4);
        this->ret(0x157898u, 8u);
        this->publish(0x157898u);
        return any_per_player ? Outcome::applied_per_player_shake : Outcome::applied_no_per_player_shake;
    }

    void run() { this->reached(unsigned(accumulate_camera_shake())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x157220u, 0x157898u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_accumulate_camera_shake_detail

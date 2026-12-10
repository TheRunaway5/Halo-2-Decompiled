#pragma once
// Boundary adapter for sound class gain blend, 127CF0
// (native_tu15_sound_class_gain_blend_systems.hpp).
// ABI: ESI = SoundDefLayout*, stdcall (float gain_offset, float blend_t) -> EAX = dB float bits (RET 8).
// Direct calls: 21F7F0, 21F780, 220000, 220200, 129B20.
// HALO2_REFERENCE_SOUND_CLASS_GAIN_BLEND=1 restores the translated body.
// HALO2_VERIFY_SOUND_CLASS_GAIN_BLEND=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_class_gain_blend_systems.hpp"
#include "audio/native_tu15_sound_x87_primitives.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_sound_class_gain_blend_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx8;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_sound_class_gain_blend;
namespace x87 = halo2::native_sound_x87_detail;
using Access = logic::sound_class_gain_blend::Access;
using Outcome = logic::sound_class_gain_blend::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CLASS_GAIN_BLEND"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CLASS_GAIN_BLEND"); return v; }
enum Branch : unsigned { blended_gain, branch_count };
static_assert(unsigned(Outcome::blended_gain) == Branch::blended_gain);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound class gain blend"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x127d08u, 0x127d12u, 0x127d16u, 0x127d1au, 0x127d1eu, 0x127d22u, 0x127d2du, 0x127d32u,
    0x127d3bu, 0x127d41u, 0x127d45u, 0x127d49u, 0x127d4fu, 0x127d53u, 0x127d5du, 0x127d63u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::final_db_ret_read) + 1u);

template<class State, class CallSec, class CallPri, class CallD2L, class CallL2D, class CallDuck>
struct Adapter : Port<State> {
    CallSec call_sec;
    CallPri call_pri;
    CallD2L call_d2l;
    CallL2D call_l2d;
    CallDuck call_duck;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            CallSec cs, CallPri cp, CallD2L cd, CallL2D cl, CallDuck ck)
        : Port<State>(s, c, t, {}),
          call_sec(cs), call_pri(cp), call_d2l(cd), call_l2d(cl), call_duck(ck) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t prologue_push_and_get_esi() {
        this->push(0x127cf0u, this->gp[ecx]);
        this->push(0x127cf1u, this->gp[edi]);
        return this->gp[esi];
    }

    std::uint32_t call_secondary_gain(std::uint32_t sound_def) {
        this->gp[edx] = sound_def;
        this->push(0x127cf4u, 0x127cf9u);
        this->enter(0x21f7f0u, [&](State &st) { call_sec(st); });
        return this->gp[eax];
    }

    std::uint32_t call_primary_gain(std::uint32_t sound_def, std::uint32_t sec_db) {
        this->gp[edx] = sound_def;
        this->gp[edi] = sec_db;
        this->push(0x127cfdu, 0x127d02u);
        this->enter(0x21f780u, [&](State &st) { call_pri(st); });
        return this->gp[eax];
    }

    void call_db_to_linear_primary(std::uint32_t pri_db) {
        this->push(0x127d02u, pri_db);
        this->push(0x127d03u, 0x127d08u);
        this->enter(0x220000u, [&](State &st) { call_d2l(st); });
    }

    std::uint32_t x87_spill_pop() {
        const std::uint32_t out = x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }

    void call_db_to_linear_secondary(std::uint32_t sec_db) {
        this->push(0x127d0cu, sec_db);
        this->push(0x127d0du, 0x127d12u);
        this->enter(0x220000u, [&](State &st) { call_d2l(st); });
    }

    void x87_sub_float(std::uint32_t v) {
        this->s.fp.st(0) = physics_step_detail::sub(
            this->s.fp.st(0), physics_step_detail::ext(physics_step_detail::f(v)));
    }

    void x87_mul_float(std::uint32_t v) {
        this->s.fp.st(0) = physics_step_detail::mul(
            this->s.fp.st(0), physics_step_detail::ext(physics_step_detail::f(v)));
    }

    std::uint32_t x87_add_spill_pop(std::uint32_t v) {
        this->s.fp.st(0) = physics_step_detail::add(
            this->s.fp.st(0), physics_step_detail::ext(physics_step_detail::f(v)));
        const std::uint32_t out = x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }

    std::uint32_t call_linear_to_db() {
        this->push(0x127d28u, 0x127d2du);
        this->enter(0x220200u, [&](State &st) { call_l2d(st); });
        return this->gp[eax];
    }

    std::uint32_t call_ducking_gain() {
        this->push(0x127d36u, 0x127d3bu);
        this->enter(0x129b20u, [&](State &st) { call_duck(st); });
        return this->gp[eax];
    }

    std::uint32_t sum_db_terms(std::uint32_t gain_off) {
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], scalar(gain_off));
        this->s.xmm[1] = ordered_add_ss(this->s.xmm[1], this->s.xmm[0]);
        return bits(this->s.xmm[1]);
    }

    void finish() {
        this->gp[edi] = this->pop(0x127d67u);
        this->gp[ecx] = this->pop(0x127d68u);
        this->ret(0x127d69u, logic::stack_cleanup_bytes);
        this->publish(0x127d69u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == blended_lin_xmm_read) this->s.xmm[0] = scalar(v);
        else if (a == sound_class_read) {
            const std::uint32_t w = sx8(v) & 0xffffu;
            this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | w;
        }
        else if (a == blended_db_xmm_read) this->s.xmm[1] = scalar(v);
        else if (a == gain_offset_read) this->gp[eax] = v;
        else if (a == ducking_db_xmm_read) this->s.xmm[0] = scalar(v);
        else if (a == final_db_ret_read) this->gp[eax] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_class_gain_blend::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CallSec, class CallPri, class CallD2L, class CallL2D, class CallDuck>
bool bridge(State &s, Reference reference,
            CallSec call_sec, CallPri call_pri, CallD2L call_d2l, CallL2D call_l2d, CallDuck call_duck) {
    return run_owner(s, 0x127cf0u, 0x127d69u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CallSec, CallPri, CallD2L, CallL2D, CallDuck>(
                v, c, t, call_sec, call_pri, call_d2l, call_l2d, call_duck);
        });
}
} // namespace halo2::native_sound_class_gain_blend_detail

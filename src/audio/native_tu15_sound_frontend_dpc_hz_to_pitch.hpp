#pragma once
// Boundary adapter for DirectSound sample-rate Hz to pitch conversion, 38405A
// (native_tu15_sound_frontend_dpc_hz_to_pitch_systems.hpp).
// ABI: stdcall (uint32 hz) -> int32 pitch; locks via 383DA9/383DCE, converts via x87 + 38A2BF, RET 4.
#include "audio/native_tu15_sound_frontend_dpc_hz_to_pitch_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <stdexcept>

namespace halo2::native_sound_frontend_dpc_hz_to_pitch_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_hz_to_pitch;
using Access = logic::sound_frontend_dpc_hz_to_pitch::Access;
using Outcome = logic::sound_frontend_dpc_hz_to_pitch::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_HZ_TO_PITCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_HZ_TO_PITCH"); return v; }
enum Branch : unsigned { nominal_rate, converted_positive, converted_high_bit, branch_count };
static_assert(unsigned(Outcome::converted_high_bit) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC Hz to pitch"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x384066u, 0x384076u, 0x384079u, 0x38407eu, 0x384084u, 0x38408bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ratio_arg_w) + 1u);

inline std::uint32_t spill_single(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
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

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::hz_arg_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_and_enter_lock() {
        this->push(0x38405au, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x38405du, this->gp[esi]);
        this->gp[ecx] = this->gp[ebp] + 8u;
        this->call_routed(route, 0x384061u, 0x384066u, logic::kEnterLockTarget);
        return this->gp[ebp];
    }
    bool is_nominal_rate(std::uint32_t hz) {
        this->flags.minus(hz, logic::kNominalSampleRateHz, 4);
        return this->flags.zf;
    }
    void clear_pitch() {
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
    }
    bool test_sign_bit(std::uint32_t hz) {
        this->flags.logic(hz & hz, 4);
        return this->flags.sf != this->flags.of;
    }
    void fp_load_signed_int(std::uint32_t raw) {
        this->s.fp.push(static_cast<long double>(physics_world_runtime_detail::si(raw)));
        this->s.fp.status &= ~0x200u;
    }
    void fp_add_float(std::uint32_t bits) {
        this->s.fp.st(0) = physics_world_runtime_detail::add(
            this->s.fp.st(0), physics_world_runtime_detail::ext(physics_world_runtime_detail::f(bits)));
    }
    void fp_mul_float(std::uint32_t bits) {
        this->s.fp.st(0) = physics_world_runtime_detail::mul(
            this->s.fp.st(0), physics_world_runtime_detail::ext(physics_world_runtime_detail::f(bits)));
    }
    std::uint32_t push_scratch_slot() {
        this->push(0x38408au, this->gp[ecx]);
        return this->gp[esp];
    }
    std::uint32_t fp_spill_single() {
        return spill_single(this->s.fp.st(0), this->s.fp.status);
    }
    void fp_pop_after_store() {
        this->s.fp.pop();
    }
    void call_ratio_to_pitch() {
        this->call_routed(route, 0x38408eu, 0x384093u, logic::kRatioToPitchTarget);
        this->gp[esi] = this->gp[eax];
    }
    void unlock_and_finish(std::uint32_t hz_slot) {
        this->gp[ecx] = hz_slot;
        this->call_routed(route, 0x384098u, 0x38409du, logic::kLeaveLockTarget);
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->pop(0x38409fu);
        this->gp[ebp] = this->pop(0x3840a0u);
        this->ret(0x3840a1u, 4u);
        this->publish(0x3840a1u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_hz_to_pitch::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38405au, 0x3840a1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_hz_to_pitch_detail

#pragma once
// Boundary adapter for CRT x87 pow thunk, 37CDE8
// (native_tu15_crt_x87_pow_thunk_systems.hpp).
// ABI: ST(0) = exponent, ST(1) = base -> ST(0) = pow(base, exponent) (RET 0).
// HALO2_REFERENCE_CRT_X87_POW_THUNK=1 restores the translated body.
// HALO2_VERIFY_CRT_X87_POW_THUNK=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_crt_x87_pow_thunk_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_crt_x87_pow_thunk_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_crt_x87_pow_thunk;
using Access = logic::crt_x87_pow_thunk::Access;
using Outcome = logic::crt_x87_pow_thunk::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CRT_X87_POW_THUNK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CRT_X87_POW_THUNK"); return v; }
enum Branch : unsigned { dispatched, branch_count };
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CRT x87 pow thunk"}; return v; }

inline std::uint64_t double_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    double result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstpl %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = (status & ~0x200u) | (actual & 0x200u);
    return std::bit_cast<std::uint64_t>(result);
#else
    throw std::runtime_error("Required TU1.5 FSTP64 backend unavailable");
#endif
}

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x37cdf6u; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    void store64_at(std::uint32_t pc, std::uint32_t addr, std::uint64_t bits) {
        __m128 tmp{};
        std::memcpy(&tmp, &bits, 8);
        this->store_half(pc, addr, tmp, 0);
    }

    void reserve_and_swap_operands() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        std::swap(this->s.fp.st(0), this->s.fp.st(1));
        this->s.fp.status &= ~0x200u;
    }

    void spill_base_and_pop() {
        const std::uint64_t bits = double_spill(this->s.fp.st(0), this->s.fp.status);
        this->store64_at(0x37cdefu, this->gp[esp] + std::uint32_t(offsetof(logic::PowThunkFrame, base_bits)), bits);
        this->s.fp.pop();
    }

    void spill_exponent_keep_top() {
        const std::uint64_t bits = double_spill(this->s.fp.st(0), this->s.fp.status);
        this->store64_at(0x37cdf2u, this->gp[esp] + std::uint32_t(offsetof(logic::PowThunkFrame, exp_lo)), bits);
    }

    void call_pow_core(std::uint32_t target) {
        this->call_routed(route, 0x37cdfau, 0x37cdffu, target);
    }

    void finish() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x37ce02u, 0u);
        this->publish(0x37ce02u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::exp_hi_read) this->gp[eax] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::crt_x87_pow_thunk::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x37cde8u, 0x37ce02u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_crt_x87_pow_thunk_detail

#pragma once
// Boundary adapter for CRT math domain error handler, 32EA95.
#include "rendering/effects/native_tu15_lens_query_crt_math_raise_domain_error_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>

namespace halo2::native_lens_query_crt_math_raise_domain_error_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_lens_query_crt_math_raise_domain_error;
using Access = logic::lens_query_crt_math_raise_domain_error::Access;
using Outcome = logic::lens_query_crt_math_raise_domain_error::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_CRT_MATH_RAISE_DOMAIN_ERROR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_CRT_MATH_RAISE_DOMAIN_ERROR"); return v; }
enum Branch : unsigned { dispatched_matherr, set_errno_edom, branch_count };
static_assert(unsigned(Outcome::set_errno_edom) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query CRT math raise domain error"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x32ea98u, 0x32eaa1u, 0x32eaa4u, 0x32eaaau, 0x32eab0u,
    0x32eab4u, 0x32eab7u, 0x32eabau, 0x32ead3u, 0x32ead6u, 0x32eae1u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_double_ret_r) + 1u);

template<class Adapter>
struct Memory64 : Memory<Adapter> {
    explicit Memory64(Adapter &a) : Memory<Adapter>(a) {}
    std::uint64_t read64_bits(Access a, std::uint32_t addr) {
        const __m128 raw = this->b.read_half(sites[unsigned(a)], addr, _mm_setzero_ps(), 0);
        std::uint64_t bits = 0u;
        std::memcpy(&bits, &raw, 8);
        return bits;
    }
    void write64_bits(Access a, std::uint32_t addr, std::uint64_t bits) {
        __m128 raw = _mm_setzero_ps();
        std::memcpy(&raw, &bits, 8);
        this->b.store_half(sites[unsigned(a)], addr, raw, 0);
    }
};

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter() {
        this->push(0x32ea95u, this->gp[ebp]);
        this->gp[ebp] = this->gp[Register::esp];
        return this->gp[ebp];
    }
    bool is_zero(std::uint32_t v) {
        this->flags.minus(v, 0u, 4);
        return this->flags.zf;
    }
    void push_ctrl_matherr(std::uint32_t ctrl) { this->push(0x32eaa1u, ctrl); }
    std::uint64_t fp_load_alloc24_spill(std::uint64_t bits) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<double>(bits)));
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x18u, 4);
        const auto out = native_tu15_x87::double_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    std::uint64_t fp_push_zero_spill() {
        this->s.fp.push(0.L);
        const auto out = native_tu15_x87::double_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    std::uint64_t fp_load_spill(std::uint64_t bits) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<double>(bits)));
        const auto out = native_tu15_x87::double_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    void call_matherr_and_finish(std::uint32_t name) {
        this->push(0x32eabau, name);
        this->push(0x32eabdu, 1u);
        this->call_routed(route, 0x32eabfu, 0x32eac4u, logic::kInvokeMathErrTarget);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x24u, 4);
        this->gp[ebp] = this->pop(0x32eac7u);
        this->ret(0x32eac8u, 0u);
        this->publish(0x32eac8u);
    }
    std::uint32_t call_errno_and_push_mask() {
        this->call_routed(route, 0x32eac9u, 0x32eaceu, logic::kErrnoPtrTarget);
        this->push(0x32eaceu, 0xffffu);
        return this->gp[eax];
    }
    void push_ctrl_errno(std::uint32_t ctrl) { this->push(0x32ead3u, ctrl); }
    void call_set_statfp() {
        this->call_routed(route, 0x32eadcu, 0x32eae1u, logic::kSetStatFpTarget);
    }
    void fp_push_and_finish_errno(std::uint64_t bits) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<double>(bits)));
        this->gp[ecx] = this->pop(0x32eae4u);
        this->gp[ecx] = this->pop(0x32eae5u);
        this->gp[ebp] = this->pop(0x32eae6u);
        this->ret(0x32eae7u, 0u);
        this->publish(0x32eae7u);
    }
    void run() {
        Memory64<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_crt_math_raise_domain_error::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x32ea95u, 0x32eae7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_lens_query_crt_math_raise_domain_error_detail

#pragma once
// Boundary adapter for CRT math exception dispatcher, 32EAE8.
#include "rendering/effects/native_tu15_lens_query_crt_math_handle_exception_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>

namespace halo2::native_lens_query_crt_math_handle_exception_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_lens_query_crt_math_handle_exception;
using Access = logic::lens_query_crt_math_handle_exception::Access;
using Outcome = logic::lens_query_crt_math_handle_exception::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_CRT_MATH_HANDLE_EXCEPTION"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_CRT_MATH_HANDLE_EXCEPTION"); return v; }
enum Branch : unsigned { handled_matherr, handled_errno, unhandled_matherr, unhandled_errno, branch_count };
static_assert(unsigned(Outcome::unhandled_errno) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query CRT math handle exception"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x32eaf1u, 0x32eaf8u, 0x32eb07u, 0x32eb07u, 0x32eb14u, 0x32eb1au,
    0x32eb2bu, 0x32eb36u, 0x32eb43u, 0x32eb46u, 0x32eb4cu, 0x32eb52u,
    0x32eb56u, 0x32eb59u, 0x32eb5cu, 0x32eb70u, 0x32eb77u, 0x32eb7fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_d2_ret_r) + 1u);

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

    std::uint32_t enter_and_align() {
        this->push(0x32eae8u, this->gp[ebp]);
        this->gp[ebp] = this->gp[Register::esp];
        this->gp[Register::esp] = this->flags.logic(this->gp[Register::esp] & 0xfffffff0u, 4);
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x70u, 4);
        return this->gp[ebp];
    }
    void push_ctrl_and_arg2_ptr(std::uint32_t ctrl, std::uint32_t frame) {
        this->push(0x32eaf1u, ctrl);
        this->gp[eax] = frame + 0x18u;
        this->push(0x32eaf7u, this->gp[eax]);
    }
    bool call_check_masked(std::uint32_t flags) {
        this->push(0x32eaf8u, flags);
        this->call_routed(route, 0x32eafbu, 0x32eb00u, logic::kCheckMaskedTarget);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0xcu, 4);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.zf;
    }
    std::uint32_t clear_bit0(std::uint32_t w) { return this->flags.logic(w & 0xfffffffeu, 4); }
    void push_arg2_and_arg1_ptrs(std::uint32_t frame) {
        this->gp[eax] = frame + 0x18u;
        this->push(0x32eb0fu, this->gp[eax]);
        this->gp[eax] = frame + 0x10u;
        this->push(0x32eb13u, this->gp[eax]);
    }
    void push_name_and_load_ctrl_ptr(std::uint32_t name, std::uint32_t frame) {
        this->push(0x32eb14u, name);
        this->gp[eax] = frame + 0x20u;
    }
    void call_handle_exc(std::uint32_t flags) {
        this->push(0x32eb1au, flags);
        this->push(0x32eb1du, this->gp[eax]);
        this->gp[eax] = this->gp[Register::esp] + 0x14u;
        this->push(0x32eb22u, this->gp[eax]);
        this->call_routed(route, 0x32eb23u, 0x32eb28u, logic::kHandleExcTarget);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x18u, 4);
    }
    std::uint32_t call_classify_exc(std::uint32_t flags) {
        this->push(0x32eb2bu, flags);
        this->call_routed(route, 0x32eb2eu, 0x32eb33u, logic::kClassifyExcTarget);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 4u, 4);
        return this->gp[eax];
    }
    bool should_dispatch_matherr(std::uint32_t mode, std::uint32_t exc_type) {
        this->flags.minus(mode, 0u, 4);
        if (!this->flags.zf) return false;
        this->flags.logic(exc_type & exc_type, 4);
        return !this->flags.zf;
    }
    void push_ctrl_2(std::uint32_t ctrl) { this->push(0x32eb43u, ctrl); }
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
    void call_matherr(std::uint32_t name, std::uint32_t exc_type) {
        this->push(0x32eb5cu, name);
        this->push(0x32eb5fu, exc_type);
        this->call_routed(route, 0x32eb60u, 0x32eb65u, logic::kInvokeMathErrTarget);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x24u, 4);
    }
    void call_set_errno(std::uint32_t exc_type) {
        this->push(0x32eb6au, exc_type);
        this->call_routed(route, 0x32eb6bu, 0x32eb70u, logic::kSetErrnoTarget);
    }
    void push_ctrl_and_set_statfp(std::uint32_t ctrl) {
        this->push(0x32eb77u, ctrl);
        this->call_routed(route, 0x32eb7au, 0x32eb7fu, logic::kSetStatFpTarget);
    }
    void fp_push_and_pop2(std::uint64_t bits) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<double>(bits)));
        this->gp[ecx] = this->pop(0x32eb82u);
        this->gp[ecx] = this->pop(0x32eb83u);
    }
    void finish() {
        this->gp[Register::esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x32eb86u);
        this->ret(0x32eb87u, 0u);
        this->publish(0x32eb87u);
    }
    void run() {
        Memory64<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_crt_math_handle_exception::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x32eae8u, 0x32eb87u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_lens_query_crt_math_handle_exception_detail

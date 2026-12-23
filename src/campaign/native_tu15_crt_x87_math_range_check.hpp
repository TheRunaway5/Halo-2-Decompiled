#pragma once
// Boundary adapter for MSVC CRT x87 math result range check, 33216D
// (native_tu15_crt_x87_math_range_check_systems.hpp).
// ABI: ST(0)=result, EDX=opcode, [ESP]=saved_cw_word (pushed by caller), pops EDX and RET 0.
// HALO2_REFERENCE_CRT_X87_MATH_RANGE_CHECK=1 restores the translated body.
// HALO2_VERIFY_CRT_X87_MATH_RANGE_CHECK=1 records the native run and
// replays the unmodified translated body against it.
#include "campaign/native_tu15_crt_x87_math_range_check_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_crt_x87_math_range_check_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_crt_x87_math_range_check;
using Outcome = logic::crt_x87_math_range_check::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CRT_X87_MATH_RANGE_CHECK");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CRT_X87_MATH_RANGE_CHECK");
    return v;
}
enum Branch : unsigned {
    normal_default_cw,
    normal_restore_cw,
    normal_inexact_1arg,
    normal_inexact_2arg,
    underflow_scaled,
    underflow_adjusted,
    overflow_scaled,
    overflow_adjusted,
    branch_count,
};
static_assert(unsigned(Outcome::overflow_adjusted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CRT x87 math range check"}; return v; }

inline std::uint64_t double_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    double result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstpl %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint64_t>(result);
#else
    throw std::runtime_error("Required TU1.5 FSTP64 backend unavailable");
#endif
}

inline long double fscale_hw(long double x, long double exponent, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fldt %3\n\tfldt %2\n\tfscale\n\tfnstsw %1\n\tfstpt %0\n\tfstp %%st(0)"
                 : "=m"(result), "=m"(status) : "m"(x), "m"(exponent) : "st", "st(1)");
    return result;
#else
    throw std::runtime_error("Required TU1.5 FSCALE backend unavailable");
#endif
}

inline void load_control_word(std::uint16_t word) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("fldcw %0" :: "m"(word) : "memory");
#else
    throw std::runtime_error("Required TU1.5 FLDCW backend unavailable");
#endif
}

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static void set_low_word(std::uint32_t &reg, std::uint32_t value) {
        reg = (reg & 0xffff0000u) | (value & 0xffffu);
    }

    double read_f64(std::uint32_t pc, std::uint32_t addr) {
        const __m128 h = this->read_half(pc, addr, _mm_setzero_ps(), 0);
        std::uint64_t bits{};
        std::memcpy(&bits, &h, 8);
        return std::bit_cast<double>(bits);
    }

    void store_u64(std::uint32_t pc, std::uint32_t addr, std::uint64_t bits) {
        __m128 tmp{};
        std::memcpy(&tmp, &bits, 8);
        this->store_half(pc, addr, tmp, 0);
    }

    void sahf_from_ax() {
        const auto ah = (this->gp[eax] >> 8u) & 0xffu;
        this->flags.cf = (ah & 1u) != 0u;
        this->flags.pf = (ah & 4u) != 0u;
        this->flags.af = (ah & 16u) != 0u;
        this->flags.zf = (ah & 64u) != 0u;
        this->flags.sf = (ah & 128u) != 0u;
    }

    std::uint32_t spill_and_extract_exponent() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], 8u, 4);
        const auto spilled = double_spill(this->s.fp.st(0), this->s.fp.status);
        store_u64(0x332170u, gp[esp], spilled);
        gp[eax] = this->read(0x332173u, gp[esp] + 4u, 4);
        gp[esp] = flags.plus(gp[esp], 8u, 4);
        gp[eax] = flags.logic(gp[eax] & logic::kDoubleExponentMask, 4);
        if (flags.zf) return 0u;
        flags.minus(gp[eax], logic::kDoubleExponentMask, 4);
        if (flags.zf) return logic::kDoubleExponentMask;
        return gp[eax];
    }

    unsigned check_saved_control_word() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        set_low_word(gp[eax], this->read(0x332188u, gp[esp], 2));
        flags.minus(gp[eax] & 0xffffu, logic::kDefaultControlWord, 2);
        if (flags.zf) return 0u;
        set_low_word(gp[eax], flags.logic((gp[eax] & 0xffffu) & logic::kInexactMaskBit, 2));
        if (!flags.zf) return 1u;
        asm volatile("fwait");
        set_low_word(gp[eax], this->s.fp.word());
        set_low_word(gp[eax], flags.logic((gp[eax] & 0xffffu) & logic::kInexactMaskBit, 2));
        if (flags.zf) return 1u;
        gp[eax] = logic::kErrInexact;
        return 2u;
    }

    bool handle_underflow_scale() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        fp.push(static_cast<long double>(read_f64(0x3321beu, logic::globals::kUnderflowScaleAddr)));
        fp.status &= ~0x200u;
        std::swap(fp.st(0), fp.st(1));
        fp.status &= ~0x200u;
        std::uint16_t status{};
        fp.st(0) = fscale_hw(fp.st(0), fp.st(1), status);
        fp.status = std::uint16_t((fp.status & ~0x200u) | (status & 0x200u));
        fp.st(1) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        fp.comparison(static_cast<long double>(read_f64(0x3321ceu, logic::globals::kUnderflowThresholdAddr)), 1);
        asm volatile("fwait");
        set_low_word(gp[eax], fp.word());
        sahf_from_ax();
        gp[eax] = logic::kErrUnderflow;
        if (!flags.cf) return false;
        fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(read_f64(0x3321dfu, logic::globals::kUnderflowAdjustAddr)));
        return true;
    }

    bool handle_overflow_scale() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        fp.push(static_cast<long double>(read_f64(0x3321e7u, logic::globals::kOverflowScaleAddr)));
        fp.status &= ~0x200u;
        std::swap(fp.st(0), fp.st(1));
        fp.status &= ~0x200u;
        std::uint16_t status{};
        fp.st(0) = fscale_hw(fp.st(0), fp.st(1), status);
        fp.status = std::uint16_t((fp.status & ~0x200u) | (status & 0x200u));
        fp.st(1) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        fp.comparison(static_cast<long double>(read_f64(0x3321f7u, logic::globals::kOverflowThresholdAddr)), 1);
        asm volatile("fwait");
        set_low_word(gp[eax], fp.word());
        sahf_from_ax();
        gp[eax] = logic::kErrOverflow;
        if (flags.cf || flags.zf) return false;
        fp.st(0) = physics_step_detail::mul(fp.st(0), static_cast<long double>(read_f64(0x332208u, logic::globals::kOverflowAdjustAddr)));
        return true;
    }

    bool dispatch_error_handler_and_return() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        flags.minus(gp[edx], logic::kTwoArgOpcode, 4);
        if (flags.zf) {
            this->call_routed(route, 0x3321b2u, 0x3321b7u, logic::globals::kTwoArgErrorTarget);
            finish_pop_edx_ret(0x3321b7u, 0x3321b8u);
            return true;
        }
        this->call_routed(route, 0x3321abu, 0x3321b0u, logic::globals::kOneArgErrorTarget);
        finish_pop_edx_ret(0x3321b0u, 0x3321b1u);
        return false;
    }

    void reload_saved_control_word_and_return() {
        const auto cw = std::uint16_t(this->read(0x3321b9u, this->gp[esp], 2));
        load_control_word(cw);
        finish_pop_edx_ret(0x3321bcu, 0x3321bdu);
    }

    void finish_pop_edx_ret(std::uint32_t pop_pc, std::uint32_t ret_pc) {
        this->gp[edx] = this->pop(pop_pc);
        this->ret(ret_pc, 0u);
        this->publish(ret_pc);
    }

    void run() {
        const auto outcome = logic::crt_x87_math_range_check::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x33216du, 0x33220eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_crt_x87_math_range_check_detail

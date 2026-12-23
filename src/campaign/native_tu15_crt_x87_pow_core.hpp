#pragma once
// Boundary adapter for MSVC CRT x87 pow core, 37CE0C
// (native_tu15_crt_x87_pow_core_systems.hpp).
// ABI: ST(0)=exp, EAX=exp_hi, [ESP+4]=base (double), [ESP+C]=exp (double).
// HALO2_REFERENCE_CRT_X87_POW_CORE=1 restores the translated body.
// HALO2_VERIFY_CRT_X87_POW_CORE=1 records the native run and
// replays the unmodified translated body against it.
#include "campaign/native_tu15_crt_x87_pow_core_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_crt_x87_pow_core_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_crt_x87_pow_core;
using Outcome = logic::crt_x87_pow_core::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CRT_X87_POW_CORE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CRT_X87_POW_CORE");
    return v;
}
enum Branch : unsigned {
    finite_positive_range_check,
    finite_positive_fast_restore,
    finite_negative_odd_int,
    finite_negative_even_int,
    finite_negative_non_int,
    zero_base_zero_exp,
    zero_base_pos_exp,
    zero_base_neg_exp_singularity,
    nonfinite_nan_signaling,
    nonfinite_nan_quiet,
    branch_count,
};
static_assert(unsigned(Outcome::nonfinite_nan_quiet) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CRT x87 pow core"}; return v; }

inline std::uint16_t read_control_word() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    std::uint16_t word;
    asm volatile("fnstcw %0" : "=m"(word));
    return word;
#else
    throw std::runtime_error("Required TU1.5 FNSTCW backend unavailable");
#endif
}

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

inline long double fyl2x_hw(long double y, long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fyl2x\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x), "u"(y) : "st(1)");
    return result;
#else
    throw std::runtime_error("Required TU1.5 FYL2X backend unavailable");
#endif
}

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static void set_high_byte(std::uint32_t &reg, std::uint32_t value) {
        reg = (reg & 0xffff00ffu) | ((value & 0xffu) << 8u);
    }

    void store_u64(std::uint32_t pc, std::uint32_t addr, std::uint64_t bits) {
        __m128 tmp{};
        std::memcpy(&tmp, &bits, 8);
        this->store_half(pc, addr, tmp, 0);
    }

    long double read_f80(std::uint32_t pc, std::uint32_t addr) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        this->at(pc);
        std::array<std::byte, 10> bytes{};
        this->s.memory.read(addr, bytes);
        if (this->trace) {
            this->trace->events.push_back(native_object_tick_detail::wide_event(0, pc, addr, 10, bytes.data()));
        }
        long double value;
        asm volatile("fldt %1" : "=t"(value) : "m"(bytes));
        return value;
#else
        throw std::runtime_error("Original extended x87 memory load backend unavailable");
#endif
    }

    void call_child(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->push(pc, next);
        this->enter(target, [&](State &v) { route(v, target, pc, false); });
    }

    void tail_child(std::uint32_t pc, std::uint32_t target) {
        this->enter(target, [&](State &v) { route(v, target, pc, true); });
        this->publish(pc);
    }

    void save_control_word_and_maybe_init() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = gp[eax];
        this->push(0x37ce0eu, gp[eax]);
        asm volatile("fwait");
        this->store(0x37ce10u, gp[esp], 2, read_control_word());
        const auto saved_cw = this->read(0x37ce13u, gp[esp], 2);
        flags.minus(saved_cw, logic::kDefaultControlWord, 2);
        if (!flags.zf) {
            call_child(0x37ce1bu, 0x37ce20u, logic::globals::kSetDefaultCwTarget);
        }
    }

    bool check_exponent_nonfinite() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = flags.logic(gp[ecx] & logic::kDoubleExponentMask, 4);
        gp[edx] = gp[esp] + 8u;
        flags.minus(gp[ecx], logic::kDoubleExponentMask, 4);
        return flags.zf;
    }

    bool classify_nonfinite_exponent_and_load_base() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = flags.logic(0u, 4);
        gp[eax] = flags.logic(gp[eax] & logic::kDoubleMantissaMask, 4);
        gp[eax] = flags.logic(gp[eax] | this->read(0x37cedau, gp[esp] + 0x10u, 4), 4);
        if (!flags.zf) {
            gp[edx] = gp[esp] + 8u;
            call_child(0x37cea7u, 0x37ceacu, logic::globals::kLoadArgTarget);
            return true;
        }
        gp[edx] = gp[esp] + 8u;
        call_child(0x37cee4u, 0x37cee9u, logic::globals::kLoadArgTarget);
        return false;
    }

    bool exp_nan_is_signaling() {
        const auto b = this->read(0x37ceacu, this->gp[esp] + 0x16u, 1);
        this->flags.logic(b & 8u, 1);
        return !this->flags.zf;
    }

    void increment_quiet_nan_flag() {
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
    }

    void clear_nan_flag() {
        this->gp[ecx] = this->flags.logic(0u, 4);
    }

    void emit_error_common_and_return() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        const auto err_flag = this->read(0x37ce84u, logic::globals::kMathErrorFlagAddr, 4);
        flags.minus(err_flag, 0u, 4);
        if (!flags.zf) {
            tail_child(0x37ce8bu, logic::globals::kRestoreCwTarget);
            return;
        }
        gp[ecx] = logic::globals::kPowNameAddr;
        gp[edx] = logic::kPowOpcode;
        call_child(0x37ce9cu, 0x37cea1u, logic::globals::kTwoArgErrorTarget);
        gp[edx] = this->pop(0x37cea1u);
        this->ret(0x37cea2u, 0u);
        this->publish(0x37cea2u);
    }

    void emit_nan_domain_error() {
        auto &fp = this->s.fp;
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        this->gp[eax] = 1u;
        emit_error_common_and_return();
    }

    Outcome handle_nonfinite_dispatch() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        gp[eax] = this->read(0x37cee9u, gp[esp] + 0xcu, 4);
        gp[edx] = gp[eax];
        gp[eax] = flags.logic(gp[eax] & logic::kDoubleExponentMask, 4);
        gp[edx] = flags.logic(gp[edx] & logic::kDoubleMantissaMask, 4);
        flags.minus(gp[eax], logic::kDoubleExponentMask, 4);
        if (flags.zf) {
            gp[edx] = flags.logic(gp[edx] | this->read(0x37cf01u, gp[esp] + 8u, 4), 4);
            if (!flags.zf) {
                const auto b = this->read(0x37cebfu, gp[esp] + 0xeu, 1);
                flags.logic(b & 8u, 1);
                if (!flags.zf) {
                    emit_nan_domain_error();
                    return Outcome::nonfinite_nan_signaling;
                }
                fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
                fp.pop();
                gp[eax] = 7u;
                emit_error_common_and_return();
                return Outcome::nonfinite_nan_quiet;
            }
        }
        flags.logic(gp[ecx], 4);
        if (!flags.zf) {
            fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
            fp.pop();
            gp[eax] = 7u;
            emit_error_common_and_return();
            return Outcome::nonfinite_nan_quiet;
        }
        // Non-NaN Inf/Inf path reaches FNSAVE (0x37cf1c), which is unowned in the translated reference too.
        gp[esp] = flags.minus(gp[esp], 0x74u, 4);
        gp[ecx] = gp[esp];
        this->push(0x37cf10u, gp[ecx]);
        gp[esp] = flags.minus(gp[esp], 0x10u, 4);
        store_u64(0x37cf14u, gp[esp], double_spill(fp.st(0), fp.status));
        fp.pop();
        store_u64(0x37cf17u, gp[esp] + 8u, double_spill(fp.st(0), fp.status));
        fp.pop();
        asm volatile("fwait");
        this->publish(0x37cf1cu);
        throw std::runtime_error("Required original TU1.5 FNSAVE full x87 environment owner unavailable at 0037cf1c");
    }

    bool load_base_and_check_nonfinite() {
        call_child(0x37ce36u, 0x37ce3bu, logic::globals::kLoadArgTarget);
        return this->flags.zf;
    }

    bool base_exponent_is_zero() {
        this->flags.logic(this->gp[eax] & logic::kDoubleExponentMask, 4);
        return this->flags.zf;
    }

    bool base_is_exact_zero() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x37cf42u, gp[esp] + 0xcu, 4);
        gp[eax] = flags.logic(gp[eax] & logic::kDoubleMantissaMask, 4);
        gp[eax] = flags.logic(gp[eax] | this->read(0x37cf4bu, gp[esp] + 8u, 4), 4);
        return flags.zf;
    }

    bool exp_is_exact_zero() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        gp[eax] = this->read(0x37cf57u, gp[esp] + 0x14u, 4);
        gp[eax] = flags.logic(gp[eax] & logic::kDoubleAbsMask, 4);
        gp[eax] = flags.logic(gp[eax] | this->read(0x37cf60u, gp[esp] + 0x10u, 4), 4);
        return flags.zf;
    }

    void return_one_for_zero_pow_zero() {
        auto &fp = this->s.fp;
        fp.status &= ~0x200u;
        fp.pop();
        fp.push(1.L);
        fp.status &= ~0x200u;
        tail_child(0x37cfa7u, logic::globals::kRestoreCwTarget);
    }

    bool classify_zero_base_nonzero_exp() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        call_child(0x37cf66u, 0x37cf6bu, logic::globals::kClassifyIntTarget);
        set_high_byte(gp[ecx], this->read(0x37cf6bu, gp[esp] + 0xfu, 1));
        set_high_byte(gp[ecx], flags.right((gp[ecx] >> 8u) & 0xffu, 7u, 1, false));
        const auto exp_sign_word = this->read(0x37cf72u, gp[esp] + 0x17u, 4);
        flags.logic(exp_sign_word & 0x80u, 4);
        return !flags.zf;
    }

    void emit_zero_pow_neg_singularity() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        fp.push(read_f80(0x37cf7cu, logic::globals::kExtendedInfAddr));
        fp.status &= ~0x200u;
        flags.logic(((gp[ecx] >> 8u) & 0xffu) & (gp[ecx] & 0xffu), 1);
        if (!flags.zf) {
            fp.st(0) = -fp.st(0);
            fp.status &= ~0x200u;
        }
        gp[eax] = 2u;
        emit_error_common_and_return();
    }

    void return_signed_zero_for_zero_pow_pos() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        fp.push(0.L);
        fp.status &= ~0x200u;
        flags.logic(((gp[ecx] >> 8u) & 0xffu) & (gp[ecx] & 0xffu), 1);
        if (flags.zf) {
            tail_child(0x37cf96u, logic::globals::kRestoreCwTarget);
            return;
        }
        fp.st(0) = -fp.st(0);
        fp.status &= ~0x200u;
        tail_child(0x37cf9eu, logic::globals::kRestoreCwTarget);
    }

    bool check_base_sign_negative() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        set_low_byte(gp[ecx], this->read(0x37ce4cu, gp[esp] + 0xfu, 1));
        set_low_byte(gp[ecx], flags.logic((gp[ecx] & 0xffu) & 0x80u, 1));
        return !flags.zf;
    }

    unsigned classify_negative_base_exponent() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        fp.push(fp.st(1));
        fp.status &= ~0x200u;
        call_child(0x37cfaeu, 0x37cfb3u, logic::globals::kClassifyIntTarget);
        fp.st(0) = -fp.st(0);
        fp.status &= ~0x200u;
        flags.logic(gp[ecx] & 0xffu, 1);
        return gp[ecx] & 0xffu;
    }

    void emit_negative_base_domain_error() {
        auto &fp = this->s.fp;
        fp.status &= ~0x200u;
        fp.pop();
        fp.status &= ~0x200u;
        fp.pop();
        fp.push(read_f80(0x37cfc1u, logic::globals::kExtendedIndefAddr));
        fp.status &= ~0x200u;
        this->gp[eax] = 1u;
        emit_error_common_and_return();
    }

    bool compute_fyl2x_exp2_and_finish() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        std::uint16_t status{};
        fp.st(1) = fyl2x_hw(fp.st(1), fp.st(0), status);
        fp.pop();
        fp.status = std::uint16_t((fp.status & ~0x200u) | (status & 0x200u));
        call_child(0x37ce5bu, 0x37ce60u, logic::globals::kExp2Target);
        flags.minus(gp[ecx] & 0xffu, 1u, 1);
        if (flags.zf) {
            fp.st(0) = -fp.st(0);
            fp.status &= ~0x200u;
        }
        const auto err_flag = this->read(0x37ce67u, logic::globals::kMathErrorFlagAddr, 4);
        flags.minus(err_flag, 0u, 4);
        if (!flags.zf) {
            tail_child(0x37ce6eu, logic::globals::kRestoreCwTarget);
            return false;
        }
        gp[ecx] = logic::globals::kPowNameAddr;
        gp[edx] = logic::kPowOpcode;
        tail_child(0x37ce7fu, logic::globals::kRangeCheckTarget);
        return true;
    }

    void run() {
        const auto outcome = logic::crt_x87_pow_core::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x37ce0cu, 0x37cfccu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_crt_x87_pow_core_detail

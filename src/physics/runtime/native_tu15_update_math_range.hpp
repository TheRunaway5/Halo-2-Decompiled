#pragma once

// LiveSupport calls the same CRT range checker as the campaign unit.
// Its own ABI leaves the logical x87 status unchanged at the FSTP64
// spill and calls both error handlers inside the unit.
#include "campaign/native_tu15_crt_x87_math_range_check.hpp"
#include "physics/runtime/native_tu15_update_common.hpp"

namespace halo2::native_update_common {
namespace range = native_crt_x87_math_range_check;
namespace hw = native_crt_x87_math_range_check_detail;

template<class State, class Handler>
struct MathRange {
    moves::Frame<State> &f;
    Handler handler;
    Word resume{};

    Word spill_and_extract_exponent() {
        auto &g = f.gp;
        g[esp] = f.flags.minus(g[esp], 8, 4);
        if (f.cursor) *f.cursor = 0x332170;
        std::uint16_t ignored{};
        const auto bits = hw::double_spill(f.s.fp.st(0), ignored);
        fp::w(f.s.memory, f.s.observe, 0x332170, g[esp], 8, bits);
        if (f.trace) f.trace->events.push_back(tick::wide_event(1, 0x332170, g[esp], 8, &bits));
        g[eax] = f.field(0x332173, Fields(f.s.memory, g[esp] + 4, 4), 0);
        g[esp] = f.flags.plus(g[esp], 8, 4);
        g[eax] = f.flags.logic(g[eax] & range::kDoubleExponentMask, 4);
        if (!f.flags.zf) f.flags.minus(g[eax], range::kDoubleExponentMask, 4);
        return g[eax];
    }

    unsigned check_saved_control_word() {
        auto &s = f.s;
        s.set(eax, f.read(0x332188, f.gp[esp], 2), 2);
        f.flags.minus(s.reg(eax, 2), range::kDefaultControlWord, 2);
        if (f.flags.zf) return 0;
        s.set(eax, f.flags.logic(s.reg(eax, 2) & range::kInexactMaskBit, 2), 2);
        if (!f.flags.zf) return 1;
        asm volatile("fwait");
        s.set(eax, f.flags.logic(s.fp.word() & range::kInexactMaskBit, 2), 2);
        if (f.flags.zf) return 1;
        f.gp[eax] = range::kErrInexact;
        return 2;
    }

    long double constant(Word pc, Word address) {
        if (f.cursor) *f.cursor = pc;
        const Fields field(f.s.memory, address, 8);
        std::uint64_t bits;
        if (field.bytes.size() >= 8) std::memcpy(&bits, field.bytes.data(), 8);
        else f.s.memory.read(address, std::as_writable_bytes(std::span{&bits, 1}));
        if (f.trace) f.trace->events.push_back(tick::wide_event(0, pc, address, 8, &bits));
        return static_cast<long double>(std::bit_cast<double>(bits));
    }

    bool scale(bool overflow) {
        using namespace range::globals;
        auto &st = f.s.fp;
        const Word start = overflow ? 0x3321e7 : 0x3321be;
        st.push(constant(start, overflow ? kOverflowScaleAddr : kUnderflowScaleAddr));
        std::swap(st.st(0), st.st(1));
        std::uint16_t status{};
        st.st(0) = hw::fscale_hw(st.st(0), st.st(1), status);
        st.status = (st.status & ~0x200u) | (status & 0x200u);
        st.st(1) = st.st(0);
        st.pop();
        st.push(std::fabs(st.st(0)));
        st.comparison(constant(start + 16, overflow ? kOverflowThresholdAddr : kUnderflowThresholdAddr), 1);
        asm volatile("fwait");
        const auto ah = st.word() >> 8;
        f.flags.cf = ah & 1;
        f.flags.pf = ah & 4;
        f.flags.af = ah & 16;
        f.flags.zf = ah & 64;
        f.flags.sf = ah & 128;
        f.gp[eax] = overflow ? range::kErrOverflow : range::kErrUnderflow;
        if (overflow ? f.flags.cf || f.flags.zf : !f.flags.cf) return false;
        st.st(0) = fp::mul(st.st(0), constant(start + 33, overflow ? kOverflowAdjustAddr : kUnderflowAdjustAddr));
        return true;
    }
    bool handle_underflow_scale() { return scale(false); }
    bool handle_overflow_scale() { return scale(true); }

    void finish_pop_edx_ret(Word pop, Word ret) {
        const Fields saved(f.s.memory, f.gp[esp], 8);
        f.gp[edx] = f.pop(pop, saved);
        f.pop(ret, saved);
    }
    void reload_saved_control_word_and_return() {
        hw::load_control_word(std::uint16_t(f.read(0x3321b9, f.gp[esp], 2)));
        finish_pop_edx_ret(0x3321bc, 0x3321bd);
    }
    bool dispatch_error_handler_and_return() {
        f.flags.minus(f.gp[edx], range::kTwoArgOpcode, 4);
        const bool two = f.flags.zf;
        const Word next = two ? 0x3321b7 : 0x3321b0;
        const Word target = two ? range::globals::kTwoArgErrorTarget : range::globals::kOneArgErrorTarget;
        f.push(next - 5, next);
        f.enter(target, [&](State &s) { handler(s, two); });
        if (admitted<0x33216d>(f.s, f.cursor)) finish_pop_edx_ret(next, next + 1);
        else resume = next;
        return two;
    }
};

template<class State, class Reference, class Handler>
Word check_range(State &s, Reference reference, Handler handler) {
    return execute<0x33216d>(s, reference, [&](moves::Frame<State> &frame) {
        MathRange<State, Handler> range_check{frame, handler};
        frame.reached(unsigned(range::crt_x87_math_range_check::run(range_check)));
        return range_check.resume;
    });
}
} // namespace halo2::native_update_common

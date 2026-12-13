#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_crt_floor {
using physics_step_detail::add;
using physics_step_detail::r;
using physics_step_detail::w;

inline constexpr unsigned eax = 0, ecx = 1, ebx = 3, esp = 4, ebp = 5, esi = 6;
inline constexpr std::uint32_t floor_control = 0x46e4f4u;
inline constexpr std::uint32_t invalid_operand_bias = 0x46a1d0u;
inline constexpr std::uint32_t control_mask = 0xffffu;
inline constexpr unsigned floor_operation = 11u;

template<class State, bool LiteralCallbacks = true>
struct FloorFrame {
    State &state;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;

    void at(std::uint32_t pc) {
        if constexpr (LiteralCallbacks) state.instruction_literal(pc);
        else if (state.services.instruction) state.services.instruction(pc);
    }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        at(pc);
        return r(state.memory, address, width);
    }
    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint64_t value) {
        at(pc);
        w(state.memory, state.observe, pc, address, width, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        state.push(pc, value);
    }
    void pop(std::uint32_t pc, unsigned reg) {
        at(pc);
        gp[reg] = state.pop();
    }
    void ret(std::uint32_t pc) {
        at(pc);
        state.pop();
    }
    void leave(std::uint32_t pc) {
        at(pc);
        gp[esp] = gp[ebp];
        gp[ebp] = state.pop();
    }
    template<class Call>
    void call(std::uint32_t pc, std::uint32_t next, Call invoke) {
        push(pc, next);
        invoke(state);
    }
    template<class Read64>
    void load(std::uint32_t pc, std::uint32_t address, Read64 read64) {
        at(pc);
        state.fp.push(static_cast<long double>(std::bit_cast<double>(read64(state.memory, address))));
    }
    template<class Spill>
    void spill(std::uint32_t pc, std::uint32_t address, Spill spill_double) {
        at(pc);
        w(state.memory, state.observe, pc, address, 8u, spill_double(state.fp.st(0), state.fp.status));
        state.fp.pop();
    }
};

// The CRT replaces the selected control-word bits and returns the prior CW.
// Use the real x87 word so its hardware-reserved bits and flags survive.
template<bool LiteralCallbacks = true, class State, class ReadControl, class LoadControl>
void set_control(State &state, ReadControl read_control, LoadControl load_control) {
    FloorFrame<State, LiteralCallbacks> frame{state};
    auto &[previous, requested, unused_dx, unused_bx, stack, base, unused_si, unused_di] = frame.gp;
    auto &flags = frame.flags;
    frame.push(0x32ece9u, base);
    frame.at(0x32eceau);
    base = stack;
    frame.push(0x32ececu, requested);
    frame.at(0x32ecedu);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("fwait");
#else
    throw std::runtime_error("Required TU1.5 x87 wait backend unavailable");
#endif
    frame.at(0x32eceeu);
    w(state.memory, state.observe, 0x32eceeu, base - 4u, 2u, read_control());
    previous = frame.read(0x32ecf1u, base + 0xcu);
    requested = frame.read(0x32ecf4u, base + 8u);
    requested = flags.logic(requested & frame.read(0x32ecf7u, base + 0xcu), 4);
    frame.at(0x32ecfau);
    previous = ~previous;
    previous = flags.logic(previous & frame.read(0x32ecfcu, base - 4u), 4);
    frame.at(0x32ecffu);
    previous = flags.logic(previous | requested, 4);
    frame.store(0x32ed01u, base + 0xcu, 4u, previous);
    load_control(std::uint16_t(frame.read(0x32ed04u, base + 0xcu, 2u)));
    const auto word = std::uint16_t(frame.read(0x32ed07u, base - 4u, 2u));
    previous = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(word)));
    frame.leave(0x32ed0bu);
    frame.ret(0x32ed0cu);
}

// Materialize the x87-rounded operand through the original double spill.
template<class State, class Read64, class Spill, class Round>
void round_current(State &state, Read64 read64, Spill spill, Round round) {
    FloorFrame frame{state};
    const auto &stack = state.gp[esp];
    frame.push(0x32eb88u, state.gp[ecx]);
    frame.push(0x32eb89u, state.gp[ecx]);
    frame.load(0x32eb8au, stack + 0xcu, read64);
    frame.at(0x32eb8eu);
    std::uint16_t hardware_status;
    state.fp.st(0) = round(state.fp.st(0), hardware_status);
    state.fp.status = (state.fp.status & ~0x200u) | (hardware_status & 0x200u);
    frame.spill(0x32eb90u, stack, spill);
    frame.load(0x32eb93u, stack, read64);
    frame.pop(0x32eb96u, ecx);
    frame.pop(0x32eb97u, ecx);
    frame.ret(0x32eb98u);
}

template<class State, class Read64, class Spill, class Control, class Round, class Classify,
         class ReportDomain, class ReportStatus>
void floor(State &state, Read64 read64, Spill spill, Control control, Round round,
           Classify classify_nonfinite, ReportDomain report_domain, ReportStatus report_status) {
    FloorFrame frame{state};
    auto &result = frame.gp[eax];
    auto &scratch = frame.gp[ecx];
    auto &saved_control = frame.gp[ebx];
    auto &stack = frame.gp[esp];
    auto &base = frame.gp[ebp];
    auto &mask = frame.gp[esi];
    auto &flags = frame.flags;

    frame.push(0x32b199u, base);
    frame.at(0x32b19au);
    base = stack;
    frame.push(0x32b19cu, scratch);
    frame.push(0x32b19du, scratch);
    frame.push(0x32b19eu, saved_control);
    frame.push(0x32b19fu, mask);
    frame.at(0x32b1a0u);
    mask = control_mask;
    frame.push(0x32b1a5u, mask);
    frame.at(0x32b1a6u);
    state.push(0x32b1a6u, r(state.memory, floor_control, 4u));
    frame.call(0x32b1acu, 0x32b1b1u, control);
    frame.load(0x32b1b1u, base + 8u, read64);
    frame.pop(0x32b1b4u, ecx);
    frame.pop(0x32b1b5u, ecx);
    frame.at(0x32b1b6u);
    saved_control = result;
    result = frame.read(0x32b1b8u, base + 0xeu);
    frame.push(0x32b1bbu, scratch);
    frame.at(0x32b1bcu);
    state.set(eax, flags.logic(result & 0x7ff0u, 2u), 2u);
    frame.at(0x32b1c0u);
    flags.minus(result & 0xffffu, 0x7ff0u, 2u);
    frame.push(0x32b1c4u, scratch);
    frame.spill(0x32b1c5u, stack, spill);
    frame.at(0x32b1c8u);
    if (flags.zf) {
        frame.call(0x32b1cau, 0x32b1cfu, classify_nonfinite);
        frame.at(0x32b1cfu);
        flags.logic(result, 4u);
        frame.pop(0x32b1d1u, ecx);
        frame.pop(0x32b1d2u, ecx);
        frame.at(0x32b1d3u);
        enum class Nonfinite { restore, domain, status };
        auto path = Nonfinite::status;
        if (!flags.zf && flags.sf == flags.of) {
            frame.at(0x32b1d5u);
            flags.minus(result, 2u, 4u);
            frame.at(0x32b1d8u);
            if (flags.zf || flags.sf != flags.of) path = Nonfinite::restore;
            else {
                frame.at(0x32b1dau);
                flags.minus(result, 3u, 4u);
                frame.at(0x32b1ddu);
                if (flags.zf) path = Nonfinite::domain;
            }
        }
        switch (path) {
        case Nonfinite::restore:
            frame.push(0x32b1f4u, mask);
            frame.push(0x32b1f5u, saved_control);
            frame.call(0x32b1f6u, 0x32b1fbu, control);
            frame.load(0x32b1fbu, base + 8u, read64);
            frame.pop(0x32b1feu, ecx);
            frame.pop(0x32b1ffu, ecx);
            frame.at(0x32b200u);
            break;
        case Nonfinite::domain:
            frame.load(0x32b1dfu, base + 8u, read64);
            frame.push(0x32b1e2u, saved_control);
            frame.push(0x32b1e3u, scratch);
            frame.push(0x32b1e4u, scratch);
            frame.spill(0x32b1e5u, stack, spill);
            frame.push(0x32b1e8u, floor_operation);
            frame.call(0x32b1eau, 0x32b1efu, report_domain);
            frame.at(0x32b1efu);
            stack = flags.plus(stack, 0x10u, 4u);
            frame.at(0x32b1f2u);
            break;
        case Nonfinite::status:
            frame.load(0x32b202u, base + 8u, read64);
            frame.push(0x32b205u, saved_control);
            frame.at(0x32b206u);
            state.fp.st(0) = add(state.fp.st(0),
                static_cast<long double>(std::bit_cast<double>(read64(state.memory, invalid_operand_bias))));
            frame.at(0x32b20cu);
            stack = flags.minus(stack, 0x10u, 4u);
            frame.spill(0x32b20fu, stack + 8u, spill);
            frame.load(0x32b213u, base + 8u, read64);
            frame.spill(0x32b216u, stack, spill);
            frame.push(0x32b219u, floor_operation);
            frame.push(0x32b21bu, 8u);
            frame.at(0x32b21du);
            frame.call(0x32b260u, 0x32b265u, report_status);
            frame.at(0x32b265u);
            stack = flags.plus(stack, 0x1cu, 4u);
            break;
        }
    } else {
        frame.call(0x32b21fu, 0x32b224u, round);
        frame.spill(0x32b224u, base - 8u, spill);
        frame.load(0x32b227u, base + 8u, read64);
        frame.pop(0x32b22au, ecx);
        frame.load(0x32b22bu, base - 8u, read64);
        frame.pop(0x32b22eu, ecx);
        frame.at(0x32b22fu);
        state.fp.comparison(state.fp.st(1), 2u);
        frame.at(0x32b231u);
        state.set(eax, state.fp.word(), 2u);
        frame.at(0x32b233u);
        flags.logic((result >> 8u) & 0x44u, 1u);
        frame.at(0x32b236u);
        bool report_precision = false;
        if (flags.pf) {
            frame.at(0x32b246u);
            flags.logic(saved_control & 0x20u, 1u);
            frame.at(0x32b249u);
            report_precision = flags.zf;
        }
        if (report_precision) {
            frame.load(0x32b24bu, base - 8u, read64);
            frame.push(0x32b24eu, saved_control);
            frame.at(0x32b24fu);
            stack = flags.minus(stack, 0x10u, 4u);
            frame.spill(0x32b252u, stack + 8u, spill);
            frame.load(0x32b256u, base + 8u, read64);
            frame.spill(0x32b259u, stack, spill);
            frame.push(0x32b25cu, floor_operation);
            frame.push(0x32b25eu, 0x10u);
            frame.call(0x32b260u, 0x32b265u, report_status);
            frame.at(0x32b265u);
            stack = flags.plus(stack, 0x1cu, 4u);
        } else {
            frame.push(0x32b238u, mask);
            frame.push(0x32b239u, saved_control);
            frame.call(0x32b23au, 0x32b23fu, control);
            frame.load(0x32b23fu, base - 8u, read64);
            frame.pop(0x32b242u, ecx);
            frame.pop(0x32b243u, ecx);
            frame.at(0x32b244u);
        }
    }
    frame.pop(0x32b268u, esi);
    frame.pop(0x32b269u, ebx);
    frame.leave(0x32b26au);
    frame.ret(0x32b26bu);
}

} // namespace halo2::native_tu15_crt_floor

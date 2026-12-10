#pragma once

#include "physics/runtime/native_tu15_partition_temporary_abi.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>

namespace halo2::native_physical_pressure_detail {
using physics_step_detail::f;
using physics_step_detail::r;
using physics_step_detail::w;
using native_world_leaves_detail::ordered_add_ss;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
inline constexpr std::uint32_t cache_manager = 0x4f2d34u;
inline constexpr std::uint32_t bitmap_bias = 0x4f2d4cu;
inline constexpr std::uint32_t retry_report = 0x4f2d4au;

template<class State, class Route> class Pressure {
    State &s;
    Route &route;
    decltype(State::gp) &gp;
    decltype(State::flags) &flags;

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        s.instruction_literal(pc);
        return r(s.memory, address, width);
    }
    void write(std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        s.instruction_literal(pc);
        w(s.memory, s.observe, pc, address, width, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        s.instruction_literal(pc);
        s.push(pc, value);
    }
    void pop(std::uint32_t pc, unsigned reg) {
        s.instruction_literal(pc);
        gp[reg] = s.pop();
    }
    std::uint32_t stack(unsigned offset) const { return gp[esp] + offset; }
    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(read(pc, address)));
    }
    static std::int32_t signed_word(std::uint32_t bits) {
        return std::bit_cast<std::int32_t>(bits);
    }

    bool next_resident_slot() {
        gp[eax] = gp[ebx] + 1u;
        flags.logic(gp[eax], 4);
        if (flags.sf != flags.of) return false;
        gp[esi] = read(0x14044du, gp[edi] + 0x38u);
        flags.minus(gp[eax], gp[esi], 4);
        if (flags.sf == flags.of) return false;
        gp[edx] = read(0x140454u, gp[edi] + 0x48u);
        do {
            gp[ecx] = flags.logic(gp[eax] & 31u, 4);
            gp[ebx] = flags.shift(1, gp[ecx], 4);
            gp[ecx] = flags.right(gp[eax], 5u, 4, true);
            const auto occupied = read(0x140471u, gp[edx] + gp[ecx] * 4u);
            if (flags.logic(occupied & gp[ebx], 4)) {
                flags.minus(gp[eax], 0xffffffffu, 4);
                return !flags.zf;
            }
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[eax], gp[esi], 4);
        } while (flags.sf != flags.of);
        return false;
    }

    bool counted_as_recent_or_busy() {
        gp[esi] = read(0x14048bu, gp[edi] + 0x24u);
        gp[ebx] = read(0x14048eu, gp[edi] + 0x44u);
        gp[esi] = flags.product(gp[esi], gp[eax]);
        const auto salt = std::uint16_t(read(0x140494u, gp[esi] + gp[ebx], 2));
        gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(salt)));
        gp[edx] = read(0x140498u, gp[esi] + gp[ebx] + 0x14u);
        gp[esi] = flags.plus(gp[esi], gp[ebx], 4);
        gp[ecx] = flags.logic(flags.shift(gp[ecx], 16u, 4) | gp[eax], 4);
        gp[ebx] = gp[eax];
        const auto window = read(0x1404a5u, stack(0x18u));
        gp[edx] = flags.plus(gp[edx], window, 4);
        const auto epoch = read(0x1404a9u, gp[ebp] + 0x38u);
        flags.minus(gp[edx], epoch, 4);
        if (!flags.cf) return true;
        gp[eax] = read(0x1404aeu, gp[ebp] + 0x24u);
        if (!flags.logic(gp[eax], 4)) return false;
        push(0x1404b5u, gp[ecx]);
        push(0x1404b6u, 0x1404b8u);
        route(s, gp[eax], 0x1404b6u, false);
        return flags.logic(gp[eax], 1) != 0;
    }

    std::uint32_t occupied_pages() {
        push(0x140430u, gp[ebx]);
        push(0x140431u, gp[ebp]);
        gp[ebp] = read(0x140432u, stack(0xcu));
        push(0x140436u, gp[esi]);
        push(0x140437u, gp[edi]);
        gp[edi] = read(0x140438u, gp[ebp] + 0x64u);
        write(0x14043bu, stack(0x14u), 0);
        gp[ebx] = flags.logic(0xffffffffu, 4);
        while (next_resident_slot()) {
            if (!counted_as_recent_or_busy()) continue;
            gp[ecx] = read(0x1404bcu, stack(0x14u));
            gp[eax] = read(0x1404c0u, gp[esi] + 4u);
            gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
            write(0x1404c5u, stack(0x14u), gp[ecx]);
        }
        gp[eax] = read(0x14047bu, stack(0x14u));
        pop(0x14047fu, edi);
        pop(0x140480u, esi);
        pop(0x140481u, ebp);
        pop(0x140482u, ebx);
        s.instruction_literal(0x140483u);
        (void)s.pop();
        gp[esp] += 8u;
        return gp[eax];
    }

    bool increase_for_retry() {
        flags.scalar_compare(s.xmm[0], scalar(0x12ee3du, 0x46a2bcu), false);
        if (!flags.cf) return true;
        flags.minus(read(0x12ee4au, retry_report, 1), gp[ebx] & 0xffu, 1);
        return !flags.zf;
    }

    bool adjust_bias() {
        auto &x = s.xmm;
        if (increase_for_retry()) {
            x[0] = scalar(0x12eecau, bitmap_bias);
            x[0] = ordered_add_ss(x[0], scalar(0x12eed2u, 0x46a12cu));
            return true;
        }
        flags.scalar_compare(x[0], scalar(0x12ee52u, 0x46a140u), false);
        if (!flags.cf) {
            x[0] = scalar(0x12ee5bu, bitmap_bias);
            x[0] = ordered_add_ss(x[0], scalar(0x12ee63u, 0x46a444u));
            return true;
        }
        x[2] = scalar(0x12ee6du, 0x46a0ccu);
        flags.scalar_compare(x[2], x[0], false);
        if (!flags.cf) {
            x[0] = scalar(0x12ee7au, bitmap_bias);
            x[0] = _mm_sub_ss(x[0], scalar(0x12ee82u, 0x46a12cu));
            return true;
        }
        x[2] = scalar(0x12ee8cu, 0x456914u);
        flags.scalar_compare(x[2], x[0], false);
        if (!flags.cf) {
            x[0] = scalar(0x12ee99u, bitmap_bias);
            x[0] = _mm_sub_ss(x[0], scalar(0x12eea1u, 0x46a444u));
            return true;
        }
        x[2] = scalar(0x12eeabu, 0x46a22cu);
        flags.scalar_compare(x[2], x[0], false);
        x[0] = scalar(0x12eeb6u, bitmap_bias);
        if (flags.cf) return false;
        x[0] = _mm_sub_ss(x[0], scalar(0x12eec0u, 0x46a18cu));
        return true;
    }

    void publish_bias() {
        auto &x = s.xmm;
        flags.minus(read(0x12ee29u, 0x474da1u, 1), gp[ebx] & 0xffu, 1);
        if (!flags.zf) {
            flags.minus(gp[esi], gp[ebx], 4);
            if (!flags.zf && flags.sf == flags.of) {
                if (adjust_bias())
                    write(0x12eedau, bitmap_bias, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[0])));
                flags.scalar_compare(x[1], x[0], false);
                if (flags.cf || flags.zf) {
                    x[1] = scalar(0x12eee7u, 0x46a11cu);
                    flags.scalar_compare(x[0], x[1], false);
                    if (flags.cf || flags.zf) return;
                }
            }
        }
        write(0x12eef4u, bitmap_bias, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[1])));
    }

public:
    Pressure(State &state, Route &children) : s(state), route(children), gp(state.gp), flags(state.flags) {}

    void notify() {
        auto &x = s.xmm;
        gp[eax] = read(0x12edf0u, cache_manager);
        x[1] = _mm_setzero_ps();
        push(0x12edf8u, gp[ebx]);
        push(0x12edf9u, gp[esi]);
        gp[esi] = read(0x12edfau, gp[eax] + 0x30u);
        gp[ebx] = flags.logic(0, 4);
        flags.minus(gp[esi], gp[ebx], 4);
        x[0] = x[1];
        if (!flags.zf && flags.sf == flags.of) {
            push(0x12ee06u, 5u);
            push(0x12ee08u, gp[eax]);
            push(0x12ee09u, 0x12ee0eu);
            const auto pages = occupied_pages();
            x[0] = _mm_cvtsi32_ss(x[0], signed_word(pages));
            gp[eax] = read(0x12ee12u, cache_manager);
            x[1] = _mm_cvtsi32_ss(x[1], signed_word(gp[esi]));
            x[0] = _mm_div_ss(x[0], x[1]);
            x[1] = _mm_setzero_ps();
        }
        write(0x12ee22u, gp[eax] + 0x2cu, 2u);
        publish_bias();
        pop(0x12eefcu, esi);
        write(0x12eefdu, retry_report, gp[ebx] & 0xffu, 1);
        pop(0x12ef03u, ebx);
        s.instruction_literal(0x12ef04u);
        (void)s.pop();
    }
};

template<class State, class Route> bool run(State &state, Route route) {
    if (!native_partition_temporary_detail::admitted(state)) return false;
    Pressure<State, Route>{state, route}.notify();
    return true;
}
} // namespace halo2::native_physical_pressure_detail

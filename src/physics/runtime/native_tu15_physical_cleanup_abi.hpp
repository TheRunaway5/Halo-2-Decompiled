#pragma once

#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include "physics/runtime/native_tu15_datum_delete_abi.hpp"
#include <bit>

namespace halo2::native_physical_cleanup_detail {
using physics_step_detail::r;
using physics_step_detail::w;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
inline constexpr std::uint32_t cleanup_pool = 0x4f2d28u;
inline constexpr std::uint32_t cleanup_pressure = 0x4ef1c0u;
inline constexpr std::uint32_t cache_epoch = 0x4f2d58u;
inline constexpr std::uint32_t no_slot = 0xffffffffu;
inline constexpr std::uint32_t batch_limit = 5u;

template<class State, class Route> class Cleanup {
    State &s;
    Route &route;
    decltype(State::gp) &gp;
    decltype(State::flags) &flags;

    std::uint32_t load(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        s.instruction_literal(pc);
        return r(s.memory, address, width);
    }
    void store(std::uint32_t pc, std::uint32_t address, std::uint32_t word) {
        s.instruction_literal(pc);
        w(s.memory, s.observe, pc, address, 4, word);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        s.instruction_literal(pc);
        s.push(pc, value);
    }
    void pop(std::uint32_t pc, unsigned reg) {
        s.instruction_literal(pc);
        gp[reg] = s.pop();
    }
    void child(std::uint32_t pc, std::uint32_t next, std::uint32_t owner) {
        push(pc, next);
        route(s, owner, pc, false);
    }
    std::uint32_t frame(unsigned offset) const { return gp[esp] + offset; }

    void next_slot() {
        gp[edx] = gp[eax] + 1u;
        gp[ecx] = gp[ebp];
        push(0x12ef95u, 0x12ef9au);
        auto eflags = s.other_flags | flags.bits();
        try {
            native_weapon_effect_integer_tu15_run(s.memory, 0x16ea60u, gp, eflags, s.services, s.observe);
        } catch (...) {
            s.other_flags = eflags & ~0x8d5u;
            flags.load(eflags);
            throw;
        }
        s.other_flags = eflags & ~0x8d5u;
        flags.load(eflags);
    }

    bool cache_is_current() {
        gp[eax] = load(0x12efc5u, gp[esi] + 0x70u);
        const auto epoch = load(0x12efc8u, cache_epoch);
        const auto recorded = std::bit_cast<std::int32_t>(gp[eax]);
        flags.minus(gp[eax], epoch, 4);
        if (recorded <= std::bit_cast<std::int32_t>(epoch)) return false;
        gp[eax] = load(0x12efd0u, gp[esi] + 0x50u);
        flags.logic(gp[eax], 4);
        return gp[eax] != 0;
    }

    void refresh_bitmap() {
        gp[eax] = load(0x12efd7u, gp[esi] + 0x50u);
        s.xmm[2] = _mm_setzero_ps();
        // The five original prefetch hints make no architectural data accesses.
        s.xmm[1] = s.xmm[2];
        gp[edx] = 2u;
        child(0x12eff8u, 0x12effdu, 0x12f800u);
        if (flags.logic(gp[eax], 4) != 0) return;
        push(0x12f001u, 2u);
        push(0x12f003u, gp[esi]);
        s.xmm[1] = s.xmm[2];
        child(0x12f007u, 0x12f00cu, 0x12f910u);
    }

    void drain() {
        push(0x12ef82u, gp[ebx]);
        push(0x12ef83u, gp[esi]);
        store(0x12ef84u, frame(0xcu), 0);
        gp[eax] = flags.logic(no_slot, 4);
        push(0x12ef8fu, gp[edi]);
        for (;;) {
            next_slot();
            flags.minus(gp[eax], no_slot, 4);
            if (gp[eax] == no_slot) break;

            gp[edi] = load(0x12efa3u, gp[ebp] + 0x24u);
            gp[esi] = load(0x12efa6u, gp[ebp] + 0x44u);
            gp[edi] = flags.product(gp[edi], gp[eax]);
            const auto salt = std::uint16_t(load(0x12efacu, gp[edi] + gp[esi], 2));
            gp[ebx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(salt)));
            gp[edi] = flags.plus(gp[edi], gp[esi], 4);
            gp[ebx] = flags.logic(flags.shift(gp[ebx], 16u, 4) | gp[eax], 4);
            store(0x12efb7u, frame(0x20u), gp[eax]);
            const auto removed = load(0x12efbbu, frame(0x10u));
            flags.minus(removed, batch_limit, 4);
            if (std::bit_cast<std::int32_t>(removed) >= std::int32_t(batch_limit)) break;

            gp[esi] = load(0x12efc2u, gp[edi] + 4u);
            if (!cache_is_current()) refresh_bitmap();
            // Reread the queued row after the bitmap calls.
            gp[edi] = load(0x12f00cu, gp[edi] + 4u);
            gp[edx] = load(0x12f00fu, cleanup_pool);
            const auto address = gp[edi] + 0xfu;
            const auto status = load(0x12f015u, address, 1);
            w(s.memory, s.observe, 0x12f015u, address, 1, flags.logic(status & 0xfbu, 1));
            gp[eax] = gp[ebx];
            push(0x12f01bu, 0x12f020u);
            if (!native_datum_delete_detail::run(s)) route(s, 0x16e8a0u, 0x12f01bu, false);
            const auto count = load(0x12f020u, frame(0x10u));
            store(0x12f020u, frame(0x10u), flags.increment(count, 4, false));
            gp[eax] = load(0x12f024u, frame(0x20u));
        }
        pop(0x12f02du, edi);
        pop(0x12f02eu, esi);
        pop(0x12f02fu, ebx);
    }

public:
    Cleanup(State &state, Route &children)
        : s(state), route(children), gp(state.gp), flags(state.flags) {}

    void run() {
        s.instruction_literal(0x12ef60u);
        gp[esp] = flags.minus(gp[esp], 0x14u, 4);
        push(0x12ef63u, gp[ebp]);
        gp[ebp] = load(0x12ef64u, cleanup_pool);
        s.set(eax, load(0x12ef6au, gp[ebp] + 0x29u, 1), 1, 0);
        if (flags.logic(gp[eax], 1) != 0) {
            const auto pressure = load(0x12ef75u, cleanup_pressure);
            flags.minus(pressure, 25u, 4);
            if (std::bit_cast<std::int32_t>(pressure) <= 25) drain();
        }
        pop(0x12f030u, ebp);
        s.instruction_literal(0x12f031u);
        gp[esp] = flags.plus(gp[esp], 0x14u, 4);
        s.instruction_literal(0x12f034u);
        (void)s.pop();
    }
};

template<class State, class Route> bool run(State &state, Route route) {
    if (!native_partition_temporary_detail::admitted(state)) return false;
    Cleanup<State, Route>{state, route}.run();
    return true;
}
} // namespace halo2::native_physical_cleanup_detail

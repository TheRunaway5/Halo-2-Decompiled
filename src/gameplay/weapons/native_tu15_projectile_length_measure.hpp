#pragma once

#include "gameplay/weapons/native_tu15_projectile_abi.hpp"

namespace halo2::native_projectile_length_measure {

// Both source owners form the same x87 X/Y/Z sum and use FCOMIP on the
// extended magnitude after saving its single-precision copy. The stack
// encoding of that write differs, so the following absolute-value PC is explicit.
template<bool LiteralCallbacks = true, class State>
void measure(State &state, std::uint32_t vector, std::uint32_t residue,
             std::uint32_t first, std::uint32_t absolute) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    native_raw_x87_detail::Scope<State> fp(state);
    const auto site = [&](std::uint32_t pc) {
        if constexpr (LiteralCallbacks) state.instruction_literal(pc);
        else if (state.services.instruction) state.services.instruction(pc);
    };
    const auto at = [&](std::uint32_t pc) { fp.io([&] { site(pc); }); };
    const auto load = [&](std::uint32_t pc, std::uint32_t address) {
        std::uint32_t bits;
        fp.io([&] {
            site(pc);
            bits = physics_step_detail::r(state.memory, address, 4);
        });
        fp.require_capacity(1);
        asm volatile("flds %0" :: "m"(bits) : "st");
    };

    load(first, vector + 8u);
    load(first + 3u, vector + 4u);
    load(first + 6u, vector);
    at(first + 8u); fp.require_capacity(1);
    asm volatile("fld %%st(0)" ::: "st");
    at(first + 10u); asm volatile("fmul %%st(1),%%st" ::: "st");
    at(first + 12u); fp.require_capacity(1);
    asm volatile("fld %%st(2)" ::: "st");
    at(first + 14u); asm volatile("fmul %%st(3),%%st" ::: "st");
    at(first + 16u); asm volatile("faddp %%st,%%st(1)" ::: "st", "st(1)");
    at(first + 18u); fp.require_capacity(1);
    asm volatile("fld %%st(3)" ::: "st");
    at(first + 20u); asm volatile("fmul %%st(4),%%st" ::: "st");
    at(first + 22u); asm volatile("faddp %%st,%%st(1)" ::: "st", "st(1)");
    at(first + 24u); asm volatile("fsqrt" ::: "st");
    at(first + 26u); asm volatile("fstp %%st(3)" ::: "st", "st(1)", "st(2)", "st(3)");
    at(first + 28u); asm volatile("fstp %%st(0)" ::: "st");
    at(first + 30u); asm volatile("fstp %%st(0)" ::: "st");
    at(first + 32u);
    native_projectile_abi::spill_single(fp, state, first + 32u, residue, false);
    at(absolute); asm volatile("fabs" ::: "st");
    load(absolute + 2u, 0x46a0ecu);
    at(absolute + 8u);
    unsigned char carry, equal, unordered;
    asm volatile("fcomip %%st(1),%%st\n\tsetb %0\n\tsete %1\n\tsetp %2"
                 : "=qm"(carry), "=qm"(equal), "=qm"(unordered) :: "cc", "st", "st(1)");
    state.flags.load(unsigned(carry) | (unsigned(equal) << 6u) | (unsigned(unordered) << 2u));
    at(absolute + 10u); asm volatile("fstp %%st(0)" ::: "st");
#else
    throw std::runtime_error("Original TU1.5 direction basis x87 backend unavailable");
#endif
}

} // namespace halo2::native_projectile_length_measure

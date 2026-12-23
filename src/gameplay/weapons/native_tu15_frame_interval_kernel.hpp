#pragma once
#include "gameplay/weapons/native_tu15_frame_effect_reset_kernel.hpp"
#include "physics/runtime/native_tu15_move_queries.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_frame_interval {
using native_frame_effect_reset::Word;
using native_frame_effect_reset::Interval;
using State = physics_world_runtime_detail::WorldState;
using Owner = native_frame_tick::Owner;

// 17ABC1/17AE01 -> 17AAE0. No CPU frame is installed during evaluation.
// The caller still owns the live register file. The old stack bytes are
// outputs for subsequent Xbox consumers, never the source of arguments.
inline bool evaluate(const Owner &owner, State &s, Interval arg, native_frame_effect_reset::Counts *counts) {
#if defined(__x86_64__) && !defined(_MSC_VER) && LDBL_MANT_DIG == 64
    using namespace native_frame_effect_reset;
    using native_move_queries::mul_ss;
    using enum native_object_tick_detail::boundary::Register;
    const bool velocity = arg.part == Interval::Part::velocity;
    auto &gp = s.gp;
    auto &x = s.xmm;
    const Word sp = gp[esp];
    if (std::endian::native != std::endian::little || s.active_mmx || s.fp.count >= 8 ||
        s.image != SourcePhysicsContactImage::TitleUpdate15 || &s.memory != &owner.bank ||
        sp < 20 || sp-20 < owner.low || sp > owner.high ||
        s.observe || !native_frame_effect_creation::eligible(owner, s.services, s.observe))
        return false;
    const Word index = velocity ? 0 : 3, low = 1u << index, width = low << 1;
    const bool main_base = gp[esi] & low, secondary_base = gp[edi] & low;
    const bool main_width = gp[esi] & width, secondary_width = gp[edi] & width;
    std::array<Word,5> residue;
    Word seed, factor, primary{}, secondary{};
    Inputs in(owner.bank);
    if (!in.load(sp-20, residue) || !in.load(arg.seed, seed) || !in.load(0x46a160, factor) ||
        ((main_base || main_width) && !in.load(std::uint64_t(gp[ebx])+0x6c, primary)) ||
        ((secondary_base || secondary_width) && !in.load(std::uint64_t(gp[ebx])+0x70, secondary)))
        return false;
    const std::array ranges{Range{sp-20, 20}, Range{arg.seed, 4}};
    for (auto range : ranges)
        if (!owner.unwatched(owner.receipts, range.address, range.bytes)) return false;
    Window out(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!out) return false;

    // Bounds are independent. TU1.5 subtracts the original lower bound
    // before applying the width modifiers. Keep the NaN destination order.
    const auto scalar = [](Word bits) { return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(bits))); };
    const auto bits = [](__m128 value) { return Word(_mm_cvtsi128_si32(_mm_castps_si128(value))); };
    x[1] = scalar(arg.lower);
    x[0] = main_base ? mul_ss(scalar(primary), x[1]) : x[1];
    const Word primary_base = bits(x[0]);
    if (secondary_base) x[2] = mul_ss(scalar(secondary), x[0]);
    const Word base = secondary_base ? bits(x[2]) : primary_base;
    x[0] = _mm_sub_ss(scalar(arg.upper), x[1]);
    const Word delta = bits(x[0]);
    if (main_width) x[0] = x[1] = mul_ss(scalar(primary), x[0]);
    const Word primary_delta = bits(x[0]);
    if (secondary_width) x[1] = mul_ss(scalar(secondary), x[0]);
    const Word span = secondary_width ? bits(x[1]) : primary_delta;

    const Word next = seed * 1664525u + 1013904223u, sample = next >> 16;
    long double result;
    asm volatile("fildl %1\n\tfmuls %2\n\tfmuls %3\n\tfadds %4\n\tfstpt %0"
                 : "=m"(result) : "m"(sample), "m"(factor), "m"(span), "m"(base) : "st");

    // Respect write serials, including overwritten argument slots. Every
    // address was checked before arithmetic and no span crosses a callback.
    publish(out, sp-4, arg.upper);
    publish(out, sp-8, arg.lower);
    publish(out, sp-12, arg.seed);
    publish(out, sp-16, velocity ? 0x17abcbu : 0x17ae0eu);
    publish(out, sp-20, gp[ebp]);
    publish(out, sp-8, arg.lower);
    if (main_base) publish(out, sp-8, primary_base);
    if (secondary_base) publish(out, sp-8, base);
    publish(out, sp-12, delta);
    if (main_width) publish(out, sp-12, primary_delta);
    if (secondary_width) publish(out, sp-12, span);
    publish(out, arg.seed, next);
    publish(out, sp-4, sample);
    s.fp.push(result);
    gp[eax] = s.flags.logic(sample, 4);
    gp[ecx] = index+1;
    gp[edx] = index;
    owner.cursor = 0x17ab9b;
    if (counts) {
        ++counts->intervals;
        counts->stores += out.writes();
    }
    return true;
#else
    return false;
#endif
}

inline bool sample(const Owner &owner, State &s, Interval arg) {
    auto *counts = native_frame_effect_reset::metrics();
    if (evaluate(owner, s, arg, counts)) return true;
    if (counts) ++counts->interval_fallbacks;
    return false;
}
} // namespace halo2::native_frame_interval

#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "gameplay/weapons/native_tu15_frame_effect_reset.hpp"

namespace halo2::native_update_common::actions {

// TU1.5 uses memory operands for the interval. Widening a denormal
// before an operation with a quiet NaN can set an extra exception bit.
template<bool Multiply>
inline long double event_operand(long double value, Word bits) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if constexpr (Multiply) asm volatile("fmuls %1" : "+t"(value) : "m"(bits));
    else asm volatile("fadds %1" : "+t"(value) : "m"(bits));
    return value;
#else
    throw std::runtime_error("Required TU1.5 interval arithmetic unavailable");
#endif
}

// Event definitions select one of two adjacent streams. Velocity and
// offset share the same interval sampler, but draw a different number
// of values when the selected magnitude is zero.
template<Word Entry, class State, class Route>
struct EffectMotion : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;
    using Base::tag; using Base::tag_offset;
    static constexpr Word streams = 0x4f3cd8, instances = 0x4f0414;
    static constexpr Word inverse_range = 0x46a160, zero = 0x46a0e8, one = 0x46a0d0;
    static constexpr Word directions = 0x44b8e8, fallback = 0x474d04;
    struct Modifiers { Word primary, secondary; };
    struct Direction { Word x, y, z; };
    using Ext = long double;

    Word choose_stream() {
        g[ecx] = f.read(0x17aab0, instances);
        g[eax] = tag_offset(g[eax]);
        g[edx] = tag(0x17aabe, g[ecx], g[eax]);
        g[eax] = flags.right(f.read(0x17aac2, g[edx]), 2, 4, false);
        const bool shared = flags.logic(g[eax] & 1, 1) != 0;
        g[eax] = f.read(0x17aac9, streams);
        if (!shared) g[eax] = flags.plus(g[eax], sizeof(Word), 4);
        return leave(0x17aad3, 0);
    }

    // TU1.5 uses the high unsigned half of the updated seed. The
    // returned integer is always nonnegative, even for a wrapped seed.
    Word draw(Word load, Word store, Word address) {
        const Word seed = f.read(load, address);
        g[eax] = flags.plus(flags.product(seed, 1664525u), 1013904223u, 4);
        f.store(store, address, g[eax]);
        g[eax] = flags.right(g[eax], 16, 4, false);
        return g[eax];
    }

    void fraction(Word write, Word read, Word scale, Word address) {
        flags.logic(g[eax], 4);
        f.store(write, address, g[eax]);
        auto &st = s.fp;
        st.push(static_cast<Ext>(fp::si(f.read(read, address))));
        st.st(0) = event_operand<true>(st.st(0), f.read(scale, inverse_range));
    }

    __m128 factor(const Fields &values, Word site, Word offset) {
        return _mm_set_ss(fp::f(f.field(site, values, offset)));
    }

    Word sample() {
        auto &x = s.xmm;
        x[1] = f.scalar(0x17aae0, g[esp] + 8);
        s.set(ecx, g[edx], 1);
        g[eax] = flags.shift(1, g[edx], 4);
        f.push(0x17aaef, g[ebp]);
        const Word arg = g[esp] + 8;
        const Fields arguments(s.memory, arg, 12);
        g[ebp] = f.field(0x17aaf0, arguments, 0);
        const Fields scale(s.memory, g[ebx] + 0x6c, sizeof(Modifiers));

        // Scale the base and the unscaled width independently. The
        // ordered publications matter when an argument aliases the seed.
        x[0] = x[1];
        const bool scale_base = flags.logic(g[esi] & g[eax], 4) != 0;
        f.write_scalar(0x17aaf9, arg + 4, x[0]);
        if (scale_base) {
            x[0] = mul_ss(factor(scale, 0x17ab01, 0), x[1]);
            f.write_scalar(0x17ab0a, arg + 4, x[0]);
        }
        if (flags.logic(g[edi] & g[eax], 4)) {
            x[2] = mul_ss(factor(scale, 0x17ab14, 4), x[0]);
            f.write_scalar(0x17ab1d, arg + 4, x[2]);
        }
        x[0] = factor(arguments, 0x17ab23, 8);
        g[ecx] = g[edx] + 1;
        g[eax] = flags.shift(1, g[ecx], 4);
        x[0] = _mm_sub_ss(x[0], x[1]);
        f.write_scalar(0x17ab37, arg, x[0]);
        if (flags.logic(g[esi] & g[eax], 4)) {
            x[1] = mul_ss(factor(scale, 0x17ab41, 0), x[0]);
            x[0] = x[1];
            f.write_scalar(0x17ab4d, arg, x[0]);
        }
        if (flags.logic(g[edi] & g[eax], 4)) {
            x[1] = mul_ss(factor(scale, 0x17ab57, 4), x[0]);
            f.write_scalar(0x17ab60, arg, x[1]);
        }
        draw(0x17ab66, 0x17ab74, g[ebp]);
        fraction(0x17ab7c, 0x17ab80, 0x17ab8c, arg + 8);
        g[ebp] = pop(0x17ab92);
        auto &result = s.fp.st(0);
        result = event_operand<true>(result, f.field(0x17ab93, arguments, 0));
        result = event_operand<false>(result, f.field(0x17ab97, arguments, 4));
        return leave(0x17ab9b, 12);
    }

    void spill(Word pc, Word address) {
        auto &st = s.fp;
        f.store(pc, address, native_tu15_x87::single_spill(st.st(0), st.status));
        st.pop();
    }

    bool nonzero() {
        auto &st = s.fp;
        // FUCOMIP distinguishes signalling NaNs from quiet NaNs. FCOMIP
        // would also set the invalid-operation bit for quiet inputs.
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto a = st.st(0), b = st.st(1);
        unsigned char carry, equal, unordered;
        asm volatile("fldt %4\n\tfldt %3\n\tfucomip %%st(1),%%st\n\tsetb %0\n\tsete %1\n\tsetp %2\n\tfstp %%st(0)"
                     : "=qm"(carry), "=qm"(equal), "=qm"(unordered) : "m"(a), "m"(b) : "cc", "st");
        flags.cf = carry; flags.zf = equal; flags.pf = unordered;
        flags.af = flags.sf = flags.of = false;
        st.status &= ~0x200u;
        st.pop();
#else
        throw std::runtime_error("Required TU1.5 event comparison unavailable");
#endif
        st.pop();
        s.set(eax, flags.bits() | 2u, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        return flags.pf;
    }

    void sample_part() {
        using namespace native_frame_effect_reset;
        constexpr bool velocity = Entry == 0x17aba0;
        if constexpr (std::is_convertible_v<State*,physics_world_runtime_detail::WorldState*>) {
            constexpr auto part = velocity ? Interval::Part::velocity : Interval::Part::offset;
            const auto *provider = Provider::current;
            if (!f.trace && provider && provider->frame && provider->sample &&
                provider->sample(*provider->frame, s, {part, g[edx], g[ecx], g[eax]})) return;
        }
        // Tracing, faults and overlapping data still expose the argument
        // writes and the original register file to the child.
        constexpr Word base = velocity ? 0x17abc1 : 0x17ae01;
        f.push(base, g[eax]);
        f.push(base + 1, g[ecx]);
        f.push(base + 2, g[edx]);
        g[edx] = velocity ? flags.logic(0, 4) : 3;
        call(velocity ? 0x17abc6 : 0x17ae09, 0x17aae0);
    }

    Word offset() {
        auto &x = s.xmm;
        auto &st = s.fp;
        {
            const Fields args(s.memory, g[esp]+4, 16);
            g[eax] = f.field(0x17adf0, args, 12);
            g[ecx] = f.field(0x17adf4, args, 8);
            g[edx] = f.field(0x17adf8, args, 0);
            f.push(0x17adfc, g[ebp]);
            g[ebp] = f.field(0x17adfd, args, 4);
        }
        sample_part();
        const Word magnitude = g[esp]+12;
        spill(0x17ae0e, magnitude);
        st.push(fp::ext(fp::f(f.read(0x17ae12, zero))));
        st.push(fp::ext(fp::f(f.read(0x17ae18, magnitude))));
        const Word out = g[ebp];
        if (!nonzero()) {
            g[edx] = f.read(0x17ae93, fallback);
            const Fields v(s.memory, g[edx], sizeof(Direction));
            g[eax] = f.field(0x17ae99, v, 0);
            f.store(0x17ae9b, out, g[eax]);
            g[ecx] = f.field(0x17ae9e, v, 4);
            f.store(0x17aea1, out+4, g[ecx]);
            g[edx] = f.field(0x17aea4, v, 8);
            f.store(0x17aea7, out+8, g[edx]);
            return leave(0x17aeaa, 16, ebp);
        }
        g[ecx] = f.read(0x17ae26, g[esp]+8);
        draw(0x17ae2a, 0x17ae37, g[ecx]);
        g[eax] = flags.product(g[eax], 1026);
        x[0] = f.scalar(0x17ae42, magnitude);
        g[eax] = flags.right(g[eax], 16, 4, false) * 3;
        g[ecx] = directions + 4*g[eax];
        const Fields v(s.memory, g[ecx], sizeof(Direction));
        g[eax] = f.field(0x17ae58, v, 0);
        g[edx] = out;
        f.store(0x17ae5c, out, g[eax]);
        g[eax] = f.field(0x17ae5e, v, 4);
        f.store(0x17ae61, out+4, g[eax]);
        g[ecx] = f.field(0x17ae64, v, 8);
        f.store(0x17ae67, out+8, g[ecx]);
        const Fields row(s.memory, out, sizeof(Direction));
        x[1] = mul_ss(factor(row, 0x17ae6a, 0), x[0]);
        f.write_scalar(0x17ae73, out, x[1]);
        x[1] = x[0];
        x[1] = mul_ss(x[1], factor(row, 0x17ae7b, 4));
        x[0] = mul_ss(x[0], factor(row, 0x17ae80, 8));
        f.write_scalar(0x17ae85, out+4, x[1]);
        f.write_scalar(0x17ae8a, out+8, x[0]);
        return leave(0x17ae8f, 16, ebp);
    }

    void trig(bool cosine) {
        auto &st = s.fp;
        std::uint16_t status;
        auto &value = st.st(0);
        value = cosine ? native_tu15_x87::fcos(value, status) : native_tu15_x87::fsin(value, status);
        st.status = (st.status & ~0x600u) | (status & 0x600u);
    }

    // Rotate the initial direction about the sampled unit axis. Preserve
    // the source evaluation order of the dot product and cross product,
    // including partially written output if the destination is interrupted.
    void rotate(Word out, Word seed) {
        auto &x = s.xmm;
        auto &st = s.fp;
        st.push(st.st(0));
        g[eax] = f.read(0x17ac6c, seed);
        trig(false);
        g[eax] = flags.plus(flags.product(g[eax], 1664525u), 1013904223u, 4);
        f.store(0x17ac7b, seed, g[eax]);

        const Fields vector(s.memory, out, sizeof(Direction));
        x[0] = factor(vector, 0x17ac7d, 0);
        x[1] = factor(vector, 0x17ac82, 4);
        g[eax] = flags.right(g[eax], 16, 4, false);
        x[2] = factor(vector, 0x17ac8a, 0);
        x[7] = factor(vector, 0x17ac8f, 4);
        g[eax] = flags.product(g[eax], 1026);
        const Word sp = g[esp];
        spill(0x17ac9a, sp+0x40);
        g[eax] = flags.right(g[eax], 16, 4, false);
        trig(true);
        g[ecx] = g[eax] * 3;
        g[edx] = directions + g[ecx] * sizeof(Word);
        const Fields axis(s.memory, g[edx], sizeof(Direction));
        g[eax] = f.field(0x17acb0, axis, 0);
        g[ecx] = f.field(0x17acb2, axis, 4);
        g[edx] = f.field(0x17acb5, axis, 8);

        const Fields scratch(s.memory, sp+0x10, 0x34);
        f.store(0x17acb8, sp+0x10, g[eax]);
        x[3] = factor(scratch, 0x17acbc, 0);
        x[0] = mul_ss(x[0], x[3]);
        f.store(0x17acc6, sp+0x14, g[ecx]);
        x[4] = factor(scratch, 0x17acca, 4);
        x[1] = mul_ss(x[1], x[4]);
        x[0] = moves::add_ss(x[0], x[1]);
        x[1] = factor(vector, 0x17acd8, 8);
        x[7] = mul_ss(x[7], x[3]);
        f.store(0x17ace1, sp+0x18, g[edx]);
        x[5] = factor(scratch, 0x17ace5, 8);
        x[1] = mul_ss(x[1], x[5]);
        x[0] = moves::add_ss(x[0], x[1]);
        x[1] = f.scalar(0x17acf3, one);
        x[2] = mul_ss(x[2], x[5]);
        spill(0x17acff, sp+0x3c);
        x[6] = factor(scratch, 0x17ad03, 0x2c);
        x[1] = _mm_sub_ss(x[1], x[6]);
        x[0] = mul_ss(x[0], x[1]);
        x[1] = _mm_sub_ss(mul_ss(factor(vector, 0x17ad11, 8), x[3]), x[2]);
        x[2] = _mm_sub_ss(mul_ss(factor(vector, 0x17ad1e, 0), x[4]), x[7]);
        x[7] = mul_ss(factor(vector, 0x17ad2b, 0), x[6]);
        x[6] = factor(vector, 0x17ad34, 4);
        x[3] = mul_ss(x[3], x[0]);
        x[7] = moves::add_ss(x[7], x[3]);
        x[3] = factor(vector, 0x17ad41, 8);
        x[6] = mul_ss(x[6], x[5]);
        x[3] = mul_ss(x[3], x[4]);
        x[6] = _mm_sub_ss(x[6], x[3]);
        x[3] = factor(scratch, 0x17ad52, 0x30);
        x[6] = mul_ss(x[6], x[3]);
        x[7] = _mm_sub_ss(x[7], x[6]);
        x[6] = factor(scratch, 0x17ad60, 0x2c);
        f.write_scalar(0x17ad66, out, x[7]);
        x[7] = factor(vector, 0x17ad6b, 4);
        x[1] = mul_ss(x[1], x[3]);
        x[7] = mul_ss(x[7], x[6]);
        x[4] = mul_ss(x[4], x[0]);
        x[7] = _mm_sub_ss(moves::add_ss(x[7], x[4]), x[1]);
        x[1] = mul_ss(factor(vector, 0x17ad84, 8), x[6]);
        x[0] = mul_ss(x[0], x[5]);
        x[1] = moves::add_ss(x[1], x[0]);
        x[2] = mul_ss(x[2], x[3]);
        x[1] = _mm_sub_ss(x[1], x[2]);
        f.write_scalar(0x17ad9d, out+4, x[7]);
        f.write_scalar(0x17ada2, out+8, x[1]);
    }

    Word velocity() {
        auto &x = s.xmm;
        auto &st = s.fp;
        g[esp] = flags.minus(g[esp], 12, 4);
        {
            const Fields args(s.memory, g[esp]+16, 36);
            g[ecx] = f.field(0x17aba3, args, 16);
            g[edx] = f.field(0x17aba7, args, 0);
            f.push(0x17abab, g[ebx]);
            f.push(0x17abac, g[ebp]);
            g[ebp] = f.field(0x17abad, args, 8);
            f.push(0x17abb1, g[esi]);
            g[esi] = f.field(0x17abb2, args, 28);
            f.push(0x17abb6, g[edi]);
            g[edi] = f.field(0x17abb7, args, 32);
            g[ebx] = g[eax];
            g[eax] = f.field(0x17abbd, args, 20);
        }
        sample_part();
        const Word sp = g[esp], out = g[ebp];
        const Fields args(s.memory, sp+0x20, 36);
        spill(0x17abcb, sp+0x34);
        s.set(ecx, f.template field<1>(0x17abcf, args, 28), 1);
        x[1] = factor(args, 0x17abd3, 24);
        s.set(eax, 4, 1);
        const bool primary = flags.logic(g[ecx] & 4, 1) != 0;
        x[0] = x[1];
        f.write_scalar(0x17abe0, sp+0x28, x[0]);
        const Fields scale(s.memory, g[ebx]+0x6c, sizeof(Modifiers));
        if (primary) {
            x[0] = mul_ss(factor(scale, 0x17abe8, 0), x[1]);
            f.write_scalar(0x17abf1, sp+0x28, x[0]);
        }
        if (flags.logic(f.template field<1>(0x17abf7, args, 32) & 4, 1)) {
            x[1] = mul_ss(factor(scale, 0x17abfd, 4), x[0]);
            f.write_scalar(0x17ac06, sp+0x28, x[1]);
        }
        g[ecx] = f.field(0x17ac0c, args, 0);
        draw(0x17ac10, 0x17ac1d, g[ecx]);
        fraction(0x17ac24, 0x17ac28, 0x17ac34, sp+0x3c);

        g[eax] = f.field(0x17ac3a, args, 4);
        const Fields original(s.memory, g[eax], sizeof(Direction));
        g[esi] = f.field(0x17ac3e, original, 0);
        g[edx] = out;
        f.store(0x17ac42, out, g[esi]);
        g[esi] = f.field(0x17ac44, original, 4);
        st.st(0) = event_operand<true>(st.st(0), f.field(0x17ac47, args, 8));
        st.push(fp::ext(fp::f(f.read(0x17ac4b, zero))));
        f.store(0x17ac51, out+4, g[esi]);
        g[eax] = f.field(0x17ac54, original, 8);
        f.position(0x17ac57);
        st.push(st.st(1));
        f.store(0x17ac59, out+8, g[eax]);
        if (nonzero()) rotate(out, g[ecx]);
        else st.pop();

        const Fields vector(s.memory, out, sizeof(Direction));
        x[1] = factor(vector, 0x17adab, 0);
        x[0] = factor(args, 0x17adb0, 20);
        g[eax] = f.field(0x17adb6, args, 12);
        x[1] = mul_ss(x[1], x[0]);
        f.write_scalar(0x17adbe, g[eax], x[1]);
        x[1] = factor(vector, 0x17adc2, 4);
        const Fields saved(s.memory, sp, 32);
        g[edi] = f.pop(0x17adc7, saved);
        x[1] = mul_ss(x[1], x[0]);
        f.write_scalar(0x17adcc, g[eax]+4, x[1]);
        x[1] = factor(vector, 0x17add1, 8);
        g[esi] = f.pop(0x17add6, saved);
        g[ebp] = f.pop(0x17add7, saved);
        x[1] = mul_ss(x[1], x[0]);
        f.write_scalar(0x17addc, g[eax]+8, x[1]);
        g[ebx] = f.pop(0x17ade1, saved);
        return f.finish(0x17ade5, 12, 36, saved);
    }

    Word run() {
        if constexpr (Entry == 0x17aab0) return choose_stream();
        if constexpr (Entry == 0x17aae0) return sample();
        if constexpr (Entry == 0x17aba0) return velocity();
        if constexpr (Entry == 0x17adf0) return offset();
    }
};
} // namespace halo2::native_update_common::actions

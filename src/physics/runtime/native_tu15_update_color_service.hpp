#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

// TU1.5 stores a current and a base RGB triple for each change-color
// channel. Only the unoverridden channels sample authored permutations.
template<Word Entry, class State, class Route>
struct ColorService : Service<Entry, State, Route> {
    static_assert(Entry == 0xc0270);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::pop; using Base::tag; using Base::tag_offset;
    decltype((s.xmm)) x = s.xmm;
    decltype((s.fp)) st = s.fp;
    struct Color { float hue, saturation, value; };
    struct Choice { float weight; Color first, second; Word variant; };
    static_assert(sizeof(Choice) == 32 && offsetof(Choice, variant) == 28);
    static constexpr Word total = 16, index = 20, offset = 24, fraction = 28, definition = 32;
    static constexpr Word variant = 36, last = 40, count = 44, base = 48, source = 52;
    static constexpr Word choices = 56, sample = 60, first = 64, second = 76, result = 88;
    static constexpr Word enabled = 108, eligible = 112, one = 0x46a0d0;
    Word read(Word pc, Word slot) { return f.read(pc, g[esp] + slot); }
    void write(Word pc, Word slot, Word value) { f.store(pc, g[esp] + slot, value); }
    __m128 scalar(Word pc, Word slot) { return f.scalar(pc, g[esp] + slot); }
    void store(Word pc, Word slot, __m128 value) { f.write_scalar(pc, g[esp] + slot, value); }
    long double real(Word pc, Word address) { return fp::ext(fp::f(f.read(pc, address))); }
    void spill(Word pc, Word slot) {
        f.position(pc);
        write(pc, slot, fp::u(fp::spill(st.st(0))));
        st.pop();
    }
    void modulo(Word pc) {
        st.st(0) = std::fabs(st.st(0));
        write(pc, choices, fp::u(fp::spill(st.st(0))));
        f.position(pc + 4);
        std::array<std::byte, 8> divisor;
        s.memory.read(0x46a1d0, divisor);
        if (f.trace) f.trace->events.push_back(tick::wide_event(0, pc + 4, 0x46a1d0, 8, divisor.data()));
        st.push(static_cast<long double>(std::bit_cast<double>(divisor)));
        call(pc + 10, 0x37dc0a);
    }
    void seed_term(Word pc, Word address, Word factor) {
        st.push(real(pc, address));
        st.st(0) = fp::mul(st.st(0), real(pc + (pc == 0xc03ad ? 4 : 3), factor));
        st.st(1) = fp::add(st.st(1), st.st(0));
        st.pop();
    }
    void sample_channel() {
        st.push(static_cast<long double>(fp::si(read(0xc0378, index))));
        x[0] = _mm_setzero_ps();
        write(0xc037f, last, none); write(0xc0387, eligible, g[ecx]);
        spill(0xc038b, fraction);
        write(0xc038f, variant, g[ecx]);
        st.push(real(0xc0393, g[edi] + 108));
        store(0xc0396, total, x[0]);
        st.st(0) = fp::mul(st.st(0), real(0xc039c, 0x46a47c));
        seed_term(0xc03a2, g[edi] + 100, 0x46a478);
        seed_term(0xc03ad, g[esp] + fraction, 0x46a474);
        seed_term(0xc03b9, g[edi] + 104, 0x46a470);
        modulo(0xc03c6);
        spill(0xc03d5, sample);
        st.push(real(0xc03d9, g[esp] + fraction));
        st.st(0) = fp::mul(st.st(0), real(0xc03dd, 0x46a46c));
        st.st(0) = fp::add(st.st(0), real(0xc03e3, g[edi] + 104));
        modulo(0xc03e8);
        s.set(ecx, f.read(0xc03f7, g[edi] + 177, 1), 1);
        flags.minus(g[ecx], 255, 1);
        spill(0xc0400, fraction);
        if (!flags.zf) {
            g[eax] = read(0xc0406, definition);
            g[eax] = f.read(0xc040a, g[eax] + 56);
            if (flags.minus(g[eax], none, 4)) {
                g[edx] = f.read(0xc0412, 0x4f0414);
                g[eax] = flags.logic(g[eax] & 0xffff, 4);
                g[ecx] = Word(std::int8_t(g[ecx]));
                g[eax] = flags.shift(g[eax], 4, 4);
                g[ecx] = flags.product(g[ecx], 56);
                g[eax] = tag(0xc0426, g[edx], g[eax]);
                g[edx] = f.read(0xc042a, g[eax] + 84);
                g[eax] = f.read(0xc042d, g[edx] + g[ecx]);
                write(0xc0430, variant, g[eax]);
            }
        }
    }
    bool accumulate() {
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[ebp], 4);
        if (flags.zf || flags.sf) return false;
        g[eax] = f.read(0xc043e, g[esi] + 4);
        write(0xc0441, choices, g[eax]);
        do {
            g[edx] = flags.logic(f.read(0xc0445, g[eax] + offsetof(Choice, variant)), 4);
            if (flags.zf || !flags.minus(g[edx], read(0xc044c, variant), 4)) {
                g[esi] = read(0xc0452, eligible);
                x[0] = f.scalar(0xc0456, g[eax]);
                x[0] = add_ss(x[0], scalar(0xc045a, total));
                g[edx] = flags.shift(1, g[ecx] & 255, 4);
                write(0xc0467, last, g[ecx]);
                store(0xc046b, total, x[0]);
                g[esi] = flags.logic(g[esi] | g[edx], 4);
                write(0xc0473, eligible, g[esi]);
            }
            g[ecx] = flags.increment(g[ecx], 4, false);
            g[eax] = flags.plus(g[eax], sizeof(Choice), 4);
            flags.minus(g[ecx], g[ebp], 4);
        } while (flags.sf != flags.of);
        g[eax] = flags.logic(read(0xc047f, eligible), 4);
        return !flags.zf;
    }
    bool choose() {
        x[0] = scalar(0xc049d, sample);
        g[esi] = read(0xc04a3, choices);
        x[1] = x[7]; x[0] = mul_ss(x[0], x[2]);
        g[ecx] = flags.logic(0, 4);
        do {
            g[edx] = flags.shift(1, g[ecx] & 255, 4);
            if (flags.logic(g[eax] & g[edx], 4)) {
                flags.minus(g[ecx], read(0xc04bb, last), 4);
                x[2] = f.scalar(0xc04bf, g[esi]);
                x[2] = add_ss(x[2], x[1]); x[1] = x[2];
                if (flags.zf) return true;
                flags.scalar_compare(x[1], x[0], false);
                if (!flags.cf) return true;
            }
            g[ecx] = flags.increment(g[ecx], 4, false);
            g[esi] = flags.plus(g[esi], sizeof(Choice), 4);
            flags.minus(g[ecx], g[ebp], 4);
        } while (flags.sf != flags.of);
        return false;
    }
    void blend() {
        x[0] = mul_ss(x[0], x[4]);
        x[1] = mul_ss(x[1], x[6]);
        x[0] = add_ss(x[0], x[1]);
    }
    void interpolate() {
        x[5] = f.scalar(0xc04ea, one);
        x[6] = scalar(0xc04f2, fraction);
        x[4] = x[5];
        g[ecx] = g[esi] + 4; g[edx] = g[esp] + first;
        x[4] = _mm_sub_ss(x[4], x[6]);
        call(0xc0506, 0x1343e0);
        g[ecx] = g[esi] + 16; g[edx] = g[esp] + second;
        call(0xc0512, 0x1343e0);
        st.push(real(0xc0517, g[esp] + first));
        st.st(0) = fp::sub(st.st(0), real(0xc051b, g[esp] + second));
        x[0] = scalar(0xc051f, first); x[1] = scalar(0xc0525, second);
        st.st(0) = std::fabs(st.st(0));
        st.push(real(0xc052d, 0x46a0cc));
        std::swap(st.st(0), st.st(1));
        s.compare_and_pop(st.st(1));
        st.pop();
        // Cross the hue seam along the shorter arc.
        if (!flags.cf && !flags.zf) {
            flags.scalar_compare(x[1], x[0], false);
            if (!flags.cf && !flags.zf) {
                x[0] = add_ss(x[0], x[5]);
                store(0xc0544, first, x[0]);
            } else {
                x[1] = add_ss(x[1], x[5]);
                store(0xc0550, second, x[1]);
            }
        }
        blend();
        flags.scalar_compare(x[0], x[5], false);
        store(0xc0565, result, x[0]);
        if (!flags.cf && !flags.zf) {
            x[0] = _mm_sub_ss(x[0], x[5]);
            store(0xc0571, result, x[0]);
        }
        x[0] = scalar(0xc0577, first + 4); x[1] = scalar(0xc057d, second + 4);
        blend();
        x[1] = scalar(0xc058f, second + 8);
        store(0xc0595, result + 4, x[0]);
        x[0] = scalar(0xc059b, first + 8);
        blend();
        g[ecx] = g[ebx]; g[edx] = g[esp] + result;
        store(0xc05b3, result + 8, x[0]);
        call(0xc05b9, 0x134510);
        g[eax] = read(0xc05be, count);
    }
    void authored() {
        g[edx] = f.read(0xc0358, 0x474c70);
        g[ebp] = f.read(0xc035e, g[edx]);
        g[ecx] = g[ebx];
        f.store(0xc0362, g[ecx], g[ebp]);
        g[ebp] = f.read(0xc0364, g[edx] + 4);
        f.store(0xc0367, g[ecx] + 4, g[ebp]);
        g[edx] = f.read(0xc036a, g[edx] + 8);
        f.store(0xc036d, g[ecx] + 8, g[edx]);
        g[ebp] = f.read(0xc0370, g[esi]);
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[ebp], 4);
        if (flags.zf || flags.sf) {
            x[7] = _mm_setzero_ps(); x[5] = f.scalar(0xc033f, one);
            return;
        }
        sample_channel();
        if (!accumulate()) x[7] = _mm_setzero_ps();
        else {
            x[2] = scalar(0xc048b, total);
            x[7] = _mm_setzero_ps();
            flags.scalar_compare(x[2], x[7], false);
            if (!flags.cf && !flags.zf) {
                if (choose()) interpolate();
                else {
                    x[5] = f.scalar(0xc04d9, one);
                    g[eax] = read(0xc04e1, count);
                }
                return;
            }
        }
        g[eax] = read(0xc05ca, count);
        x[5] = f.scalar(0xc033f, one);
    }
    void clamp_lane(Word origin, Word load, Word retry, Word channel) {
        flags.scalar_compare(x[7], f.scalar(origin, g[ebx] + channel), false);
        if (channel) f.write_scalar(0xc05e7, g[ebx], x[0]);
        if (!flags.cf && !flags.zf) x[0] = x[7];
        else {
            x[0] = f.scalar(load, g[ebx] + channel);
            flags.scalar_compare(x[0], x[5], false);
            x[0] = x[5];
            if (flags.cf || flags.zf) x[0] = f.scalar(retry, g[ebx] + channel);
        }
    }
    void clamp() {
        clamp_lane(0xc0347, 0xc05d3, 0xc05df, 0);
        clamp_lane(0xc05e3, 0xc05f2, 0xc05ff, 4);
        flags.scalar_compare(x[7], f.scalar(0xc0604, g[ebx] + 8), false);
        f.write_scalar(0xc0608, g[ebx] + 4, x[0]);
        if (!flags.cf && !flags.zf) x[5] = x[7];
        else {
            x[0] = f.scalar(0xc0614, g[ebx] + 8);
            flags.scalar_compare(x[0], x[5], false);
            if (flags.cf || flags.zf) x[5] = x[0];
        }
        g[ecx] = read(0xc0621, base);
        f.write_scalar(0xc0625, g[ebx] + 8, x[5]);
        g[edx] = g[ebx];
        g[ebp] = f.read(0xc062c, g[edx]);
        g[esi] = g[ecx];
        f.store(0xc0630, g[esi], g[ebp]);
        g[ebp] = f.read(0xc0632, g[edx] + 4);
        f.store(0xc0635, g[esi] + 4, g[ebp]);
        g[edx] = f.read(0xc0638, g[edx] + 8);
        f.store(0xc063b, g[esi] + 8, g[edx]);
    }
    void channel() {
        g[ecx] = read(0xc0300, definition);
        g[esi] = f.read(0xc0304, g[ecx] + 176);
        g[esi] = flags.plus(g[esi], read(0xc030a, offset), 4);
        g[ecx] = 1;
        write(0xc0313, eligible, g[ecx]);
        g[ecx] = g[edx];
        g[edx] = flags.shift(read(0xc0319, eligible), g[ecx] & 255, 4);
        g[ecx] = read(0xc031f, enabled);
        if (flags.logic(g[ecx] & g[edx], 4)) {
            g[ebp] = flags.plus(g[ebp], g[ebx], 4);
            g[ecx] = f.read(0xc0329, g[ebp]);
            g[edx] = g[ebx];
            f.store(0xc032e, g[edx], g[ecx]);
            g[ecx] = f.read(0xc0330, g[ebp] + 4);
            f.store(0xc0333, g[edx] + 4, g[ecx]);
            g[ecx] = f.read(0xc0336, g[ebp] + 8);
            f.store(0xc0339, g[edx] + 8, g[ecx]);
            x[7] = _mm_setzero_ps(); x[5] = f.scalar(0xc033f, one);
        } else authored();
        clamp();
        {
            const Fields cursor(s.memory, g[esp] + index, 8);
            g[edx] = f.field(0xc063e, cursor, 0);
            g[esi] = f.field(0xc0642, cursor, 4);
        }
        g[edx] = flags.increment(g[edx], 4, false);
        g[esi] = flags.plus(g[esi], 16, 4);
        g[ecx] = flags.plus(g[ecx], sizeof(Color), 4);
        g[ebx] = flags.plus(g[ebx], sizeof(Color), 4);
        flags.minus(g[edx], g[eax], 4);
        write(0xc0652, index, g[edx]); write(0xc0656, offset, g[esi]); write(0xc065a, base, g[ecx]);
    }
    Word run() {
        g[esp] = flags.minus(g[esp], 84, 4);
        g[eax] = read(0xc0273, 88);
        f.object_table(0xc0277);
        g[ecx] = f.read(0xc0280, 0x4f0414);
        g[eax] = this->object_offset(g[eax]);
        f.push(0xc028e, g[edi]);
        g[edi] = f.body(0xc028f, g[edx], g[eax]);
        g[eax] = tag_offset(f.read(0xc0293, g[edi]));
        g[edx] = tag(0xc029d, g[ecx], g[eax]);
        g[ecx] = signed_word(f.read(0xc02a1, g[edi] + 0x126, 2));
        write(0xc02a8, 20, g[edx]);
        g[edx] = signed_word(f.read(0xc02ac, g[edi] + 0x124, 2));
        // TU1.5 uses unsigned reciprocal division after sign extension.
        g[eax] = g[edx] / (2 * sizeof(Color));
        g[edx] = flags.logic(0, 4);
        g[ecx] = flags.plus(g[ecx], g[edi], 4);
        flags.minus(g[eax], g[edx], 4);
        write(0xc02ca, 32, g[eax]);
        write(0xc02ce, 8, g[edx]);
        if (!flags.zf && flags.sf == flags.of) {
            f.push(0xc02d8, g[ebx]); f.push(0xc02d9, g[ebp]);
            g[ebp] = read(0xc02da, 108);
            f.push(0xc02de, g[esi]);
            g[esi] = g[ecx] + g[eax]*12;
            g[ebp] = flags.minus(g[ebp], g[ecx], 4);
            write(0xc02e7, offset, g[edx]);
            g[ebx] = g[ecx];
            write(0xc02ed, base, g[esi]);
            write(0xc02f1, source, g[ebp]);
            for (;;) {
                channel();
                if (flags.sf == flags.of) break;
                g[ebp] = read(0xc02f7, source);
            }
            g[esi] = pop(0xc0664); g[ebp] = pop(0xc0665); g[ebx] = pop(0xc0666);
        }
        g[eax] = read(0xc0667, 92);
        f.push(0xc066b, 1); f.push(0xc066d, g[eax]);
        call(0xc066e, 0x3dd00);
        g[edi] = pop(0xc0673);
        g[esp] = flags.plus(g[esp], 84, 4);
        return leave(0xc0677, 12);
    }
};
} // namespace halo2::native_update_common::actions

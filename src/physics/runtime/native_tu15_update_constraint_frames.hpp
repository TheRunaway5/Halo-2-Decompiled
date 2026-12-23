#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"
#include "physics/runtime/native_tu15_frame_stores.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct ConstraintFrames : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;
    using Base::x; using Base::load_vector; using Base::store_vector; using Base::aligned_frame;

    using Field = native_frame_stores::Field;
    static_assert(Entry == 0x1e01a0);
    static Word signed_byte(Word b) { return Word(std::int32_t(std::int8_t(b))); }
    Word arg(Word pc, Word offset) { return f.read(pc, g[ebp]+offset); }
    Word local(Word pc, Word offset) { return f.read(pc, g[esp]+offset); }
    void save(Word pc, Word offset, Word value) { f.store(pc, g[esp]+offset, value); }
    void publish(Word base, std::initializer_list<Field> fields) {
        native_frame_stores::publish(f, base, fields);
    }

    // A row contains a signed node key. Scan the component's optional
    // list in order even when the default node remains the selected one.
    void first_keys() {
        const Word sp = g[esp];
        g[eax] = arg(0x1e01b4, 32);
        g[eax] = signed_word(f.read(0x1e01b7, g[eax]+4, 2));
        save(0x1e01bb, 28, g[eax]);
        flags.minus(g[eax], none, 4);
        save(0x1e01c5, 64, g[eax]);
        if (flags.zf) {
            g[ecx] = arg(0x1e01cb, 16);
            s.set(eax, f.read(0x1e01ce, g[ecx]+0x104, 1), 1, 0);
        } else {
            g[edx] = arg(0x1e01d6, 16);
            s.set(eax, f.read(0x1e01d9, g[edx]+g[eax]+4, 1), 1, 0);
        }
        g[edx] = signed_byte(g[eax]);
        g[eax] = arg(0x1e01e0, 8);
        g[eax] = f.read(0x1e01e3, g[eax]+0x70);
        g[ecx] = flags.shift(g[edx]*3, 5, 4);
        g[esi] = g[eax]+g[ecx];
        {
            const Fields list(s.memory, g[esi]+0x48, 8);
            g[eax] = f.field(0x1e01ef, list, 4);
            g[esi] = f.field(0x1e01f2, list, 0);
        }
        g[esi] = signed_byte(f.read(0x1e01f5, g[esi], 1));
        save(0x1e01f8, 80, g[eax]);
        g[eax] = arg(0x1e01fc, 12);
        g[eax] = f.read(0x1e01ff, g[eax]+0x48);
        g[eax] = f.read(0x1e0202, g[eax]+0x3c);
        g[esi] = flags.shift(g[esi]*9, 4, 4);
        g[esi] = flags.plus(g[esi], g[eax], 4);
        save(0x1e020d, 72, g[eax]);
        g[eax] = local(0x1e0211, 80);
        flags.logic(g[eax], 4);
        publish(sp, {{0x1e0217,76,4,g[edx]}, {0x1e021b,68,4,g[ecx]},
                     {0x1e021f,60,4,g[esi]}, {0x1e0223,24,4,0}});
        if (!flags.zf && flags.sf == flags.of) {
            g[edx] = arg(0x1e022d, 8);
            g[eax] = f.read(0x1e0230, g[edx]+0x70);
            g[edx] = f.read(0x1e0233, g[eax]+g[ecx]+0x48);
            g[eax] = local(0x1e0237, 28);
            save(0x1e023b, 136, g[edx]);
            g[edx] = local(0x1e0242, 24);
            do {
                g[esi] = local(0x1e0250, 136);
                g[edx] = signed_byte(f.read(0x1e0257, g[esi]+g[edx], 1));
                g[esi] = local(0x1e025b, 72);
                g[edx] = flags.shift(g[edx]*9, 4, 4);
                flags.minus(f.read(0x1e0265, g[esi]+g[edx], 2), g[eax]&0xffff, 2);
                if (flags.zf) break;
                g[edx] = local(0x1e026b, 24);
                g[esi] = local(0x1e026f, 80);
                g[edx] = flags.increment(g[edx], 4, false);
                flags.minus(g[edx], g[esi], 4);
                save(0x1e0276, 24, g[edx]);
            } while (flags.sf != flags.of);
            g[esi] = local(0x1e027c, 60);
            g[edx] = local(0x1e0280, 76);
        } else g[eax] = local(0x1e0286, 28);
        s.set(esi, f.read(0x1e028a, g[esi], 2), 2, 0);
        flags.minus(g[esi]&0xffff, g[eax]&0xffff, 2);
    }

    bool second_keys() {
        s.set(eax, f.read(0x1e041d, g[esi]+6, 2), 2, 0);
        flags.minus(g[eax]&0xffff, 0xffff, 2);
        if (flags.zf) return false;
        g[eax] = signed_word(g[eax]);
        flags.minus(g[eax], none, 4);
        save(0x1e0431, 60, g[eax]);
        if (flags.zf) {
            g[eax] = arg(0x1e0437, 16);
            s.set(eax, f.read(0x1e043a, g[eax]+0x104, 1), 1, 0);
        } else {
            g[edx] = arg(0x1e0442, 16);
            s.set(eax, f.read(0x1e0445, g[edx]+g[eax]+4, 1), 1, 0);
        }
        g[eax] = signed_byte(g[eax]);
        flags.minus(g[eax], none, 4);
        save(0x1e044f, 76, g[eax]);
        if (flags.zf) return false;

        g[ecx] = arg(0x1e0459, 8);
        g[edx] = f.read(0x1e045c, g[ecx]+0x70);
        g[edi] = flags.shift(g[eax]*3, 5, 4);
        g[ecx] = g[edx]+g[edi];
        const Fields list(s.memory, g[ecx]+0x48, 8);
        g[edx] = f.field(0x1e0468, list, 4);
        g[ecx] = f.field(0x1e046b, list, 0);
        g[ecx] = signed_byte(f.read(0x1e046e, g[ecx], 1));
        save(0x1e0471, 28, g[edx]);
        g[edx] = arg(0x1e0475, 12);
        g[edx] = f.read(0x1e0478, g[edx]+0x48);
        g[edx] = f.read(0x1e047b, g[edx]+0x3c);
        g[ecx] = flags.shift(g[ecx]*9, 4, 4);
        g[ecx] = flags.plus(g[ecx], g[edx], 4);
        save(0x1e0486, 72, g[edx]);
        g[edx] = local(0x1e048a, 28);
        flags.logic(g[edx], 4);
        save(0x1e0490, 64, g[edi]);
        save(0x1e0494, 24, 0);
        if (!flags.zf && flags.sf == flags.of) {
            g[edx] = arg(0x1e049e, 8);
            g[eax] = f.read(0x1e04a1, g[edx]+0x70);
            g[edx] = f.read(0x1e04a4, g[eax]+g[edi]+0x48);
            g[eax] = local(0x1e04a8, 24);
            save(0x1e04ac, 68, g[edx]);
            g[edx] = local(0x1e04b0, 72);
            do {
                g[edi] = local(0x1e04b4, 68);
                g[eax] = signed_byte(f.read(0x1e04b8, g[edi]+g[eax], 1));
                g[edi] = g[eax]*9;
                s.set(eax, f.read(0x1e04bf, g[esi]+6, 2), 2, 0);
                g[edi] = flags.shift(g[edi], 4, 4);
                flags.minus(f.read(0x1e04c6, g[edi]+g[edx], 2), g[eax]&0xffff, 2);
                if (flags.zf) break;
                g[eax] = local(0x1e04cc, 24);
                g[edi] = local(0x1e04d0, 28);
                g[eax] = flags.increment(g[eax], 4, false);
                flags.minus(g[eax], g[edi], 4);
                save(0x1e04d7, 24, g[eax]);
            } while (flags.sf != flags.of);
            g[edi] = local(0x1e04dd, 64);
            g[eax] = local(0x1e04e1, 76);
        }
        s.set(ecx, f.read(0x1e04e5, g[ecx], 2), 2, 0);
        flags.minus(g[ecx]&0xffff, f.read(0x1e04e8, g[esi]+6, 2), 2);
        return true;
    }

    // Unpack a 3x4 matrix into four aligned vectors. The two sites
    // differ in when the outer caller recovers its first key and base.
    template<bool First>
    void converted(Word out) {
        constexpr Word head = First ? 0x1e02c0 : 0x1e051e;
        constexpr Word rest = First ? 0x1e02e8 : 0x1e053f;
        const Word sp = g[esp];
        const Fields pair(s.memory, sp+0x58, 16);
        x[0] = _mm_set_ss(fp::f(f.field(head, pair, 0)));
        x[1] = _mm_set_ss(fp::f(f.field(head+6, pair, 12)));
        f.write_scalar(head+12, out, x[0]);
        x[0] = f.scalar(head+16, sp+0x5c);
        f.write_scalar(head+22, out+4, x[0]);
        x[0] = f.scalar(head+27, sp+0x60);
        if constexpr (First) {
            g[ecx] = local(0x1e02e1, 68);
            g[esi] = arg(0x1e02e5, 32);
        }
        f.write_scalar(rest, out+8, x[0]);
        x[0] = _mm_setzero_ps();
        f.write_scalar(rest+8, out+12, x[0]);
        f.write_scalar(rest+13, out+16, x[1]);
        x[1] = f.scalar(rest+18, sp+0x68);
        f.write_scalar(rest+24, out+20, x[1]);
        x[1] = f.scalar(rest+29, sp+0x6c);
        f.write_scalar(rest+35, out+24, x[1]);
        x[1] = f.scalar(rest+40, sp+0x70);
        f.write_scalar(rest+46, out+28, x[0]);
        f.write_scalar(rest+51, out+32, x[1]);
        x[1] = f.scalar(rest+56, sp+0x74);
        f.write_scalar(rest+62, out+36, x[1]);
        x[1] = f.scalar(rest+67, sp+0x78);
        f.write_scalar(rest+73, out+40, x[1]);
        x[1] = f.scalar(rest+78, sp+0x7c);
        f.write_scalar(rest+84, sp+32, x[1]);
        x[1] = f.scalar(rest+90, sp+0x80);
        f.write_scalar(rest+99, sp+36, x[1]);
        x[1] = f.scalar(rest+105, sp+0x84);
        if constexpr (First) {
            f.write_scalar(0x1e035a, sp+40, x[1]);
            f.write_scalar(0x1e0360, sp+44, x[0]);
            x[1] = load_vector(0x1e0366, sp+32);
            f.write_scalar(0x1e036b, out+44, x[0]);
            store_vector(0x1e0370, out+48, x[1]);
        } else f.write_scalar(0x1e05b1, out+44, x[0]);
    }

    void direct_first(Word out) {
        g[esi] = arg(0x1e0379, 32);
        const Word input = g[esi], sp = g[esp];
        {
            const Fields row(s.memory, input+12, 12);
            x[0] = _mm_set_ss(fp::f(f.field(0x1e037c, row, 8)));
            g[eax] = f.field(0x1e0381, row, 0);
            x[1] = _mm_set_ss(fp::f(f.field(0x1e0384, row, 4)));
        }
        publish(out, {{0x1e0389,0,4,g[eax]}, {0x1e038b,4,4,bits(x[1])}, {0x1e0390,8,4,bits(x[0])}});
        x[0] = _mm_setzero_ps();
        f.write_scalar(0x1e0398, out+12, x[0]);
        direct_row(out+16, input+24, 0x1e039d, edx, true);
        direct_row(out+32, input+36, 0x1e03bc, eax, false);
        x[1] = f.scalar(0x1e03db, input+48);
        f.write_scalar(0x1e03e0, sp+32, x[1]);
        x[1] = f.scalar(0x1e03e6, input+52);
        f.write_scalar(0x1e03eb, sp+36, x[1]);
        x[1] = f.scalar(0x1e03f1, input+56);
        f.write_scalar(0x1e03f6, sp+44, x[0]);
        f.write_scalar(0x1e03fc, sp+40, x[1]);
        x[0] = load_vector(0x1e0402, sp+32);
        store_vector(0x1e0407, out+48, x[0]);
        x[0] = _mm_setzero_ps();
    }
    static Word bits(__m128 v) { return fp::u(_mm_cvtss_f32(v)); }
    void direct_row(Word out, Word input, Word pc, unsigned first, bool second_before_first) {
        const Fields row(s.memory, input, 12);
        x[1] = _mm_set_ss(fp::f(f.field(pc, row, 8)));
        if (second_before_first) {
            x[2] = _mm_set_ss(fp::f(f.field(pc+5, row, 4)));
            g[first] = f.field(pc+10, row, 0);
        } else {
            g[first] = f.field(pc+5, row, 0);
            x[2] = _mm_set_ss(fp::f(f.field(pc+8, row, 4)));
        }
        const Word write = pc+13;
        const Word step = pc==0x1e05b8 ? 2 : 3;
        publish(out, {{write,0,4,g[first]}, {write+step,4,4,bits(x[2])},
                      {write+step+5,8,4,bits(x[1])}, {write+step+10,12,4,bits(x[0])}});
    }
    void direct_second(Word out) {
        const Word input = g[esi], sp = g[esp];
        direct_row(out, input+64, 0x1e05b8, eax, true);
        direct_row(out+16, input+76, 0x1e05d6, ecx, true);
        direct_row(out+32, input+88, 0x1e05f5, edx, false);
        x[1] = f.scalar(0x1e0614, input+100);
        f.write_scalar(0x1e0619, sp+32, x[1]);
        x[1] = f.scalar(0x1e061f, input+104);
        f.write_scalar(0x1e0624, sp+36, x[1]);
        x[1] = f.scalar(0x1e062a, input+108);
    }

    void first() {
        first_keys();
        if (flags.zf) return direct_first(g[edi]);
        g[eax] = local(0x1e0296, 64);
        g[ecx] = signed_word(g[esi]);
        f.push(0x1e029d, g[eax]);
        g[eax] = arg(0x1e029e, 8);
        f.push(0x1e02a1, g[ecx]);
        g[esi] = g[esp]+0x94;
        call(0x1e02a9, 0x1e0690);
        g[edx] = g[esp]+0x54;
        f.push(0x1e02b2, g[edx]);
        g[edx] = arg(0x1e02b3, 32);
        g[edx] = flags.plus(g[edx], 8, 4);
        g[ecx] = g[esi];
        call(0x1e02bb, 0x145560);
        converted<true>(g[edi]);
    }

    void second() {
        if (flags.zf) return direct_second(g[ebx]);
        g[edx] = local(0x1e04f2, 60);
        g[ecx] = signed_word(g[ecx]);
        f.push(0x1e04f9, g[edx]);
        g[edx] = g[eax];
        g[eax] = arg(0x1e04fc, 8);
        f.push(0x1e04ff, g[ecx]);
        g[esi] = g[esp]+0x94;
        call(0x1e0507, 0x1e0690);
        g[edx] = g[esp]+0x54;
        f.push(0x1e0510, g[edx]);
        g[edx] = arg(0x1e0511, 32);
        g[edx] = flags.plus(g[edx], 60, 4);
        g[ecx] = g[esi];
        call(0x1e0519, 0x145560);
        converted<false>(g[ebx]);
    }

    Word fallback() {
        g[ecx] = f.read(0x1e065c, g[ecx]+60);
        g[ecx] = flags.plus(g[ecx], 128, 4);
        f.push(0x1e0665, g[edi]);
        f.push(0x1e0666, g[ecx]);
        g[ecx] = g[ebx];
        call(0x1e0669, 0x2e44d0);
        g[ecx] = f.read(0x1e066e, 0x52be48);
        call(0x1e0674, 0x3161e0);
        g[edx] = arg(0x1e0679, 28);
        g[edi] = pop(0x1e067c);
        g[esi] = pop(0x1e067d);
        f.store(0x1e067e, g[edx], g[eax]);
        g[ebx] = pop(0x1e0680);
        g[esp] = g[ebp];
        return leave(0x1e0683, 28, ebp);
    }

    Word run() {
        aligned_frame(0xb4);
        f.push(0x1e01ac, g[ebx]);
        g[ebx] = arg(0x1e01ad, 20);
        f.push(0x1e01b0, g[esi]);
        f.push(0x1e01b1, g[edi]);
        g[edi] = g[eax];
        first();
        g[edx] = arg(0x1e040e, 8);
        g[eax] = f.read(0x1e0411, g[edx]+0x70);
        g[ecx] = f.read(0x1e0414, g[ecx]+g[eax]+0x40);
        g[edx] = arg(0x1e0418, 24);
        f.store(0x1e041b, g[edx], g[ecx]);
        if (!second_keys()) return fallback();
        second();
        g[eax] = arg(0x1e062f, 8);
        f.write_scalar(0x1e0632, g[esp]+44, x[0]);
        f.write_scalar(0x1e0638, g[esp]+40, x[1]);
        x[0] = load_vector(0x1e063e, g[esp]+32);
        store_vector(0x1e0643, g[ebx]+48, x[0]);
        g[ecx] = f.read(0x1e0647, g[eax]+0x70);
        g[edx] = f.read(0x1e064a, g[edi]+g[ecx]+0x40);
        g[eax] = arg(0x1e064e, 28);
        f.store(0x1e0651, g[eax], g[edx]);
        g[edi] = pop(0x1e0653);
        g[esi] = pop(0x1e0654);
        g[ebx] = pop(0x1e0655);
        g[esp] = g[ebp];
        return leave(0x1e0658, 28, ebp);
    }
};
} // namespace halo2::native_update_common::actions

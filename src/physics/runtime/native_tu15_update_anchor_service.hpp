#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

// TU1.5 FCB00 -> BB300. Orient an unparented object at its authored
// marker, then compose the new transform with its current object basis.
template<Word Entry, class State, class Route>
struct AnchorService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::pop; using Base::object_offset;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word headers = moves::object::globals::object_headers;
    static constexpr Word one = 0x46a0d0, two = 0x46a11c, half = 0x46a0cc;
    struct Vector { Word x, y, z; };
    struct Pair {
        Fields normal, axis;
        Pair(State &s, Word n, Word a) : normal(s.memory, n, sizeof(Vector)), axis(s.memory, a, sizeof(Vector)) {
            // The reads are interleaved. Either fallback may remap the other.
            if (normal.bytes.size() != sizeof(Vector) || axis.bytes.size() != sizeof(Vector))
                normal.bytes = axis.bytes = {};
        }
    };
    __m128 component(Word pc, const Fields &v, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, v, offset)));
    }

    bool usable_axis() {
        {
            const Pair vectors(s, g[edi], g[esp] + 0x70);
            x[0] = component(0xfcb77, vectors.normal, offsetof(Vector, y));
            x[3] = component(0xfcb7c, vectors.axis, offsetof(Vector, y));
            x[1] = component(0xfcb82, vectors.normal, offsetof(Vector, x));
            x[4] = component(0xfcb86, vectors.axis, offsetof(Vector, x));
            x[2] = component(0xfcb8c, vectors.axis, offsetof(Vector, z));
        }
        x[7] = f.scalar(0xfcb92, one);
        x[0] = mul_ss(x[0], x[3]);
        x[1] = mul_ss(x[1], x[4]);
        x[0] = add_ss(x[0], x[1]);
        x[1] = mul_ss(f.scalar(0xfcba6, g[edi] + 8), x[2]);
        x[0] = add_ss(x[0], x[1]);
        x[0] = add_ss(x[0], x[7]);
        x[0] = mul_ss(x[0], f.scalar(0xfcbb7, two));
        flags.scalar_compare(x[0], f.scalar(0xfcbbf, 0x46a0ec), false);
        f.write_scalar(0xfcbc6, g[esp] + 12, x[0]);
        return !flags.cf && !flags.zf;
    }

    void rotation_axis() {
        auto &st = s.fp;
        st.push(fp::ext(fp::f(f.read(0xfcbd2, g[esp] + 12))));
        {
            const Fields normal(s.memory, g[edi], sizeof(Vector));
            x[0] = component(0xfcbd6, normal, 8);
            st.st(0) = physics_solver_detail::root(st.st(0));
            x[1] = mul_ss(component(0xfcbdd, normal, 4), x[2]);
            x[0] = _mm_sub_ss(mul_ss(x[0], x[3]), x[1]);
            x[1] = mul_ss(component(0xfcbee, normal, 0), x[2]);
            x[2] = mul_ss(component(0xfcbf6, normal, 8), x[4]);
            x[1] = _mm_sub_ss(x[1], x[2]);
            x[2] = mul_ss(component(0xfcc03, normal, 4), x[4]);
            x[4] = mul_ss(component(0xfcc0c, normal, 0), x[3]);
            x[2] = _mm_sub_ss(x[2], x[4]);
            x[4] = x[7];
        }
        f.store(0xfcc1b, g[esp] + 12, fp::u(fp::spill(st.st(0))));
        st.pop();
        x[5] = f.scalar(0xfcc1f, g[esp] + 12);
        x[4] = _mm_div_ss(x[4], x[5]);
        x[5] = mul_ss(x[5], f.scalar(0xfcc29, half));
        x[1] = mul_ss(x[1], x[4]);
        x[0] = mul_ss(x[0], x[4]);
        x[3] = x[1];
        x[1] = f.scalar(0xfcc3c, g[esp] + 0x60);
        x[2] = mul_ss(x[2], x[4]);
        x[4] = x[2];
        x[2] = mul_ss(x[5], x[5]);
        x[2] = mul_ss(x[2], f.scalar(0xfcc50, two));
        x[2] = _mm_sub_ss(x[2], x[7]);
    }

    void rotate() {
        rotation_axis();
        x[6] = x[0];
        {
            const Fields axis(s.memory, g[esp] + 0x58, 8);
            x[0] = component(0xfcc5f, axis, 4);
            x[1] = mul_ss(x[1], x[4]);
            x[7] = mul_ss(x[0], x[3]);
            x[1] = add_ss(x[1], x[7]);
            x[7] = mul_ss(component(0xfcc74, axis, 0), x[6]);
            x[1] = add_ss(x[1], x[7]);
        }
        x[7] = f.scalar(0xfcc82, two);
        x[5] = mul_ss(x[5], x[7]);
        x[1] = mul_ss(x[1], x[7]);
        f.write_scalar(0xfcc92, g[esp] + 12, x[5]);
        {
            const Fields local(s.memory, g[esp], 0x64);
            x[5] = mul_ss(component(0xfcc98, local, 0x60), x[3]);
            x[7] = mul_ss(x[0], x[4]);
            x[5] = _mm_sub_ss(x[5], x[7]);
            x[5] = mul_ss(x[5], component(0xfccad, local, 12));
            x[7] = mul_ss(component(0xfccb3, local, 0x58), x[2]);
            x[5] = add_ss(x[5], x[7]);
            x[7] = mul_ss(x[1], x[6]);
            x[5] = add_ss(x[5], x[7]);
            x[7] = component(0xfcccc, local, 0x60);
        }
        f.write_scalar(0xfccd2, g[esp] + 16, x[5]);
        x[7] = mul_ss(x[7], x[6]);
        x[5] = x[4];
        {
            const Fields local(s.memory, g[esp], 0x64);
            x[5] = mul_ss(x[5], component(0xfccdf, local, 0x58));
            x[5] = _mm_sub_ss(x[5], x[7]);
            x[5] = mul_ss(x[5], component(0xfcce9, local, 12));
            x[7] = x[3];
            x[3] = mul_ss(x[3], component(0xfccf2, local, 0x58));
            x[7] = mul_ss(x[7], x[1]);
            x[5] = add_ss(x[5], x[7]);
            x[7] = x[0];
            x[0] = mul_ss(x[0], x[6]);
            x[4] = mul_ss(x[4], x[1]);
            x[1] = component(0xfcd0b, local, 0x60);
            x[0] = _mm_sub_ss(x[0], x[3]);
            x[0] = mul_ss(x[0], component(0xfcd15, local, 12));
        }
        x[7] = mul_ss(x[7], x[2]);
        x[5] = add_ss(x[5], x[7]);
        f.write_scalar(0xfcd23, g[esp] + 20, x[5]);
        x[0] = add_ss(x[0], x[4]);
        x[1] = mul_ss(x[1], x[2]);
        x[0] = add_ss(x[0], x[1]);
        f.write_scalar(0xfcd35, g[esp] + 24, x[0]);
    }

    // Degenerate dot product. TU1.5 uses two cross products instead
    // of the half-angle expression, also for an unordered comparison.
    void project() {
        {
            const Pair vectors(s, g[edi], g[esp] + 0x58);
            x[2] = component(0xfcd40, vectors.axis, 8);
            x[0] = component(0xfcd46, vectors.normal, 4);
            x[3] = component(0xfcd4b, vectors.axis, 4);
            x[5] = component(0xfcd51, vectors.normal, 0);
            x[1] = component(0xfcd55, vectors.normal, 8);
            x[4] = component(0xfcd5a, vectors.axis, 0);
            x[0] = mul_ss(x[0], x[2]);
            x[1] = mul_ss(x[1], x[3]);
            x[5] = mul_ss(x[5], x[2]);
            x[2] = mul_ss(component(0xfcd6c, vectors.normal, 0), x[3]);
            x[3] = mul_ss(component(0xfcd74, vectors.normal, 4), x[4]);
            x[2] = _mm_sub_ss(x[2], x[3]);
            x[3] = component(0xfcd81, vectors.normal, 8);
            x[0] = _mm_sub_ss(x[0], x[1]);
            x[1] = mul_ss(component(0xfcd8a, vectors.normal, 8), x[4]);
            x[4] = mul_ss(component(0xfcd93, vectors.normal, 4), x[2]);
            x[1] = _mm_sub_ss(x[1], x[5]);
            x[3] = _mm_sub_ss(mul_ss(x[3], x[1]), x[4]);
        }
        f.write_scalar(0xfcda8, g[esp] + 16, x[3]);
        {
            const Fields normal(s.memory, g[edi], sizeof(Vector));
            x[3] = mul_ss(component(0xfcdae, normal, 0), x[2]);
            x[2] = mul_ss(component(0xfcdb6, normal, 8), x[0]);
            x[3] = _mm_sub_ss(x[3], x[2]);
            x[2] = mul_ss(component(0xfcdc3, normal, 4), x[0]);
            x[0] = mul_ss(component(0xfcdcc, normal, 0), x[1]);
            x[2] = _mm_sub_ss(x[2], x[0]);
        }
        f.write_scalar(0xfcdd8, g[esp] + 20, x[3]);
        f.write_scalar(0xfcdde, g[esp] + 24, x[2]);
    }

    void orient() {
        if (!flags.logic(g[esi], 4)) g[esi] = g[esp] + 0x7c;
        g[eax] = f.read(0xfcb61, g[esp] + 0xc8);
        if (!flags.logic(g[eax], 4)) {
            g[eax] = g[esp] + 0x7c;
            f.store(0xfcb70, g[esp] + 0xc8, g[eax]);
        }
        if (usable_axis()) { f.reached(1); rotate(); }
        else { f.reached(2); project(); }
        g[eax] = g[esp] + 16;
        call(0xfcde8, 0x30bd0);
        g[eax] = g[edi];
        g[ecx] = g[esp] + 16;
        g[edx] = g[esp] + 0x8c;
        call(0xfcdfa, 0x144bf0);
        x[0] = f.scalar(0xfcdff, g[ebp] + 0xa0);
        g[ebx] = f.read(0xfce07, g[esp] + 0xc4);
        g[ecx] = g[esp] + 0x8c;
        f.push(0xfce15, g[ecx]);
        g[edx] = g[esp] + 32;
        f.push(0xfce1a, g[edx]);
        f.write_scalar(0xfce1b, g[esp] + 0x94, x[0]);
        call(0xfce24, 0xbb300);
        g[eax] = f.read(0xfce29, g[esp] + 0xc8);
        g[ebp] = flags.plus(g[ebp], 0x64, 4);
        // The output can overlap the current object coordinates.
        g[ecx] = f.read(0xfce33, g[ebp]);
        f.store(0xfce36, g[eax], g[ecx]);
        g[edx] = f.read(0xfce38, g[ebp] + 4);
        f.store(0xfce3b, g[eax] + 4, g[edx]);
        g[ecx] = f.read(0xfce3e, g[ebp] + 8);
        f.store(0xfce41, g[eax] + 8, g[ecx]);
    }

    Word anchor() {
        g[ecx] = f.read(0xfcb00, g[esp] + 4);
        g[edx] = f.read(0xfcb04, headers);
        g[edx] = f.read(0xfcb0a, g[edx] + 0x44);
        g[esp] = flags.minus(g[esp], 0xb4, 4);
        f.push(0xfcb13, g[ebp]);
        f.push(0xfcb14, g[esi]);
        g[esi] = g[eax];
        g[eax] = object_offset(g[ecx]);
        g[ebp] = f.body(0xfcb21, g[edx], g[eax]);
        if (!flags.minus(f.read(0xfcb25, g[ebp] + 20), none, 4) &&
            !flags.logic(f.read(0xfcb2f, g[ebp] + 0x12c, 1) & 1, 1)) {
            f.push(0xfcb3c, g[ebx]);
            f.push(0xfcb3d, 1);
            f.push(0xfcb3f, 0xc0000c1);
            f.push(0xfcb44, g[ecx]);
            s.set(ecx, flags.logic(0, 1), 1);
            g[ebx] = g[esp] + 0x28;
            call(0xfcb4b, 0xbad60);
            if (flags.logic(g[eax], 2)) orient();
            else f.reached(0);
            g[ebx] = pop(0xfce44);
        }
        g[esi] = pop(0xfce45);
        g[ebp] = pop(0xfce46);
        return f.finish(0xfce4d, 0xb4, 8, Fields(s.memory, g[esp] + 0xb4, 4));
    }

    void resolve_basis() {
        g[edx] = g[esp] + 32;
        call(0xbb32c, 0x144bf0);
        g[eax] = g[esp] + 0x54;
        g[ecx] = g[esp] + 32;
        call(0xbb339, 0x144090);
        g[edx] = f.read(0xbb33e, g[esp] + 0x8c);
        g[eax] = g[esp] + 0x54;
        f.push(0xbb349, g[eax]);
        g[edx] = flags.plus(g[edx], 0x38, 4);
        g[ecx] = g[eax];
        call(0xbb34f, 0x145560);
        g[eax] = g[ecx];
        call(0xbb356, 0x144090);
        g[ecx] = g[esp] + 32;
        f.push(0xbb35f, g[ecx]);
        g[ecx] = f.read(0xbb360, g[esp] + 0x94);
        g[edx] = g[esp] + 0x58;
        call(0xbb36b, 0x145560);
    }

    Word apply() {
        g[esp] = flags.minus(g[esp], 0x80, 4);
        f.object_table(0xbb306);
        g[eax] = object_offset(g[ebx]);
        g[edx] = f.body(0xbb319, g[edx], g[eax]);
        f.push(0xbb31d, g[esi]);
        g[eax] = g[edx] + 0x7c;
        g[ecx] = g[edx] + 0x70;
        g[esi] = g[edx] + 0x64;
        f.push(0xbb327, g[edi]);
        resolve_basis();
        {
            const Fields direction(s.memory, g[esp] + 0x24, sizeof(Vector));
            g[eax] = f.field(0xbb370, direction, 4);
            g[edx] = f.field(0xbb374, direction, 0);
            g[ecx] = f.field(0xbb378, direction, 8);
        }
        f.store(0xbb37c, g[esp] + 24, g[eax]);
        g[eax] = f.read(0xbb380, g[esp] + 0x40);
        f.store(0xbb384, g[esp] + 20, g[edx]);
        g[edx] = f.read(0xbb388, g[esp] + 0x3c);
        f.store(0xbb38c, g[esp] + 28, g[ecx]);
        g[ecx] = f.read(0xbb390, g[esp] + 0x44);
        f.store(0xbb394, g[esp] + 12, g[eax]);
        g[edi] = g[esp] + 8;
        g[esi] = g[esp] + 20;
        g[eax] = g[ebx];
        f.store(0xbb3a2, g[esp] + 8, g[edx]);
        f.store(0xbb3a6, g[esp] + 16, g[ecx]);
        call(0xbb3aa, 0xbb200);
        f.push(0xbb3af, 0);
        f.push(0xbb3b1, 0);
        f.push(0xbb3b3, 1);
        f.push(0xbb3b5, 1);
        f.push(0xbb3b7, 0);
        g[edx] = g[edi];
        f.push(0xbb3bb, g[edx]);
        g[eax] = g[esi];
        f.push(0xbb3be, g[eax]);
        g[ecx] = g[esp] + 0x64;
        f.push(0xbb3c3, g[ecx]);
        f.push(0xbb3c4, g[ebx]);
        call(0xbb3c5, 0xb9460);
        g[edi] = pop(0xbb3ca);
        g[esi] = pop(0xbb3cb);
        return f.finish(0xbb3d2, 0x80, 8, Fields(s.memory, g[esp] + 0x80, 4));
    }

    Word run() {
        if constexpr (Entry == 0xfcb00) return anchor();
        if constexpr (Entry == 0xbb300) return apply();
    }
};
} // namespace halo2::native_update_common::actions

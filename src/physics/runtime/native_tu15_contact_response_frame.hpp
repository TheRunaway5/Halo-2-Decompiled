#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include <cstdlib>

namespace halo2::native_contact_response {
using namespace native_tu15_contact;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_CONTACT_RESPONSE") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// TU1.5 1D77D0. Retain the contact record and body callbacks as actual
// call boundaries. In particular, their second lookup can return a different
// body. Stack scratch is visible to observers and to the following contacts.
template<class State> struct Response : Frame<State, 0x48c0u> {
    using Base = Frame<State, 0x48c0u>;
    using Base::s;
    using Base::gp;
    using Base::indirect;
    using Base::call;
    using Base::pc;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    Word &a = gp[0], &c = gp[1], &d = gp[2], &b = gp[3];
    Word &sp = gp[4], &bp = gp[5], &si = gp[6], &di = gp[7];
    decltype(WorldState::xmm) &x = s.xmm;

    __m128 scalar(Word site, Word address) {
        return _mm_set_ss(f(read(site, address)));
    }
    void scalar(Word site, Word address, __m128 value) {
        store(site, address, 4, u(_mm_cvtss_f32(value)));
    }
    __m128 vector(Word site, Word address) {
        at(site); return v(s.memory, address);
    }
    void vector(Word site, Word address, __m128 value) {
        at(site); vw(s.memory, s.observe, pc(site), address, value);
    }

    template<class Dispatch> void load_contact(Dispatch &dispatch) {
        push(0x1d77d0, bp);
        at(0x1d77d1); bp = sp;
        at(0x1d77d3); sp = flags.logic(sp & ~15u, 4);
        at(0x1d77d6); sp = flags.minus(sp, 0x54, 4);
        push(0x1d77d9, b);
        push(0x1d77da, si);
        push(0x1d77db, di);
        at(0x1d77dc); di = c;
        at(0x1d77de); c = flags.logic(0, 4);
        s.set(1, read(0x1d77e0, di, 2), 2, 0);
        at(0x1d77e3); si = a;
        a = read(0x1d77e5, si);
        push(0x1d77e7, c);
        at(0x1d77e8); c = si;
        indirect(0x1d77ea, 0x1d77ed, a + 24, dispatch);
        d = read(0x1d77ed, si);
        at(0x1d77ef); b = a;
        at(0x1d77f1); a = flags.logic(0, 4);
        s.set(0, read(0x1d77f3, di, 2), 2, 0);
        at(0x1d77f6); c = si;
        push(0x1d77f8, a);
        indirect(0x1d77f9, 0x1d77fc, d + 20, dispatch);
        si = read(0x1d77fc, bp + 16);
        c = read(0x1d77ff, 0x52be5c);
        d = read(0x1d7805, c + 0x44);
        at(0x1d7808); si = flags.logic(si & 0xffffu, 4);
        at(0x1d780e); si *= 5;
        store(0x1d7811, sp + 0x18, 4, a);
        at(0x1d7815); si = flags.shift(si, 5, 4);
        at(0x1d7818); si = flags.plus(si, d, 4);
        d = read(0x1d781a, b + 12);
        store(0x1d781d, di + 0x34, 4, d);
        a = read(0x1d7820, b);
        x[0] = scalar(0x1d7822, b + 8);
        x[1] = scalar(0x1d7827, b + 4);
        store(0x1d782c, di + 0x1c, 4, a);
        a = read(0x1d782f, bp + 20);
        scalar(0x1d7832, di + 0x20, x[1]);
        scalar(0x1d7837, di + 0x24, x[0]);
        c = read(0x1d783c, b + 16);
        x[0] = scalar(0x1d783f, b + 24);
        x[1] = scalar(0x1d7844, b + 20);
        store(0x1d7849, di + 0x28, 4, c);
        scalar(0x1d784c, di + 0x2c, x[1]);
        scalar(0x1d7851, di + 0x30, x[0]);
        d = read(0x1d7856, si + 0x70);
        at(0x1d7859); a *= 3;
        at(0x1d785c); a = flags.shift(a, 5, 4);
        store(0x1d785f, sp + 0x14, 4, a);
        a = read(0x1d7863, a + d + 0x40);
        c = read(0x1d7867, a + 0x3c);
        d = read(0x1d786a, c);
        store(0x1d786c, sp + 0x1c, 4, si);
        indirect(0x1d7870, 0x1d7873, d + 24, dispatch);
        c = read(0x1d7873, sp + 0x14);
        a = read(0x1d7877, si + 0x70);
        a = read(0x1d787a, c + a + 0x40);
        c = read(0x1d787e, a + 0x3c);
    }

    // Both UCOMISS/LAHF pairs are required, including the unordered case.
    void scale() {
        x[0] = scalar(0x1d7881, c + 0x2c);
        at(0x1d7886); x[2] = _mm_xor_ps(x[2], x[2]);
        x[1] = scalar(0x1d7889, 0x46a0d0);
        at(0x1d7891); flags.scalar_compare(x[0], x[2], true);
        at(0x1d7894); s.set(0, flags.bits() | 2u, 1, 8);
        at(0x1d7895); flags.logic((a >> 8) & 0x44u, 1);
        at(0x1d7898); if (!flags.pf) return;
        at(0x1d789a); x[3] = x[1];
        at(0x1d789d); x[3] = _mm_div_ss(x[3], x[0]);
        at(0x1d78a1); flags.scalar_compare(x[1], x[3], false);
        at(0x1d78a4); if (!flags.cf && !flags.zf) return;
        at(0x1d78a6); flags.scalar_compare(x[0], x[2], true);
        at(0x1d78a9); s.set(0, flags.bits() | 2u, 1, 8);
        at(0x1d78aa); flags.logic((a >> 8) & 0x44u, 1);
        at(0x1d78ad);
        if (flags.pf) {
            at(0x1d78b4); x[1] = _mm_div_ss(x[1], x[0]);
        } else {
            at(0x1d78af); x[1] = x[2];
            at(0x1d78b2);
        }
    }

    template<class Resolve> void normal(Resolve &resolve) {
        using native_tu15_leaves::ordered_mul_ss;
        c = read(0x1d78b8, sp + 0x18);
        x[0] = scalar(0x1d78bc, c);
        at(0x1d78c0); flags.scalar_compare(x[0], x[2], false);
        at(0x1d78c3);
        if (flags.cf) {
            at(0x1d78c7); x[0] = x[2];
            x[0] = _mm_sub_ss(x[0], scalar(0x1d78ca, c));
        } else at(0x1d78c5);
        scalar(0x1d78ce, sp + 0x18, x[0]);
        d = read(0x1d78d4, sp + 0x18);
        at(0x1d78d8); d = flags.logic(d & 0x7f800000u, 4);
        at(0x1d78de); flags.minus(d, 0x7f800000u, 4);
        at(0x1d78e4);
        if (flags.zf) {
            at(0x1d78e6); x[0] = x[2];
        }
        s.set(0, read(0x1d78e9, bp + 12, 1), 1, 0);
        at(0x1d78ec); flags.logic(a & 255u, 1);
        at(0x1d78ee); x[0] = _mm_div_ss(x[0], x[1]);
        scalar(0x1d78f2, di + 0x38, x[0]);
        at(0x1d78f7);
        if (!flags.zf) {
            x[1] = scalar(0x1d78f9, di + 0x28);
            x[0] = scalar(0x1d78fe, 0x46a0dc);
            at(0x1d7906); x[1] = ordered_mul_ss(x[1], x[0]);
            scalar(0x1d790a, di + 0x28, x[1]);
            x[1] = scalar(0x1d790f, di + 0x2c);
            at(0x1d7914); x[1] = ordered_mul_ss(x[1], x[0]);
            scalar(0x1d7918, di + 0x2c, x[1]);
            x[1] = scalar(0x1d791d, di + 0x30);
            at(0x1d7922); x[1] = ordered_mul_ss(x[1], x[0]);
            scalar(0x1d7926, di + 0x30, x[1]);
            at(0x1d792b);
        } else {
            a = read(0x1d792d, bp + 16);
            at(0x1d7930); si = c;
            push(0x1d7932, 0x1d7937); resolve(s);
            si = read(0x1d7937, sp + 0x1c);
        }
    }

    bool within_limit() {
        x[0] = scalar(0x1d793b, di + 0x38);
        flags.scalar_compare(x[0], scalar(0x1d7940, 0x46a240), false);
        at(0x1d7947); if (!flags.cf && !flags.zf) return false;
        flags.logic(read(0x1d7949, di + 0x44, 1) & 8u, 1);
        at(0x1d794d); if (!flags.zf) return false;
        c = read(0x1d794f, 0x51df54);
        a = read(0x1d7955, c + 8);
        c = Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(read(0x1d7958, c + 2, 2)))));
        at(0x1d795c); x[0] = _mm_cvtsi32_ss(x[0], std::bit_cast<std::int32_t>(c));
        x[0] = native_tu15_leaves::ordered_mul_ss(x[0], scalar(0x1d7960, 0x46a238));
        scalar(0x1d7968, sp + 0x1c, x[0]);
        at(0x1d796e); s.require_x87();
        s.fp.push(ext(f(r(s.memory, sp + 0x1c, 4))));
        at(0x1d7972); s.require_x87();
        w(s.memory, s.observe, pc(0x1d7972), sp + 0x18, 4, integer_spill(s.fp.st(0)));
        s.fp.pop();
        d = read(0x1d7976, si + 0x10);
        c = read(0x1d7979, sp + 0x18);
        at(0x1d797d); a = flags.minus(a, d, 4);
        at(0x1d797f); flags.minus(a, c, 4);
        at(0x1d7981); return flags.sf == flags.of;
    }

    void mark_body() {
        a = read(0x1d7983, si + 8);
        at(0x1d7986); a = flags.logic(a & 0xffffu, 4);
        at(0x1d798b); d = a * 3;
        a = read(0x1d798e, 0x4ecbd0);
        c = read(0x1d7993, a + 0x44);
        a = read(0x1d7996, c + d * 4 + 8);
        at(0x1d799a); a = flags.plus(a, 0xc0, 4);
        at(0x1d799f);
        w(s.memory, s.observe, pc(0x1d799f), a + 1, 1, flags.logic(r(s.memory, a + 1, 1) | 8u, 1));
    }

    bool apply_velocity() {
        s.set(0, read(0x1d79a3, bp + 8, 1), 1, 0);
        at(0x1d79a6); flags.logic(a & 255u, 1);
        at(0x1d79a8); if (!flags.zf) return false;
        flags.logic(read(0x1d79ae, di + 0x44, 1) & 0x20u, 1);
        at(0x1d79b2); if (flags.zf) return false;
        a = Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(read(0x1d79b8, di + 0x45, 1)))));
        at(0x1d79bc); d = a * 3;
        a = read(0x1d79bf, si + 0x70);
        at(0x1d79c2); d = flags.shift(d, 5, 4);
        s.set(1, read(0x1d79c5, a + d + 0x44, 1), 1, 0);
        at(0x1d79c9); a = flags.plus(a, d, 4);
        at(0x1d79cb); flags.minus(c & 255u, 2, 1);
        at(0x1d79ce); if (!flags.zf) return false;
        c = read(0x1d79d4, si + 4);
        at(0x1d79d7); c = flags.right(c, 18, 4, false);
        at(0x1d79da); flags.logic(c & 1u, 1);
        at(0x1d79dd); return flags.zf;
    }

    bool length_test() {
        using native_tu15_leaves::ordered_mul_ps;
        x[0] = scalar(0x1d79e3, a + 0x30);
        x[1] = scalar(0x1d79e8, a + 0x34);
        si = read(0x1d79ed, a + 0x40);
        scalar(0x1d79f0, sp + 0x20, x[0]);
        x[0] = scalar(0x1d79f6, a + 0x38);
        scalar(0x1d79fb, sp + 0x28, x[0]);
        x[0] = scalar(0x1d7a01, 0x456914);
        scalar(0x1d7a09, sp + 0x24, x[1]);
        scalar(0x1d7a0f, sp + 0x2c, x[2]);
        x[2] = vector(0x1d7a15, sp + 0x20);
        at(0x1d7a1a); x[1] = x[0];
        at(0x1d7a1d); x[1] = _mm_shuffle_ps(x[1], x[0], 0);
        at(0x1d7a21); x[1] = ordered_mul_ps(x[1], x[2]);
        at(0x1d7a24); x[0] = x[1];
        at(0x1d7a27); x[0] = ordered_mul_ps(x[0], x[1]);
        at(0x1d7a2a); x[2] = x[0];
        at(0x1d7a2d); x[2] = _mm_shuffle_ps(x[2], x[0], 0x55);
        at(0x1d7a31); x[3] = x[0];
        at(0x1d7a34); x[2] = _mm_add_ss(x[2], x[0]);
        at(0x1d7a38); x[3] = _mm_shuffle_ps(x[3], x[0], 0xaa);
        at(0x1d7a3c); d = sp + 0x1c;
        at(0x1d7a40); x[3] = _mm_add_ss(x[3], x[2]);
        vector(0x1d7a44, sp + 0x40, x[0]);
        scalar(0x1d7a49, d, x[3]);
        x[0] = scalar(0x1d7a4d, sp + 0x1c);
        flags.scalar_compare(x[0], scalar(0x1d7a53, 0x46a454), false);
        vector(0x1d7a5a, sp + 0x20, x[1]);
        at(0x1d7a5f); return !flags.cf && !flags.zf;
    }

    template<class Dispatch, class Estimate>
    void project(Dispatch &dispatch, Estimate &estimate) {
        using native_tu15_leaves::ordered_mul_ps;
        using native_tu15_leaves::ordered_mul_ss;
        c = read(0x1d7a65, si + 0x3c);
        at(0x1d7a68); d = sp + 0x50;
        push(0x1d7a6c, d);
        vector(0x1d7a6d, sp + 0x34, x[1]);
        a = read(0x1d7a72, c);
        push(0x1d7a74, b);
        indirect(0x1d7a75, 0x1d7a78, a + 0x58, dispatch);
        x[0] = vector(0x1d7a78, sp + 0x40);
        at(0x1d7a7d); x[1] = x[0];
        at(0x1d7a80); x[1] = _mm_shuffle_ps(x[1], x[0], 0x55);
        at(0x1d7a84); x[1] = _mm_add_ss(x[1], x[0]);
        at(0x1d7a88); x[2] = x[0];
        at(0x1d7a8b); x[2] = _mm_shuffle_ps(x[2], x[0], 0xaa);
        at(0x1d7a8f); x[0] = x[2];
        x[2] = scalar(0x1d7a92, 0x46a0e4);
        at(0x1d7a9a); x[0] = _mm_add_ss(x[0], x[1]);
        vector(0x1d7a9e, sp + 0x40, x[0]);
        at(0x1d7aa3);
        const Word seed = estimate(s, u(_mm_cvtss_f32(x[0])));
        x[1] = _mm_move_ss(x[1], _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(seed))));
        scalar(0x1d7aa7, sp + 0x40, x[1]);
        x[1] = vector(0x1d7aad, sp + 0x40);
        at(0x1d7ab2); x[0] = ordered_mul_ss(x[0], x[1]);
        at(0x1d7ab6); x[0] = ordered_mul_ss(x[0], x[1]);
        at(0x1d7aba); x[2] = _mm_sub_ss(x[2], x[0]);
        x[0] = scalar(0x1d7abe, 0x46a0cc);
        at(0x1d7ac6); x[0] = ordered_mul_ss(x[0], x[1]);
        at(0x1d7aca); x[0] = ordered_mul_ss(x[0], x[2]);
        at(0x1d7ace); x[1] = x[0];
        at(0x1d7ad1); x[1] = _mm_shuffle_ps(x[1], x[0], 0);
        x[1] = ordered_mul_ps(x[1], vector(0x1d7ad5, sp + 0x20));
        x[0] = vector(0x1d7ada, sp + 0x50);
        at(0x1d7adf); x[0] = ordered_mul_ps(x[0], x[1]);
        at(0x1d7ae2); x[2] = x[0];
        at(0x1d7ae5); x[2] = _mm_shuffle_ps(x[2], x[0], 0x55);
        at(0x1d7ae9); x[2] = _mm_add_ss(x[2], x[0]);
        at(0x1d7aed); x[3] = x[0];
        at(0x1d7af0); x[3] = _mm_shuffle_ps(x[3], x[0], 0xaa);
        at(0x1d7af4); x[3] = _mm_add_ss(x[3], x[2]);
        at(0x1d7af8); a = sp + 0x1c;
        scalar(0x1d7afc, a, x[3]);
        x[0] = scalar(0x1d7b00, sp + 0x1c);
        at(0x1d7b06); x[2] = x[0];
        at(0x1d7b09); x[2] = _mm_shuffle_ps(x[2], x[0], 0);
        x[0] = vector(0x1d7b0d, sp + 0x30);
        at(0x1d7b12); x[2] = ordered_mul_ps(x[2], x[1]);
        at(0x1d7b15); x[0] = _mm_sub_ps(x[0], x[2]);
        at(0x1d7b18); c = si;
        vector(0x1d7b1a, sp + 0x30, x[0]);
        call(0x1d7b1f, 0x1d7b24, 0x186c30, dispatch);
        at(0x1d7b24); s.require_x87();
        s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a16c, 4))));
        push(0x1d7b2a, b);
        at(0x1d7b2b); c = sp + 0x34;
        at(0x1d7b2f); s.require_x87();
        w(s.memory, s.observe, pc(0x1d7b2f), sp + 0x20, 4, u(spill(s.fp.st(0))));
        s.fp.pop();
        x[0] = scalar(0x1d7b33, sp + 0x20);
        at(0x1d7b39); x[1] = x[0];
        at(0x1d7b3c); x[1] = _mm_shuffle_ps(x[1], x[0], 0);
        x[1] = ordered_mul_ps(x[1], vector(0x1d7b40, sp + 0x34));
        push(0x1d7b45, c);
        vector(0x1d7b46, sp + 0x38, x[1]);
        call(0x1d7b4b, 0x1d7b50, 0x1e1170, dispatch);
    }

    template<class Dispatch, class Resolve, class Estimate>
    void apply(Dispatch &dispatch, Resolve &resolve, Estimate &estimate) {
        load_contact(dispatch);
        scale();
        normal(resolve);
        if (!within_limit()) mark_body();
        if (apply_velocity() && length_test()) project(dispatch, estimate);
        pop(0x1d7b50, 7);
        pop(0x1d7b51, 6);
        pop(0x1d7b52, 3);
        at(0x1d7b53); sp = bp;
        pop(0x1d7b55, 5);
        finish(0x1d7b56, 16);
    }
};
} // namespace halo2::native_contact_response

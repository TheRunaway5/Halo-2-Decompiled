#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <cstdlib>

namespace halo2::native_shape_vectors {
using namespace native_tu15_contact;
using native_world_leaves_detail::ordered_add_ss;
using native_tu15_leaves::ordered_add_ps;
using native_tu15_leaves::ordered_mul_ps;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_SHAPE_VECTORS") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// A capsule's support point is one of its endpoints. The ordered dot
// product goes through single-precision memory and an x87 comparison.
// Preserve the flags test as well as the encoded endpoint in lane W.
template<class State> struct Capsule : Frame<State, 0x3af0u> {
    using Base = Frame<State, 0x3af0u>;
    using Base::s;
    using Base::gp;
    using Base::pc;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    Word &a = gp[0], &c = gp[1], &d = gp[2];
    Word &sp = gp[4], &bp = gp[5];
    decltype(WorldState::xmm) &x = s.xmm;


    void support() {
        push(0x2e7d90, bp);
        at(0x2e7d91); bp = sp;
        at(0x2e7d93); sp = flags.logic(sp & ~15u, 4);
        at(0x2e7d96); sp = flags.minus(sp, 16, 4);
        at(0x2e7d99); x[2] = v(s.memory, c + 32);
        at(0x2e7d9d); x[1] = v(s.memory, c + 16);
        a = read(0x2e7da1, bp + 8);
        at(0x2e7da4); x[3] = v(s.memory, a);
        at(0x2e7da7); x[0] = x[2];
        at(0x2e7daa); x[0] = _mm_sub_ps(x[0], x[1]);
        at(0x2e7dad); x[0] = ordered_mul_ps(x[0], x[3]);
        at(0x2e7db0); x[3] = x[0];
        at(0x2e7db3); x[3] = _mm_shuffle_ps(x[3], x[0], 0x55);
        at(0x2e7db7); x[4] = x[0];
        at(0x2e7dba); c = sp + 12;
        at(0x2e7dbe); x[3] = ordered_add_ss(x[3], x[0]);
        at(0x2e7dc2); x[4] = _mm_shuffle_ps(x[4], x[0], 0xaa);
        at(0x2e7dc6); x[4] = ordered_add_ss(x[4], x[3]);
        store(0x2e7dca, c, 4, u(_mm_cvtss_f32(x[4])));
        at(0x2e7dce); s.require_x87(); s.fp.push(ext(f(r(s.memory, sp + 12, 4))));
        at(0x2e7dd2); s.require_x87(); s.fp.comparison(ext(f(r(s.memory, 0x46a0e8, 4))), 1);
        c = read(0x2e7dd8, bp + 12);
        at(0x2e7ddb); s.set(0, s.fp.word(), 2, 0);
        at(0x2e7ddd); flags.logic(s.reg(0, 1, 8) & 5u, 1);
        at(0x2e7de0);
        if (flags.pf) {
            at(0x2e7df5); a = 16;
            at(0x2e7dfa); a = flags.logic(a | 0x3f000000u, 4);
            at(0x2e7dff); vw(s.memory, s.observe, pc(0x2e7dff), c, x[2]);
            store(0x2e7e02, c + 12, 4, a);
            at(0x2e7e05); sp = bp;
            pop(0x2e7e07, 5);
            finish(0x2e7e08, 8);
        } else {
            at(0x2e7de2); a = flags.logic(0, 4);
            at(0x2e7de4); a = flags.logic(a | 0x3f000000u, 4);
            at(0x2e7de9); vw(s.memory, s.observe, pc(0x2e7de9), c, x[1]);
            store(0x2e7dec, c + 12, 4, a);
            at(0x2e7def); sp = bp;
            pop(0x2e7df1, 5);
            finish(0x2e7df2, 8);
        }
    }
};

// Apply the matrix to both endpoints, then expand their componentwise
// bounds using the radius plus tolerance rounded by the original FSTP.
template<class State> struct Bounds : Frame<State, 0x3ab0u> {
    using Base = Frame<State, 0x3ab0u>;
    using Base::s;
    using Base::gp;
    using Base::pc;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    Word &a = gp[0], &c = gp[1], &d = gp[2];
    Word &sp = gp[4], &bp = gp[5];
    decltype(WorldState::xmm) &x = s.xmm;


    void transformed() {
        push(0x2e8120, bp);
        at(0x2e8121); bp = sp;
        at(0x2e8123); sp = flags.logic(sp & ~15u, 4);
        at(0x2e8126); sp = flags.minus(sp, 64, 4);
        at(0x2e8129); s.require_x87(); s.fp.push(ext(f(r(s.memory, bp + 12, 4))));
        at(0x2e812c); a = c + 16;
        at(0x2e812f); s.require_x87(); s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, c + 12, 4))));
        c = read(0x2e8132, bp + 8);
        at(0x2e8135); x[0] = v(s.memory, c);
        at(0x2e8138); x[2] = v(s.memory, c + 48);
        at(0x2e813c); x[3] = v(s.memory, c + 32);
        at(0x2e8140); s.require_x87();
        w(s.memory, s.observe, pc(0x2e8140), sp + 12, 4, u(spill(s.fp.st(0))));
        s.fp.pop();
        at(0x2e8144); x[4] = v(s.memory, c + 16);
        x[1] = _mm_set_ss(f(read(0x2e8148, sp + 12)));
        at(0x2e814e); c = sp + 32;
        at(0x2e8152); x[1] = _mm_shuffle_ps(x[1], x[1], 0);
        at(0x2e8156); vw(s.memory, s.observe, pc(0x2e8156), sp + 16, x[0]);
        at(0x2e815b); c = flags.minus(c, a, 4);
        at(0x2e815d); d = 2;
        do {
            at(0x2e8162); x[0] = v(s.memory, a);
            at(0x2e8165); x[5] = x[0];
            at(0x2e8168); x[5] = _mm_shuffle_ps(x[5], x[0], 0xaa);
            at(0x2e816c); x[6] = x[3];
            at(0x2e816f); x[6] = ordered_mul_ps(x[6], x[5]);
            at(0x2e8172); x[5] = x[0];
            at(0x2e8175); x[5] = _mm_shuffle_ps(x[5], x[0], 0x55);
            at(0x2e8179); x[7] = x[4];
            at(0x2e817c); x[7] = ordered_mul_ps(x[7], x[5]);
            at(0x2e817f); x[5] = x[0];
            at(0x2e8182); x[5] = _mm_shuffle_ps(x[5], x[0], 0);
            at(0x2e8186); x[0] = v(s.memory, sp + 16);
            at(0x2e818b); x[0] = ordered_mul_ps(x[0], x[5]);
            at(0x2e818e); x[6] = ordered_add_ps(x[6], x[2]);
            at(0x2e8191); x[0] = ordered_add_ps(x[0], x[7]);
            at(0x2e8194); x[0] = ordered_add_ps(x[0], x[6]);
            at(0x2e8197); vw(s.memory, s.observe, pc(0x2e8197), c + a, x[0]);
            at(0x2e819b); a = flags.plus(a, 16, 4);
            at(0x2e819e); d = flags.increment(d, 4, true);
            at(0x2e819f);
        } while (!flags.zf);
        at(0x2e81a1); x[0] = v(s.memory, sp + 32);
        a = read(0x2e81a6, bp + 16);
        at(0x2e81a9); x[2] = v(s.memory, sp + 48);
        at(0x2e81ae); x[3] = x[0];
        at(0x2e81b1); x[0] = _mm_max_ps(x[0], x[2]);
        at(0x2e81b4); x[3] = _mm_min_ps(x[3], x[2]);
        at(0x2e81b7); vw(s.memory, s.observe, pc(0x2e81b7), a + 16, x[0]);
        at(0x2e81bb); x[3] = _mm_sub_ps(x[3], x[1]);
        at(0x2e81be); vw(s.memory, s.observe, pc(0x2e81be), a, x[3]);
        at(0x2e81c1); x[0] = v(s.memory, a + 16);
        at(0x2e81c5); x[0] = ordered_add_ps(x[0], x[1]);
        at(0x2e81c8); vw(s.memory, s.observe, pc(0x2e81c8), a + 16, x[0]);
        at(0x2e81cc); sp = bp;
        pop(0x2e81ce, 5);
        finish(0x2e81cf, 12);
    }
};

// Point velocity. The angular contribution is written before loading
// linear velocity. If those addresses alias, the second load sees it.
template<class State> struct Velocity : Frame<State, 0x3b60u> {
    using Base = Frame<State, 0x3b60u>;
    using Base::s;
    using Base::gp;
    using Base::pc;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    Word &a = gp[0], &c = gp[1], &d = gp[2];
    Word &sp = gp[4], &bp = gp[5];
    decltype(WorldState::xmm) &x = s.xmm;


    void evaluate() {
        push(0x323a10, bp);
        at(0x323a11); bp = sp;
        at(0x323a13); x[1] = v(s.memory, c + 0x70);
        a = read(0x323a17, bp + 8);
        at(0x323a1a); x[0] = v(s.memory, a);
        a = read(0x323a1d, bp + 12);
        at(0x323a20); x[0] = _mm_sub_ps(x[0], x[1]);
        at(0x323a23); x[1] = v(s.memory, c + 0x50);
        at(0x323a27); x[2] = x[0];
        at(0x323a2a); x[2] = _mm_shuffle_ps(x[2], x[0], 0xc9);
        at(0x323a2e); x[3] = x[1];
        at(0x323a31); x[3] = _mm_shuffle_ps(x[3], x[1], 0xd2);
        at(0x323a35); x[3] = ordered_mul_ps(x[3], x[2]);
        at(0x323a38); x[2] = x[0];
        at(0x323a3b); x[2] = _mm_shuffle_ps(x[2], x[0], 0xd2);
        at(0x323a3f); x[0] = x[1];
        at(0x323a42); x[0] = _mm_shuffle_ps(x[0], x[1], 0xc9);
        at(0x323a46); x[0] = ordered_mul_ps(x[0], x[2]);
        at(0x323a49); x[0] = _mm_sub_ps(x[0], x[3]);
        at(0x323a4c); vw(s.memory, s.observe, pc(0x323a4c), a, x[0]);
        at(0x323a4f); x[1] = v(s.memory, c + 0x40);
        at(0x323a53); x[0] = ordered_add_ps(x[0], x[1]);
        at(0x323a56); sp = flags.logic(sp & ~15u, 4);
        at(0x323a59); vw(s.memory, s.observe, pc(0x323a59), a, x[0]);
        at(0x323a5c); sp = bp;
        pop(0x323a5e, 5);
        finish(0x323a5f, 8);
    }
};
} // namespace halo2::native_shape_vectors

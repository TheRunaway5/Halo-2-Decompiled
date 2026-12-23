#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_isotropic_motion_impulse.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct PointResponse : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;
    using Base::x; using Base::load_vector; using Base::store_vector; using Base::indirect; using Base::aligned_frame; using Base::finish;

    static_assert(Entry == 0x1d9410);

    // The two vectors may alias the stack. Keep the component reads
    // interleaved with their original publications, including the zeros.
    void vectors() {
        const Word sp = g[esp];
        g[esi] = f.read(0x1d9432, g[esi]+0x70);
        x[0] = f.scalar(0x1d9435, g[eax]);
        x[1] = f.scalar(0x1d9439, g[edx]);
        g[ecx] = flags.shift(g[edi]*3, 5, 4);
        g[ecx] = f.read(0x1d9443, g[esi]+g[ecx]+0x40);
        f.write_scalar(0x1d9447, sp+32, x[0]);
        x[0] = f.scalar(0x1d944d, g[eax]+4);
        f.write_scalar(0x1d9452, sp+36, x[0]);
        x[0] = f.scalar(0x1d9458, g[eax]+8);
        f.write_scalar(0x1d945d, sp+16, x[1]);
        x[1] = f.scalar(0x1d9463, g[edx]+4);
        f.write_scalar(0x1d9468, sp+40, x[0]);
        x[0] = _mm_setzero_ps();
        f.write_scalar(0x1d9471, sp+20, x[1]);
        x[1] = f.scalar(0x1d9477, g[edx]+8);
        const std::array<native_frame_stores::Field,3> tail{{
            {0x1d947c,44,4,0}, {0x1d9482,24,4,fp::u(_mm_cvtss_f32(x[1]))}, {0x1d9488,28,4,0}}};
        native_frame_stores::publish(f, sp, tail);
    }

    void scale() {
        g[edx] = f.read(0x1d948e, g[ecx]+0x3c);
        const Fields body(s.memory, g[edx]+0x2c, 4);
        x[1] = _mm_set_ss(fp::f(f.field(0x1d9491, body, 0)));
        flags.scalar_compare(x[1], x[0], true);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        if (flags.pf) {
            x[0] = f.scalar(0x1d949f, 0x46a0d0);
            x[0] = _mm_div_ss(x[0], x[1]);
        }
        x[1] = load_vector(0x1d94ab, g[esp]+16);
        x[2] = _mm_shuffle_ps(x[0], x[0], 0);
        g[edx] = g[esp]+32;
        x[2] = native_packed_sse::multiply(x[2], x[1]);
        store_vector(0x1d94be, g[esp]+16, x[2]);
    }

    Word run() {
        aligned_frame(44);
        f.push(0x1d9419, g[esi]);
        g[esi] = g[ecx];
        g[ecx] = f.read(0x1d941c, g[esi]+4);
        g[ecx] = flags.right(g[ecx], 1, 4, false);
        flags.logic(g[ecx] & 1, 1);
        if (!flags.zf) {
            g[ecx] = g[edi];
            call(0x1d9428, 0x1d92c0);
            return finish(0x1d942d, 0);
        }
        vectors();
        scale();
        g[ecx] = f.read(0x1d94c3, g[ecx]+0x3c);
        g[eax] = f.read(0x1d94c6, g[ecx]);
        f.push(0x1d94c8, g[edx]);
        g[edx] = g[esp]+20;
        f.push(0x1d94cd, g[edx]);
        indirect(0x1d94ce, 0x1d94d1, g[eax]+0x60);
        return finish(0x1d94d1, 0);
    }
};
} // namespace halo2::native_update_common::actions

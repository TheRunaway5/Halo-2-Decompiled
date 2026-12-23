#pragma once
#include "physics/vehicles/native_tu15_vehicle_flight_math.hpp"

namespace halo2::native_vehicle_flight {
struct Basis : Math {
    using Math::Math;

    void copy_basis(Word site) {
        // Keep the direction flag and streaming order for overlapping bases.
        const Word stride = (s.other_flags & 0x400) ? 0u - 4 : 4;
        while (cx) {
            store(site, dst, read(site, src));
            src += stride;
            dst += stride;
            --cx;
        }
    }

    // Form an up vector perpendicular to the pilot's requested direction.
    // The child normalizes it in place. A zero length selects the fallback.
    void perpendicular() {
        ax = bx + 0x150;
        dx = read(0xf5b27, ax); dst = src + 24; cx = src;
        store(0xf5b2e, cx, dx);
        dx = read(0xf5b30, ax + 4);
        store(0xf5b33, cx + 4, dx);
        ax = read(0xf5b36, ax + 8);
        store(0xf5b39, cx + 8, ax);
        cx = read(0xf5b3c, 0x474d10);
        ax = read(0xf5b42, cx);
        x[2] = scalar(0xf5b44, src + 4);
        x[3] = scalar(0xf5b49, src + 8);
        dx = dst;
        store(0xf5b50, dx, ax);
        ax = read(0xf5b52, cx + 4);
        store(0xf5b55, dx + 4, ax);
        cx = read(0xf5b58, cx + 8);
        store(0xf5b5b, dx + 8, cx);
        x[0] = scalar(0xf5b5e, dst + 4);
        x[0] = mul_scalar(x[0], scalar(0xf5b63, src + 4));
        x[1] = scalar(0xf5b68, dst + 8);
        x[1] = mul_scalar(x[1], scalar(0xf5b6d, src + 8));
        x[0] = add_scalar(x[0], x[1]);
        x[1] = scalar(0xf5b76, dst);
        x[1] = mul_scalar(x[1], scalar(0xf5b7a, src));
        x[0] = add_scalar(x[0], x[1]);
        x[1] = mul_scalar(scalar(0xf5b82, src), x[0]);
        x[2] = mul_scalar(x[2], x[0]);
        x[3] = mul_scalar(x[3], x[0]);
        constexpr Word loads[]{0xf5b92,0xf5b9e,0xf5bac};
        constexpr Word stores[]{0xf5b9a,0xf5ba7,0xf5bb7};
        for (Word i=0; i<3; ++i) {
            x[0] = _mm_sub_ss(scalar(loads[i], dst + i*4), x[1+i]);
            if (i == 2) ax = dst;
            write(stores[i], dst + i*4, x[0]);
        }
        call(0xf5bbc);
        x[2] = _mm_setzero_ps();
        if (!different(x[0], x[2])) {
            dx = read(0xf5bcd, 0x474d08);
            cx = read(0xf5bd3, dx); ax = dst;
            store(0xf5bd7, ax, cx);
            cx = read(0xf5bd9, dx + 4);
            store(0xf5bdc, ax + 4, cx);
            dx = read(0xf5bdf, dx + 8);
            store(0xf5be2, ax + 8, dx);
        }
    }

    void side_axis() {
        x[0] = scalar(0xf5be5, dst);
        x[1] = scalar(0xf5be9, src);
        x[1] = mul_scalar(x[1], scalar(0xf5bed, dst + 4));
        x[0] = mul_scalar(x[0], scalar(0xf5bf2, src + 4));
        x[3] = scalar(0xf5bf7, src + 8);
        x[3] = mul_scalar(x[3], scalar(0xf5bfc, dst));
        x[4] = scalar(0xf5c00, dst + 8);
        x[4] = mul_scalar(x[4], scalar(0xf5c05, src + 4));
        s.set(2, read(0xf5c0a, sp + 28, 1), 1);
        flags.logic(dx & 255, 1);
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = scalar(0xf5c14, dst + 8);
        x[1] = mul_scalar(x[1], scalar(0xf5c19, src));
        x[1] = _mm_sub_ss(x[1], x[3]);
        x[3] = scalar(0xf5c21, src + 8);
        x[3] = mul_scalar(x[3], scalar(0xf5c26, dst + 4));
        x[3] = _mm_sub_ss(x[3], x[4]);
        write(0xf5c2f, src + 12, x[3]);
        write(0xf5c34, src + 16, x[1]);
        write(0xf5c39, src + 20, x[0]);
    }

    void pitch() {
        st.st(0) = fp::mul(st.st(0), real(0xf5c62, 0x44923c));
        x[0] = x[2];
        x[0] = _mm_sub_ss(x[0], scalar(0xf5c6b, bp));
        x[1] = x[2];
        at(0xf5c73); st.push(st.st(0));
        x[1] = _mm_sub_ss(x[1], scalar(0xf5c75, bp + 4));
        at(0xf5c7a); s.trigonometric(false);
        x[2] = _mm_sub_ss(x[2], scalar(0xf5c7c, bp + 8));
        round(0xf5c81, sp + 28);
        at(0xf5c85); s.trigonometric(true);
        round(0xf5c87, sp + 24);
        // X accumulates cosine first. Y and Z accumulate sine first.
        st.push(real(0xf5c8b, sp + 24));
        x[4] = local(0xf5c8f, 24);
        st.st(0) = fp::mul(st.st(0), real(0xf5c95, bp));
        x[5] = x[4];
        st.push(real(0xf5c9b, sp + 28));
        st.st(0) = fp::mul(st.st(0), real(0xf5c9f, bp + 24));
        combine();
        round(0xf5ca4, bp);
        for (Word n=0; n<2; ++n) {
            const Word site = 0xf5ca7 + 19*n, offset = bp + 4 + 4*n;
            st.push(real(site, sp + 28));
            st.st(0) = fp::mul(st.st(0), real(site + 4, offset + 24));
            st.push(real(site + 7, sp + 24));
            st.st(0) = fp::mul(st.st(0), real(site + 11, offset));
            combine();
            round(site + 16, offset);
        }
        x[5] = mul_scalar(x[5], scalar(0xf5ccd, bp + 24));
    }
    void combine() {
        st.st(1) = fp::add(st.st(1), st.st(0));
        st.pop();
    }
    void roll(bool left) {
        const Word site = left ? 0xf5ce2 : 0xf5cd4;
        st.st(0) = fp::mul(st.st(0), real(site, 0x46a78c));
        const auto half = real(site + 6, 0x46a788);
        st.st(0) = left ? fp::sub(half, st.st(0)) : fp::sub(st.st(0), half);
        at(0xf5cee); st.push(st.st(0));
        x[0] = scalar(0xf5cf0, bp + 32);
        at(0xf5cf5); s.trigonometric(true);
        x[1] = scalar(0xf5cf7, bp + 28);
        x[1] = mul_scalar(x[1], scalar(0xf5cfc, bp + 8));
        x[0] = mul_scalar(x[0], scalar(0xf5d01, bp + 4));
        x[2] = scalar(0xf5d06, bp + 32);
        x[2] = mul_scalar(x[2], scalar(0xf5d0b, bp));
        x[3] = scalar(0xf5d10, bp + 24);
        x[3] = mul_scalar(x[3], scalar(0xf5d15, bp + 4));
        x[5] = scalar(0xf5d1a, bp + 24);
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = scalar(0xf5d23, bp + 24);
        x[1] = mul_scalar(x[1], scalar(0xf5d28, bp + 8));
        x[1] = _mm_sub_ss(x[1], x[2]);
        x[2] = scalar(0xf5d31, bp + 28);
        x[2] = mul_scalar(x[2], scalar(0xf5d36, bp));
        x[2] = _mm_sub_ss(x[2], x[3]);
        round(0xf5d3f, sp + 24);
        x[4] = local(0xf5d43, 24);
        at(0xf5d49); s.trigonometric(false);
        x[5] = mul_scalar(x[5], x[4]);
        round(0xf5d4f, sp + 28);
    }
    void rotated_axes() {
        x[3] = local(0xf5d53, 28);
        x[0] = add_scalar(mul_scalar(x[0], x[3]), x[5]);
        write(0xf5d61, bp + 24, x[0]);
        x[0] = scalar(0xf5d66, bp + 28);
        x[1] = mul_scalar(x[1], x[3]);
        x[0] = add_scalar(mul_scalar(x[0], x[4]), x[1]);
        write(0xf5d77, bp + 28, x[0]);
        x[0] = scalar(0xf5d7c, bp + 32);
        x[2] = mul_scalar(x[2], x[3]);
        x[0] = add_scalar(mul_scalar(x[0], x[4]), x[2]);
        write(0xf5d8d, bp + 32, x[0]);
        x[0] = scalar(0xf5d92, bp + 24);
        x[1] = scalar(0xf5d97, bp + 28);
        x[1] = mul_scalar(x[1], scalar(0xf5d9c, bp));
        x[0] = mul_scalar(x[0], scalar(0xf5da1, bp + 4));
        x[2] = scalar(0xf5da6, bp + 24);
        x[2] = mul_scalar(x[2], scalar(0xf5dab, bp + 8));
        x[3] = scalar(0xf5db0, bp + 32);
        x[3] = mul_scalar(x[3], scalar(0xf5db5, bp + 4));
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = scalar(0xf5dbe, bp + 32);
        x[1] = mul_scalar(x[1], scalar(0xf5dc3, bp));
        x[1] = _mm_sub_ss(x[1], x[2]);
        x[2] = scalar(0xf5dcc, bp + 28);
        x[2] = mul_scalar(x[2], scalar(0xf5dd1, bp + 8));
        dst = pop(0xf5dd6); src = pop(0xf5dd7);
        x[2] = _mm_sub_ss(x[2], x[3]);
        write(0xf5ddc, bp + 12, x[2]);
        write(0xf5de1, bp + 16, x[1]);
        write(0xf5de6, bp + 20, x[0]);
    }

    // F6A00. The control basis and the active vehicle's basis are
    // distinct outputs even when there is no requested maneuver.
    void maneuver_basis() {
        push(0xf5ae0, cx);
        dx = read(0xf5ae1, 0x4ecbd0);
        dx = read(0xf5ae7, dx + 0x44);
        push(0xf5aea, bx); push(0xf5aeb, bp);
        bp = slot(0xf5aec, 20);
        push(0xf5af0, src); src = cx;
        cx = 3 * flags.logic(ax & 0xffff, 4);
        bx = read(0xf5afe, dx + cx*4 + 8);
        push(0xf5b02, dst);
        call(0xf5b03);
        const bool active = above(x[0], scalar(0xf5b08, 0x46a0e8));
        save(0xf5b0f, 16, x[0]);
        store(0xf5b15, sp + 28, 1, 1);
        if (!active) store(0xf5b1c, sp + 28, 0, 1);
        perpendicular();
        side_axis();
        dst = bp;
        cx = 9;
        Word restore;
        if (flags.zf) {
            src = slot(0xf5df3, 24);
            src = flags.plus(src, 12, 4);
            copy_basis(0xf5dfa);
            dst = pop(0xf5dfc); src = pop(0xf5dfd);
            restore = 0xf5dfe;
        } else {
            st.push(real(0xf5c4b, sp + 16));
            copy_basis(0xf5c4f);
            ax = flags.increment(read(0xf5c51, bx + 0x350, 1), 4, true);
            if (flags.zf) roll(true);
            else {
                ax = flags.increment(ax, 4, true);
                if (flags.zf) roll(false);
                else pitch();
            }
            rotated_axes();
            restore = 0xf5deb;
        }
        bp = pop(restore); s.set(0, dx & 255, 1);
        bx = pop(restore + 3); cx = pop(restore + 4);
        finish(restore + 5, 8);
    }
};
} // namespace halo2::native_vehicle_flight

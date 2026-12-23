#pragma once
#include "physics/vehicles/native_tu15_vehicle_flight_thrust.hpp"

namespace halo2::native_vehicle_flight {
struct Orientation : Thrust {
    using Thrust::Thrust;

    void square(Word site, Word offset) {
        st.push(real(site, sp + offset));
        st.st(0) = fp::mul(st.st(0), real(site + 4, sp + offset));
    }

    // Several inputs can also be output slots of an earlier maneuver.
    // A negative value is read twice, as with the original absolute value.
    void absolute_input(__m128 &value, Word site, Word reload, Word offset) {
        value = scalar(site, bp + offset);
        flags.scalar_compare(value, x[4], false);
        if (flags.cf) {
            value = x[4];
            value = _mm_sub_ss(value, scalar(reload, bp + offset));
        }
    }

    __m128 bounded(__m128 value) {
        if (above(x[4], value)) return x[4];
        return above(value, x[7]) ? x[7] : value;
    }

    // Lift follows the largest of horizontal airspeed and pilot demand.
    // Preserve signed-zero and unordered comparisons in the two clamps.
    void lift_fraction() {
        st.push(real(0xf666e, sp + 0x1c));
        x[0] = scalar(0xf6672, bp + 0x354);
        flags.scalar_compare(x[0], x[4], false);
        st.st(0) = fp::mul(st.st(0), real(0xf667d, sp + 0x1c));
        square(0xf6681, 0x20);
        combine();
        st.st(0) = fp::root(st.st(0));
        round(0xf668d, sp + 0x2c);
        if (flags.cf) {
            x[2] = x[4];
            x[2] = _mm_sub_ss(x[2], scalar(0xf669b, bp + 0x354));
        } else x[2] = x[0];
        x[0] = scalar(0xf66a3, bp + 0x358);
        flags.scalar_compare(x[0], x[4], false);
        if (flags.cf) {
            x[1] = x[4];
            x[1] = _mm_sub_ss(x[1], scalar(0xf66b8, bp + 0x358));
        } else x[1] = x[0];
        x[0] = local(0xf66c0, 0x2c);
        if (above(x[1], x[0])) absolute_input(x[1], 0xf66cb, 0xf66dd, 0x358);
        else x[1] = x[0];
        if (above(x[2], x[1])) {
            absolute_input(x[0], 0xf66ef, 0xf6701, 0x354);
        } else {
            absolute_input(x[1], 0xf670b, 0xf671d, 0x358);
            if (above(x[1], x[0])) absolute_input(x[0], 0xf672a, 0xf673c, 0x358);
        }
        x[7] = scalar(0xf6744, 0x473e28);
        x[0] = _mm_sub_ss(x[0], x[7]);
        x[2] = above(x[4], x[0]) ? x[4] : x[0];
        x[1] = scalar(0xf675b, 0x473e24);
        if (above(x[2], x[1])) x[0] = x[1];
        else if (above(x[4], x[0])) x[0] = x[4];
        x[1] = _mm_sub_ss(x[1], x[7]);
        x[7] = scalar(0xf6779, 0x46a0d0);
        x[0] = bounded(_mm_div_ss(x[0], x[1]));
        x[1] = scalar(0xf6797, bp + 0x354);
        if (!different(x[1], x[4])) {
            s.set(0, read(0xf67a8, sp + 0x1b, 1), 1);
            if (!flags.logic(ax & 255, 1)) {
                x[1] = bounded(x[6]);
                x[1] = mul_scalar(x[1], scalar(0xf67c5, 0x46a16c));
                x[0] = x[2] = mul_scalar(_mm_sub_ss(x[7], x[1]), x[0]);
            }
        }
        x[0] = bounded(x[0]);
    }

    // Scale the linear impulse and construct the current body basis.
    // TU1.5 interleaves the cross product and the copies of both axes.
    void body_axes() {
        ax = slot(0xf67ed, 0xf0);
        x[1] = scalar(0xf67f4, bx + 0x2e0);
        dx = read(0xf67fc, 0x52be68);
        x[1] = mul_scalar(x[1], x[0]);
        x[1] = mul_scalar(x[1], scalar(0xf6806, dx));
        x[0] = scalar(0xf680a, ax + 0x6c);
        x[0] = mul_scalar(x[0], scalar(0xf680f, bp + 0x25c));
        x[1] = add_scalar(x[1], local(0xf6817, 0x38));
        x[2] = x[0];
        x[3] = mul_scalar(x[3], x[0]);
        x[0] = mul_scalar(x[0], x[1]);
        x[1] = scalar(0xf6828, bp + 0x7c);
        x[1] = mul_scalar(x[1], scalar(0xf682d, src + 8));
        save(0xf6832, 0xac, x[0]);
        x[0] = scalar(0xf683b, bx + 0x210);
        x[0] = mul_scalar(x[0], scalar(0xf6843, 0x46a164));
        save(0xf684b, 0xb8, x[0]);
        save(0xf6854, 0xb4, x[0]);
        x[0] = scalar(0xf685d, src + 4);
        x[0] = mul_scalar(x[0], scalar(0xf6862, bp + 0x84));
        x[2] = mul_scalar(x[2], x[5]);
        save(0xf686e, 0xa4, x[2]);
        x[2] = scalar(0xf6877, bp + 0x80);
        x[2] = mul_scalar(x[2], scalar(0xf687f, src + 8));
        x[2] = _mm_sub_ss(x[2], x[0]);
        x[0] = scalar(0xf6888, bp + 0x84);
        x[0] = mul_scalar(x[0], scalar(0xf6890, src));
        cx = src;
        dx = read(0xf6896, cx);
        ax = read(0xf6898, cx + 4);
        cx = read(0xf689b, cx + 8);
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = scalar(0xf68a2, bp + 0x80);
        x[1] = mul_scalar(x[1], scalar(0xf68aa, src));
        store(0xf68ae, sp + 0x74, ax);
        ax = read(0xf68b2, bp + 0x80);
        save(0xf68b8, 0x80, x[0]);
        x[0] = scalar(0xf68c1, src + 4);
        x[0] = mul_scalar(x[0], scalar(0xf68c6, bp + 0x7c));
        store(0xf68cb, sp + 0x8c, ax);
        s.set(0, read(0xf68d2, sp + 0x1b, 1), 1);
        flags.logic(ax & 255, 1);
        store(0xf68d8, sp + 0x70, dx);
        dx = read(0xf68dc, bp + 0x7c);
        store(0xf68df, sp + 0x78, cx);
        cx = read(0xf68e3, bp + 0x84);
        x[0] = _mm_sub_ss(x[0], x[1]);
        save(0xf68ed, 0xa8, x[3]);
        save(0xf68f6, 0x7c, x[2]);
        save(0xf68fc, 0x84, x[0]);
        store(0xf6905, sp + 0x88, dx);
        store(0xf690c, sp + 0x90, cx);
    }

    bool normalize_up() {
        dx = bp + 0x150;
        ax = read(0xf693c, dx);
        cx = read(0xf693e, dx + 4);
        dx = read(0xf6941, dx + 8);
        store(0xf6944, sp + 0x3c, ax);
        ax = read(0xf6948, 0x474d10);
        x[3] = local(0xf694d, 0x3c);
        store(0xf6953, sp + 0x44, dx);
        x[1] = local(0xf6957, 0x44);
        x[0] = _mm_sub_ss(x[4], x[1]);
        x[3] = mul_scalar(x[3], x[0]);
        x[3] = add_scalar(x[3], scalar(0xf6968, ax));
        store(0xf696c, sp + 0x40, cx);
        x[6] = local(0xf6970, 0x40);
        save(0xf6976, 0x54, x[3]);
        square(0xf697c, 0x54);
        x[5] = mul_scalar(x[6], x[0]);
        x[5] = add_scalar(x[5], scalar(0xf698b, ax + 4));
        x[0] = mul_scalar(x[0], x[1]);
        x[0] = add_scalar(x[0], scalar(0xf6994, ax + 8));
        save(0xf6999, 0x5c, x[0]);
        square(0xf699f, 0x5c);
        save(0xf69a7, 0x58, x[5]);
        combine();
        square(0xf69af, 0x58);
        combine();
        st.st(0) = fp::root(st.st(0));
        round(0xf69bb, sp + 0x10, false);
        st.st(0) = std::fabs(st.st(0));
        st.push(real(0xf69c1, 0x46a0ec));
        s.compare_and_pop(st.st(1));
        st.status &= ~0x200;
        st.pop();
        if (!flags.cf && !flags.zf) return false;
        x[1] = x[7];
        x[1] = _mm_div_ss(x[1], local(0xf69d0, 0x10));
        x[7] = mul_scalar(x[1], x[3]);
        x[3] = x[0] = mul_scalar(x[0], x[1]);
        x[0] = local(0xf69e4, 0x10);
        const bool normalized = different(x[0], x[4]);
        x[5] = mul_scalar(x[5], x[1]);
        save(0xf69f5, 0x54, x[7]);
        save(0xf69fb, 0x58, x[5]);
        save(0xf6a01, 0x5c, x[3]);
        return normalized;
    }

    void desired_axes() {
        if (!flags.zf) {
            cx = 9; src = sp + 0xc4; dst = sp + 0x3c;
            copy_basis(0xf6925);
            x[6] = local(0xf6927, 0x40);
            dst = slot(0xf692d, 0x28);
        } else if (normalize_up()) return;
        else {
            ax = read(0xf6a09, 0x474d08);
            cx = read(0xf6a0e, ax);
            dx = read(0xf6a10, ax + 4);
            ax = read(0xf6a13, ax + 8);
            store(0xf6a16, sp + 0x54, cx);
            store(0xf6a1a, sp + 0x58, dx);
            store(0xf6a1e, sp + 0x5c, ax);
        }
        x[3] = local(0xf6a22, 0x5c);
        x[5] = local(0xf6a28, 0x58);
        x[7] = local(0xf6a2e, 0x54);
    }

    // Tilt only when the TU1.5 parent lookup reaches the sentinel.
    void tilt() {
        cx = flags.right(read(0xf6a34, bp + 0x134), 1, 4, false);
        if (!flags.logic(cx & 1, 1)) return;
        dx = read(0xf6a45, 0x4ecbd0);
        dx = read(0xf6a4b, dx + 0x44);
        cx = read(0xf6a4e, dx + dst + 8);
        ax = read(0xf6a52, cx + 0x248);
        if (flags.minus(ax, ~0u, 4)) {
            ax = 3*flags.logic(ax & 0xffff, 4);
            cx = read(0xf6a65, dx + 4*ax + 8);
        }
        if (flags.minus(read(0xf6a69, cx + 0x12c), ~0u, 4)) return;
        st.push(real(0xf6a76, bx + 0x24c));
        x[0] = x[4];
        at(0xf6a7f); s.trigonometric(false);
        x[0] = _mm_sub_ss(x[0], local(0xf6a81, 0x3c));
        x[1] = _mm_sub_ss(x[4], x[6]);
        x[2] = x[4];
        x[2] = _mm_sub_ss(x[2], local(0xf6a91, 0x44));
        round(0xf6a97, sp + 0x14);
        st.push(real(0xf6a9b, bx + 0x24c));
        x[0] = mul_scalar(x[0], local(0xf6aa1, 0x14));
        at(0xf6aa7); s.trigonometric(true);
        round(0xf6aa9, sp + 0x10);
        // The forward axis uses x87 products. The up axis uses SSE.
        st.push(real(0xf6aad, sp + 0x14));
        x[6] = local(0xf6ab1, 0x10);
        st.st(0) = fp::mul(st.st(0), real(0xf6ab7, sp + 0x54));
        x[6] = mul_scalar(x[6], x[7]);
        st.push(real(0xf6abf, sp + 0x10));
        x[0] = add_scalar(x[0], x[6]);
        st.st(0) = fp::mul(st.st(0), real(0xf6ac7, sp + 0x3c));
        x[6] = local(0xf6acb, 0x10);
        x[7] = x[0];
        x[0] = local(0xf6ad4, 0x14);
        combine();
        x[5] = mul_scalar(x[5], x[6]);
        x[3] = mul_scalar(x[3], x[6]);
        x[2] = mul_scalar(x[2], x[0]);
        round(0xf6ae8, sp + 0x3c);
        x[1] = mul_scalar(x[1], x[0]);
        st.push(real(0xf6af0, sp + 0x40));
        x[2] = add_scalar(x[2], x[3]);
        st.st(0) = fp::mul(st.st(0), real(0xf6af8, sp + 0x10));
        x[1] = add_scalar(x[1], x[5]);
        st.push(real(0xf6b00, sp + 0x58));
        x[3] = x[2];
        st.st(0) = fp::mul(st.st(0), real(0xf6b07, sp + 0x14));
        x[2] = local(0xf6b0b, 0x7c);
        x[5] = x[1];
        save(0xf6b14, 0x54, x[7]);
        combine();
        save(0xf6b1c, 0x58, x[5]);
        round(0xf6b22, sp + 0x40);
        x[6] = local(0xf6b26, 0x40);
        st.push(real(0xf6b2c, sp + 0x10));
        st.st(0) = fp::mul(st.st(0), real(0xf6b30, sp + 0x44));
        st.push(real(0xf6b34, sp + 0x5c));
        save(0xf6b38, 0x5c, x[3]);
        st.st(0) = fp::mul(st.st(0), real(0xf6b3e, sp + 0x14));
        combine();
        round(0xf6b44, sp + 0x44);
    }

    void bank_inputs() {
        x[1] = scalar(0xf6b5d, bx + 0x204);
        x[2] = scalar(0xf6b65, 0x46a180);
        const bool no_forward = above(x[2], scalar(0xf6b6d, bx + 0x1f4));
        x[1] = mul_scalar(x[1], scalar(0xf6b74, 0x46a164));
        save(0xf6b7c, 0xc0, x[1]);
        if (no_forward) save(0xf6b87, 0x10, x[4]);
        else {
            absolute_input(x[0], 0xf6b8f, 0xf6ba1, 0x354);
            x[0] = _mm_div_ss(x[0], scalar(0xf6ba9, bx + 0x1f4));
            save(0xf6bb1, 0x10, x[0]);
        }
        if (above(x[2], x[1])) save(0xf6bbc, 0x28, x[4]);
        else {
            x[0] = _mm_div_ss(scalar(0xf6bc4, bp + 0x35c), x[1]);
            save(0xf6bd0, 0x28, x[0]);
        }
        const bool no_lateral = above(x[2], scalar(0xf6bd6, bx + 0x22c));
        st.push(real(0xf6bdd, sp + 0x28));
        st.st(0) = std::fabs(st.st(0));
        round(0xf6be3, sp + 0x14);
        if (no_lateral) save(0xf6be9, 0x2c, x[4]);
        else {
            x[0] = scalar(0xf6bf1, bp + 0x358);
            x[0] = _mm_div_ss(x[0], scalar(0xf6bf9, bx + 0x22c));
            save(0xf6c01, 0x2c, x[0]);
        }
    }

    // Combine turn and side-slip. When both have the same sign, keep
    // the stronger demand. Otherwise add them in the original order.
    void bank_angle() {
        x[1] = local(0xf6c07, 0x14);
        x[0] = magnitude(x[1], x[4]);
        x[0] = mul_scalar(x[0], scalar(0xf6c1e, 0x46a11c));
        save(0xf6c26, 0x28, x[0]);
        x[0] = local(0xf6c2c, 0x20);
        x[0] = mul_scalar(x[0], local(0xf6c32, 0x3c));
        x[1] = x[6];
        x[1] = mul_scalar(x[1], local(0xf6c3b, 0x1c));
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = magnitude(x[0], x[4]);
        const bool small = above(x[2], x[1]);
        x[1] = x[4];
        if (!small) {
            const bool negative = above(x[4], x[0]);
            x[2] = local(0xf6c61, 0x28);
            if (negative) {
                x[0] = add_scalar(x[0], x[2]);
                if (!above(x[0], x[4])) x[1] = x[0];
                x[1] = _mm_sub_ss(x[1], x[2]);
            } else {
                x[0] = _mm_sub_ss(x[0], x[2]);
                if (!above(x[4], x[0])) x[1] = x[0];
                x[1] = add_scalar(x[1], x[2]);
            }
        }
        x[2] = local(0xf6c8b, 0x10);
        x[0] = local(0xf6c91, 0x14);
        if (above(x[2], x[0])) x[0] = x[2];
        x[0] = _mm_div_ss(x[0], local(0xf6c9f, 0xbc));
        x[2] = local(0xf6ca8, 0xc0);
        x[0] = mul_scalar(x[0], x[1]);
        x[1] = mul_scalar(local(0xf6cb5, 0x2c), x[2]);
        x[1] = mul_scalar(x[1], scalar(0xf6cbf, 0x46ab3c));
        const bool negative = above(x[4], x[1]);
        x[0] = mul_scalar(x[0], x[2]);
        if (negative) {
            if (!above(x[4], x[0])) x[1] = add_scalar(x[1], x[0]);
            else if (!above(x[0], x[1])) return save(0xf6cda, 0x14, x[0]);
        } else {
            flags.scalar_compare(x[0], x[4], false);
            if (flags.cf) x[1] = add_scalar(x[1], x[0]);
            else if (above(x[0], x[1])) return save(0xf6cec, 0x14, x[0]);
        }
        save(0xf6cf8, 0x14, x[1]);
    }

    void bank() {
        s.set(0, read(0xf6b48, sp + 0x1b, 1), 1);
        if (flags.logic(ax & 255, 1) && !flags.minus(read(0xf6b50, bp + 0x350, 1), 3, 1)) return;
        bank_inputs();
        bank_angle();
        st.push(real(0xf6cfe, sp + 0x14));
        x[2] = local(0xf6d02, 0x44);
        at(0xf6d08); s.trigonometric(true);
        x[0] = mul_scalar(x[3], x[6]);
        x[1] = mul_scalar(x[5], x[2]);
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = mul_scalar(x[7], x[2]);
        x[2] = x[3];
        x[2] = mul_scalar(x[2], local(0xf6d26, 0x3c));
        x[1] = _mm_sub_ss(x[1], x[2]);
        x[7] = x[6];
        x[6] = local(0xf6d33, 0x54);
        x[7] = mul_scalar(x[7], x[6]);
        x[2] = x[5];
        x[2] = mul_scalar(x[2], local(0xf6d40, 0x3c));
        x[2] = _mm_sub_ss(x[2], x[7]);
        round(0xf6d4a, sp + 0x28);
        st.push(real(0xf6d4e, sp + 0x14));
        x[7] = local(0xf6d52, 0x28);
        at(0xf6d58); s.trigonometric(false);
        x[7] = mul_scalar(x[7], x[6]);
        x[6] = local(0xf6d5e, 0x28);
        x[5] = mul_scalar(x[5], x[6]);
        x[3] = mul_scalar(x[3], x[6]);
        x[6] = local(0xf6d6c, 0x40);
        round(0xf6d72, sp + 0x2c);
        x[0] = mul_scalar(x[0], local(0xf6d76, 0x2c));
        x[7] = x[0] = add_scalar(x[0], x[7]);
        x[0] = local(0xf6d83, 0x2c);
        x[2] = mul_scalar(x[2], x[0]);
        x[1] = mul_scalar(x[1], x[0]);
        x[3] = x[2] = add_scalar(x[2], x[3]);
        x[1] = add_scalar(x[1], x[5]);
        x[2] = local(0xf6d9c, 0x7c);
        x[5] = x[1];
        save(0xf6da5, 0x54, x[7]);
        save(0xf6dab, 0x58, x[5]);
        save(0xf6db1, 0x5c, x[3]);
    }
};
} // namespace halo2::native_vehicle_flight

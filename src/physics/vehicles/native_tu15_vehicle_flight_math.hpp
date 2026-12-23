#pragma once
#include "physics/vehicles/native_tu15_vehicle_flight_access.hpp"

namespace halo2::native_vehicle_flight {
struct Math : Access {
    using Access::Access;

    // F38E0. Interpolate the acceleration cap by squared alignment with
    // the requested velocity. The dot uses Y+Z then X. The normalization
    // uses Z+Y then X and the final scaling uses the extended x87 result.
    void limit_acceleration() {
        sp = flags.minus(sp, 8, 4);
        const Word target = cx, current = dx, output = ax;
        x[0] = scalar(0xf29c3, target);
        x[0] = _mm_sub_ss(x[0], scalar(0xf29c7, current));
        write(0xf29cb, output, x[0]);
        x[0] = scalar(0xf29cf, target + 4);
        x[0] = _mm_sub_ss(x[0], scalar(0xf29d4, current + 4));
        x[1] = scalar(0xf29d9, output);
        write(0xf29dd, output + 4, x[0]);
        x[0] = scalar(0xf29e2, target + 8);
        x[0] = _mm_sub_ss(x[0], scalar(0xf29e7, current + 8));
        x[2] = scalar(0xf29ec, output + 4);
        write(0xf29f1, output + 8, x[0]);
        x[0] = scalar(0xf29f6, 0x46a0d0);
        x[0] = _mm_div_ss(x[0], local(0xf29fe, 20));
        x[3] = scalar(0xf2a04, output + 8);
        for (auto lane : {1,3,2}) x[lane] = mul_scalar(x[lane], x[0]);
        write(0xf2a15, output, x[1]);
        write(0xf2a19, output + 4, x[2]);
        write(0xf2a1e, output + 8, x[3]);
        x[0] = scalar(0xf2a23, target + 4);
        x[4] = scalar(0xf2a28, target + 8);
        x[4] = mul_scalar(x[4], x[3]);
        x[0] = add_scalar(mul_scalar(x[0], x[2]), x[4]);
        x[4] = mul_scalar(scalar(0xf2a39, target), x[1]);
        x[0] = add_scalar(x[0], x[4]);
        const bool aligned = above(x[0], scalar(0xf2a45, 0x46a0ec));
        save(0xf2a4c, 20, x[1]);
        save(0xf2a52, 0, x[2]);
        save(0xf2a57, 4, x[3]);
        if (aligned) {
            x[5] = scalar(0xf2a5f, target + 4);
            x[4] = scalar(0xf2a64, target + 8);
            x[6] = mul_scalar(x[3], x[3]);
            x[7] = mul_scalar(x[2], x[2]);
            x[6] = add_scalar(x[6], x[7]);
            x[0] = mul_scalar(x[0], x[0]);
            x[7] = mul_scalar(x[1], x[1]);
            x[6] = add_scalar(x[6], x[7]);
            x[0] = _mm_div_ss(x[0], x[6]);
            x[6] = mul_scalar(x[5], x[5]);
            x[5] = mul_scalar(x[4], x[4]);
            x[4] = scalar(0xf2a9c, target);
            x[6] = add_scalar(x[6], x[5]);
            x[5] = mul_scalar(x[4], x[4]);
            x[4] = local(0xf2aab, 16);
            x[6] = add_scalar(x[6], x[5]);
            x[5] = local(0xf2ab5, 12);
            x[0] = _mm_div_ss(x[0], x[6]);
            x[5] = _mm_sub_ss(x[5], x[4]);
            x[0] = add_scalar(mul_scalar(x[0], x[5]), x[4]);
        } else x[0] = local(0xf2acd, 16);

        x[4] = mul_scalar(x[2], x[2]);
        x[2] = mul_scalar(x[1], x[1]);
        x[3] = add_scalar(add_scalar(mul_scalar(x[3], x[3]), x[4]), x[2]);
        x[1] = mul_scalar(x[0], x[0]);
        const bool clamp = above(x[3], x[1]);
        save(0xf2af7, 12, x[0]);
        save(0xf2afd, 16, x[3]);
        if (clamp) {
            st.push(real(0xf2b05, sp + 16));
            st.st(0) = fp::root(st.st(0));
            st.st(0) = fp::divide(real(0xf2b0b, sp + 12), st.st(0));
            struct Component { Word load, offset, output, write; };
            constexpr Component components[]{
                {0xf2b0f,20,0,0xf2b15}, {0xf2b17,0,4,0xf2b1c}, {0xf2b1f,4,8,0xf2b25}};
            for (const auto &row : components) {
                st.push(real(row.load, sp + row.offset));
                st.st(0) = fp::mul(st.st(0), st.st(1));
                round(row.write, output + row.output);
            }
            st.status &= ~0x200;
            st.pop();
        }
        sp = flags.plus(sp, 8, 4);
        finish(0xf2b2d, 12);
    }

    // F67B0. Modes one and two use the complementary quadratic ramp.
    // Preserve CVTSI2SS upper lanes and the caller-visible byte reload.
    void maneuver_weight() {
        cx = read(0xf5890, 0x4ecbd0);
        dx = read(0xf5896, cx + 0x44);
        x[0] = _mm_setzero_ps();
        ax = 3 * flags.logic(ax & 0xffff, 4);
        ax = read(0xf58a4, dx + 4 * ax + 8);
        cx = read(0xf58a8, ax + 0x351, 1);
        dx = read(0xf58af, 0x51df54);
        x[1] = _mm_cvtsi32_ss(x[1], int(cx));
        s.set(1, read(0xf58b9, ax + 0x350, 1), 1);
        const auto mode = flags.logic(cx & 255, 1);
        x[1] = mul_scalar(x[1], scalar(0xf58c1, dx + 4));
        if (mode) flags.minus(mode, 2, 1);
        if (mode && (flags.cf || flags.zf)) x[2] = scalar(0xf58dc, 0x473e20);
        else if (mode && flags.minus(mode, 3, 1) == 0) x[2] = scalar(0xf58d2, 0x473e1c);
        else x[2] = x[0];
        if (above(x[2], x[1])) {
            s.set(0, read(0xf58ee, ax + 0x350, 1), 1);
            const auto requested = ax & 255;
            const bool complementary = !flags.minus(requested, 1, 1) || !flags.minus(requested, 2, 1);
            x[1] = _mm_div_ss(x[1], x[2]);
            if (!complementary) {
                x[0] = mul_scalar(x[1], x[1]);
                return finish(0xf5907);
            }
            x[2] = scalar(0xf590c, 0x46a0d0);
            x[0] = _mm_sub_ss(x[2], x[1]);
            x[1] = mul_scalar(x[0], x[0]);
            x[0] = x[2] = _mm_sub_ss(x[2], x[1]);
        }
        finish(0xf5929);
    }

    // 144A60. Use the largest diagonal when the trace is nonpositive.
    // The component is spilled twice: the reciprocal divides by its
    // rounded value, then the quaternion receives the second spill.
    void quaternion() {
        push(0x1436d0, cx);
        x[0] = scalar(0x1436d1, cx + 16);
        x[0] = add_scalar(x[0], scalar(0x1436d6, cx));
        x[0] = add_scalar(x[0], scalar(0x1436da, cx + 32));
        x[1] = _mm_setzero_ps();
        const bool trace = above(x[0], x[1]);
        save(0x1436e5, 0, x[0]);
        if (trace) {
            st.push(real(0x1436ec, sp));
            x[0] = scalar(0x1436ef, 0x46a130);
            st.st(0) = fp::add(st.st(0), real(0x1436f7, 0x46a0d0));
            st.st(0) = fp::root(st.st(0));
            st.st(0) = fp::mul(st.st(0), real(0x1436ff, 0x46a0cc));
            round(0x143705, sp, false);
            x[0] = _mm_div_ss(x[0], local(0x143708, 0));
            round(0x14370d, bx + 12);
            struct Difference { Word first, at_first, second, at_second, output, at_output; };
            constexpr Difference terms[]{
                {20,0x143710,28,0x143715,0,0x14371e},
                {24,0x143722,8,0x143727,4,0x143730},
                {4,0x143735,12,0x14373a,8,0x143743}};
            for (const auto &term : terms) {
                x[2] = scalar(term.at_first, cx + term.first);
                x[2] = _mm_sub_ss(x[2], scalar(term.at_second, cx + term.second));
                x[2] = mul_scalar(x[2], x[0]);
                write(term.at_output, bx + term.output, x[2]);
            }
        } else diagonal_quaternion();

        const bool flip = above(x[1], scalar(0x143825, bx + 12));
        ax = bx;
        if (flip) {
            x[0] = x[1];
            x[0] = _mm_sub_ss(x[0], scalar(0x143830, bx + 12));
            write(0x143835, bx + 12, x[0]);
            x[0] = x[1];
            x[0] = _mm_sub_ss(x[0], scalar(0x14383d, bx));
            write(0x143841, bx, x[0]);
            x[0] = x[1];
            x[0] = _mm_sub_ss(x[0], scalar(0x143848, bx + 4));
            x[1] = _mm_sub_ss(x[1], scalar(0x14384d, bx + 8));
            write(0x143852, bx + 4, x[0]);
            write(0x143857, bx + 8, x[1]);
        }
        cx = pop(0x14385c);
        finish(0x14385d);
    }
    void diagonal_quaternion() {
        x[0] = scalar(0x14374d, cx + 16);
        push(0x143752, bp);
        push(0x143753, src);
        src = flags.logic(0, 4);
        const bool second = above(x[0], scalar(0x143756, cx));
        push(0x143759, dst);
        if (second) src = 1;
        x[0] = scalar(0x143761, cx + 32);
        ax = flags.shift(src, 4, 4);
        if (above(x[0], scalar(0x14376b, cx + ax))) src = 2;
        dx = (1 + src) % 3;
        dst = bp = 3;
        ax = src + 2;
        x[0] = scalar(0x143789, 0x46a130);
        dst = dx;
        dx = (2 + src) % 3;
        ax = flags.shift(src, 4, 4);
        bp = flags.shift(dst, 4, 4);
        st.push(real(0x1437a0, cx + ax));
        st.st(0) = fp::sub(st.st(0), real(0x1437a3, cx + bp));
        ax = flags.shift(dx, 4, 4);
        st.st(0) = fp::sub(st.st(0), real(0x1437ab, cx + ax));
        ax = flags.plus(3 * dst, dx, 4);
        bp = 3 * dx;
        st.st(0) = fp::add(st.st(0), real(0x1437b6, 0x46a0d0));
        bp = flags.plus(bp, dst, 4);
        st.st(0) = fp::root(st.st(0));
        st.st(0) = fp::mul(st.st(0), real(0x1437c0, 0x46a0cc));
        round(0x1437c6, sp + 12, false);
        x[0] = _mm_div_ss(x[0], local(0x1437ca, 12));
        round(0x1437d0, bx + src*4);
        x[2] = scalar(0x1437d3, cx + ax*4);
        x[2] = _mm_sub_ss(x[2], scalar(0x1437d8, cx + bp*4));
        x[2] = mul_scalar(x[2], x[0]);
        write(0x1437e1, bx + 12, x[2]);
        ax = 3*src; bp = ax + dst;
        x[2] = scalar(0x1437ec, cx + bp*4);
        ax = flags.plus(3*dst, src, 4);
        x[2] = add_scalar(x[2], scalar(0x1437f6, cx + ax*4));
        x[2] = mul_scalar(x[2], x[0]);
        write(0x1437ff, bx + dst*4, x[2]);
        ax = 3*src; dst = ax + dx;
        x[2] = scalar(0x14380a, cx + dst*4);
        ax = flags.plus(3*dx, src, 4);
        x[2] = add_scalar(x[2], scalar(0x143814, cx + ax*4));
        dst = pop(0x143819); src = pop(0x14381a);
        x[2] = mul_scalar(x[2], x[0]);
        write(0x14381f, bx + dx*4, x[2]);
        bp = pop(0x143824);
    }
};
} // namespace halo2::native_vehicle_flight

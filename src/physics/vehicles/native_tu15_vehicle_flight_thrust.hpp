#pragma once
#include "physics/vehicles/native_tu15_vehicle_flight_basis.hpp"

namespace halo2::native_vehicle_flight {
struct Thrust : Basis {
    using Basis::Basis;

    // F6D60. The age test is signed and strict. Keep the re-lookup after
    // the maneuver request, since the object table can move at that call.
    void prepare_maneuver() {
        sp = flags.minus(sp, 0xd8, 4);
        cx = read(0xf5e46, 0x51df54);
        dx = Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(read(0xf5e4c, cx + 2, 2)))));
        push(0xf5e50, bx);
        bx = read(0xf5e51, 0x4ecbd0);
        push(0xf5e57, bp);
        push(0xf5e58, src);
        src = slot(0xf5e59, 0xe8);
        ax = flags.logic(src & 0xffff, 4);
        push(0xf5e67, dst);
        dst = 3*ax;
        ax = read(0xf5e6b, bx + 0x44);
        dst = flags.shift(dst, 2, 4);
        bp = read(0xf5e71, dst + ax + 8);
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(dx));
        x[0] = mul_scalar(x[0], scalar(0xf5e79, 0x473e18));
        store(0xf5e81, sp + 0x28, dst);
        save(0xf5e85, 0x2c, x[0]);
        st.push(real(0xf5e8b, sp + 0x2c));
        store(0xf5e8f, sp + 0x10, fp::integer_spill(st.st(0)));
        st.pop();
        ax = read(0xf5e93, bp + 0x351, 1);
        flags.minus(ax, slot(0xf5e9a, 0x10), 4);
        if (!flags.zf && flags.sf == flags.of) {
            ax = src;
            call(0xf5ea2);
            if (flags.logic(ax, 4)) {
                cx = read(0xf5eab, bx + 0x44);
                cx = read(0xf5eae, dst + cx + 8);
                push(0xf5eb2, ax);
                push(0xf5eb3, src);
                store(0xf5eb4, cx + 0x350, ax, 1);
                store(0xf5eba, cx + 0x351, 0, 1);
                call(0xf5ec1);
            }
        }
        ax = slot(0xf5ec6, 0xf0);
        dx = sp + 0xc4;
        push(0xf5ed4, dx);
        push(0xf5ed5, ax);
        cx = sp + 0x78; ax = src;
        call(0xf5edc);
        store(0xf5ee1, sp + 0x1b, ax, 1);
        ax = flags.increment(read(0xf5ee5, bp + 0x351, 1), 4, false);
        flags.minus(ax, 0xfe, 4);
        if (!flags.zf && flags.sf == flags.of) ax = 0xfe;
        store(0xf5ef9, bp + 0x351, ax, 1);
    }

    __m128 magnitude(__m128 value, __m128 zero) {
        flags.scalar_compare(value, zero, false);
        return flags.cf ? _mm_sub_ss(zero, value) : value;
    }

    // Derive the pitch multiplier from atan2(z, hypot(x, y)). The sign
    // selection uses the extended result before it is rounded for the cap.
    void pitch_multiplier() {
        st.push(real(0xf5eff, bp + 0x74));
        st.push(real(0xf5f02, bp + 0x70));
        src = bp + 0x70;
        st.push(real(0xf5f08, bp + 0x78));
        cx = read(0xf5f0b, bp);
        at(0xf5f0e); st.push(st.st(1));
        dx = read(0xf5f10, 0x4f0414);
        st.st(0) = fp::mul(st.st(0), st.st(2));
        x[6] = scalar(0xf5f18, 0x46a0d0);
        at(0xf5f20); st.push(st.st(3));
        cx = flags.logic(cx & 0xffff, 4);
        st.st(0) = fp::mul(st.st(0), st.st(4));
        cx = flags.shift(cx, 4, 4);
        bx = read(0xf5f2d, dx + cx + 8);
        store(0xf5f31, sp + 0xb0, bx);
        combine();
        x[3] = x[6];
        st.st(0) = fp::root(st.st(0));
        st.st(3) = st.st(0); st.status &= ~0x200; st.pop();
        std::swap(st.st(0), st.st(1));
        std::swap(st.st(0), st.st(2));
        at(0xf5f45); s.arctangent();
        st.st(1) = st.st(0); st.status &= ~0x200; st.pop();
        round(0xf5f49, sp + 0x10, false);
        st.push(real(0xf5f4d, 0x46a0e8));
        s.compare_and_pop(st.st(1));
        st.status &= ~0x200; st.pop();
        if (flags.cf || flags.zf) x[3] = scalar(0xf5f59, 0x46a0dc);
        x[1] = local(0xf5f61, 0x10);
        x[4] = _mm_setzero_ps();
        x[0] = magnitude(x[1], x[4]);
        if (above(x[4], x[0])) x[0] = x[4];
        else {
            x[2] = magnitude(x[1], x[4]);
            x[0] = scalar(0xf5f96, 0x46ab44);
            if (!above(x[2], x[0])) x[0] = magnitude(x[1], x[4]);
        }
        s.set(0, read(0xf5fb4, bp + 0x348, 1), 1);
        x[0] = mul_scalar(x[0], x[3]);
        x[0] = mul_scalar(x[0], scalar(0xf5fbe, 0x473e38));
        x[0] = mul_scalar(x[0], scalar(0xf5fc6, 0x46ab40));
        s.set(0, flags.right(ax & 255, 4, 1, false), 1);
        flags.logic(ax & 1, 1);
        x[5] = x[0] = add_scalar(x[0], x[6]);
        if (!flags.zf) {
            ax = slot(0xf5fdc, 0xec);
            call(0xf5fe3);
            x[3] = x[0];
            x[0] = _mm_sub_ss(scalar(0xf5feb, bx + 0x1d0), x[6]);
            x[3] = add_scalar(mul_scalar(x[3], x[0]), x[6]);
            save(0xf5fff, 0x10, x[3]);
        } else {
            save(0xf6007, 0x10, x[6]);
            x[3] = x[6];
        }
    }

    void forward_velocity() {
        x[2] = scalar(0xf6010, bx + 0x1f4);
        ax = slot(0xf6018, 0xec);
        cx = sp + 0x94;
        push(0xf6026, cx);
        x[2] = mul_scalar(mul_scalar(x[2], x[3]), x[5]);
        cx = sp + 0x20;
        save(0xf6033, 0xc0, x[2]);
        call(0xf603c);
        ax = read(0xf6041, 0x52be68);
        x[0] = local(0xf6046, 0x1c);
        x[0] = _mm_sub_ss(x[0], scalar(0xf604c, ax + 12));
        x[1] = scalar(0xf6051, src);
        save(0xf6055, 0x1c, x[0]);
        x[0] = local(0xf605b, 0x20);
        x[0] = _mm_sub_ss(x[0], scalar(0xf6061, ax + 16));
        save(0xf6066, 0x20, x[0]);
        x[0] = local(0xf606c, 0x24);
        x[0] = _mm_sub_ss(x[0], scalar(0xf6072, ax + 20));
        s.set(0, read(0xf6077, bp + 0x348, 2), 2);
        save(0xf607e, 0x24, x[0]);

        x[0] = scalar(0xf6084, bp + 0x354);
        x[0] = mul_scalar(mul_scalar(x[0], x[3]), x[5]);
        x[1] = mul_scalar(x[1], x[0]);
        save(0xf6098, 0x64, x[1]);
        x[1] = mul_scalar(scalar(0xf609e, src + 4), x[0]);
        s.set(1, ax & 255, 1);
        save(0xf60a9, 0x68, x[1]);
        x[1] = scalar(0xf60af, src + 8);
        s.set(1, flags.right(cx & 255, 4, 1, false), 1);
        s.set(1, flags.logic(cx & 1, 1), 1);
        x[1] = mul_scalar(x[1], x[0]);
        save(0xf60be, 0x6c, x[1]);
        store(0xf60c4, sp + 0x63, cx, 1);
    }

    void throttle_fraction() {
        if (!flags.zf) {
            s.set(1, read(0xf60ca, sp + 0x1b, 1), 1);
            if (!flags.logic(cx & 255, 1)) {
                s.set(0, flags.right(ax & 255, 3, 1, false), 1);
                if (!flags.logic(ax & 1, 1)) {
                    x[0] = x[6];
                    return;
                }
            }
        }
        x[0] = scalar(0xf60de, bp + 0x354);
        if (above(x[0], x[4])) {
            x[0] = magnitude(x[2], x[4]);
            x[1] = scalar(0xf60fc, 0x46a180);
            x[0] = above(x[1], x[0]) ? x[4] : _mm_div_ss(scalar(0xf610e, bp + 0x354), x[2]);
        } else {
            x[0] = scalar(0xf611c, bx + 0x1f8);
            flags.scalar_compare(x[0], x[4], false);
            if (flags.cf) {
                x[0] = x[4];
                x[0] = _mm_sub_ss(x[0], scalar(0xf612e, bx + 0x1f8));
            }
            x[1] = scalar(0xf6136, 0x46a180);
            const bool tiny = above(x[1], x[0]);
            x[0] = x[4];
            if (!tiny) {
                x[1] = scalar(0xf6146, bp + 0x354);
                x[1] = _mm_div_ss(x[1], scalar(0xf614e, bx + 0x1f8));
                x[0] = _mm_sub_ss(x[0], x[1]);
            }
        }
    }

    void forward_limit() {
        dx = read(0xf615a, 0x51df54);
        ax = read(0xf6160, dx + 4);
        x[1] = scalar(0xf6163, bx + 0x200);
        push(0xf616b, ax);
        x[1] = mul_scalar(x[1], x[0]);
        sp = flags.minus(sp, 8, 4);
        save(0xf6173, 4, x[1]);
        x[1] = mul_scalar(scalar(0xf6179, bx + 0x1fc), x[0]);
        ax = sp + 0x3c; cx = sp + 0x70; dx = sp + 0x28;
        save(0xf6191, 0, x[1]);
        call(0xf6196);
    }

    // With no throttle, normalize the horizontal component left after
    // projecting the velocity off the side axis and apply the drag limit.
    bool horizontal_drag() {
        x[0] = scalar(0xf619b, bp + 0x354);
        x[4] = _mm_setzero_ps();
        if (different(x[0], x[4])) return false;
        x[1] = local(0xf61b3, 0x7c);
        x[2] = local(0xf61b9, 0x80);
        x[3] = local(0xf61c2, 0x1c);
        x[5] = local(0xf61c8, 0x20);
        x[0] = mul_scalar(x[1], x[3]);
        x[6] = mul_scalar(x[2], x[5]);
        x[0] = add_scalar(x[0], x[6]);
        x[6] = local(0xf61e0, 0x84);
        x[6] = mul_scalar(x[6], local(0xf61e9, 0x24));
        x[0] = add_scalar(x[0], x[6]);
        x[1] = mul_scalar(x[1], x[0]);
        x[2] = mul_scalar(x[2], x[0]);
        x[3] = _mm_sub_ss(x[3], x[1]);
        x[5] = _mm_sub_ss(x[5], x[2]);
        ax = sp + 0x64;
        save(0xf6207, 0x64, x[3]);
        save(0xf620d, 0x68, x[5]);
        save(0xf6213, 0x6c, x[4]);
        call(0xf6219);
        if (!different(x[0], scalar(0xf621e, 0x46a0e8))) {
            x[4] = _mm_setzero_ps();
            return false;
        }
        x[1] = scalar(0xf622b, bx + 0x200);
        x[0] = _mm_setzero_ps();
        flags.scalar_compare(x[1], x[0], false);
        if (flags.cf) {
            x[1] = x[0];
            x[1] = _mm_sub_ss(x[1], scalar(0xf6240, bx + 0x200));
        }
        x[1] = mul_scalar(x[1], scalar(0xf6248, 0x473e30));
        x[2] = local(0xf6250, 0x68);
        x[5] = local(0xf6256, 0x30);
        x[3] = local(0xf625c, 0x34);
        x[4] = _mm_setzero_ps();
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = mul_scalar(local(0xf6269, 0x64), x[0]);
        x[2] = mul_scalar(x[2], x[0]);
        x[0] = mul_scalar(x[0], local(0xf6277, 0x6c));
        x[0] = add_scalar(x[0], local(0xf627d, 0x38));
        x[5] = add_scalar(x[5], x[1]);
        x[3] = add_scalar(x[3], x[2]);
        save(0xf628b, 0x30, x[5]);
        save(0xf6291, 0x34, x[3]);
        save(0xf6297, 0x38, x[0]);
        return true;
    }

    void brake() {
        if (!horizontal_drag()) {
            x[3] = local(0xf62a2, 0x34);
            x[5] = local(0xf62a8, 0x30);
        }
        flags.scalar_compare(x[4], scalar(0xf62ae, bp + 0x354), false);
        x[6] = local(0xf62b5, 0x24);
        if (flags.cf) return;
        x[5] = add_scalar(x[5], local(0xf62c1, 0x1c));
        x[3] = add_scalar(x[3], local(0xf62c7, 0x20));
        x[0] = x[6];
        x[0] = add_scalar(x[0], local(0xf62d0, 0x38));
        save(0xf62d6, 0x64, x[5]);
        save(0xf62dc, 0x68, x[3]);
        save(0xf62e2, 0x6c, x[0]);
        // Clip each braking impulse at zero velocity.
        ax = flags.logic(0, 4);
        do {
            flags.scalar_compare(x[4], local(0xf62f0, 0x30 + ax), false);
            s.set(2, flags.cf ? flags.logic(0, 1) : 1, 1);
            x[0] = local(0xf62fd, 0x64 + ax);
            flags.scalar_compare(x[0], x[4], false);
            cx = flags.cf ? flags.logic(0, 4) : 1;
            dx &= 255;
            if (!flags.minus(cx, dx, 4)) x[0] = local(0xf6318, 0x30 + ax);
            else {
                x[0] = x[4];
                x[0] = _mm_sub_ss(x[0], local(0xf6323, 0x1c + ax));
            }
            save(0xf6329, 0x30 + ax, x[0]);
            ax = flags.plus(ax, 4, 4);
            flags.minus(ax, sizeof(Vector3), 4);
        } while (flags.sf != flags.of);
        x[3] = local(0xf6337, 0x34);
        x[5] = local(0xf633d, 0x30);
        dst = slot(0xf6343, 0x28);
        save(0xf6347, 0x38, x[4]);
    }

    bool allow_strafe() {
        ax = slot(0xf634d, 0xec);
        call(0xf6354);
        bool rolling = false;
        if (flags.logic(ax & 255, 1)) {
            s.set(0, read(0xf635d, bp + 0x350, 1), 1);
            rolling = !flags.minus(ax & 255, 1, 1) || !flags.minus(ax & 255, 2, 1);
        }
        s.set(0, rolling ? 1 : flags.logic(0, 1), 1);
        s.set(1, read(0xf6371, sp + 0x63, 1), 1);
        const bool boosted = flags.logic(cx & 255, 1);
        if (flags.logic(ax & 255, 1)) {
            ax = slot(0xf6387, 0xec);
            call(0xf638e);
            x[5] = _mm_sub_ss(scalar(0xf6393, 0x46a0d0), x[0]);
            x[5] = mul_scalar(x[5], scalar(0xf639f, 0x473e2c));
            x[5] = mul_scalar(x[5], local(0xf63a7, 0x10));
        } else {
            if (boosted) return false;
            x[5] = scalar(0xf63af, 0x46a0d0);
        }
        return true;
    }

    void strafe_fraction() {
        x[0] = mul_scalar(scalar(0xf63b7, bx + 0x1f4), x[5]);
        x[2] = x[1] = x[0];
        x[0] = mul_scalar(scalar(0xf63c9, bp + 0x358), x[5]);
        if (above(x[0], x[4])) {
            x[1] = magnitude(x[2], x[4]);
            x[3] = scalar(0xf63e8, 0x46a180);
            if (!above(x[3], x[1])) {
                x[1] = _mm_div_ss(x[0], x[2]);
                return save(0xf63fc, 0x14, x[1]);
            }
        } else {
            x[2] = magnitude(x[1], x[4]);
            x[3] = scalar(0xf6415, 0x46a180);
            if (!above(x[3], x[2])) {
                x[2] = _mm_div_ss(x[0], x[1]);
                x[4] = _mm_sub_ss(x[4], x[2]);
            }
        }
        save(0xf642d, 0x14, x[4]);
    }

    void strafe_limit() {
        x[3] = local(0xf6433, 0x7c);
        x[2] = local(0xf6439, 0x80);
        ax = read(0xf6442, 0x51df54);
        cx = read(0xf6447, ax + 4);
        x[1] = mul_scalar(x[0], x[3]);
        save(0xf6451, 0x64, x[1]);
        x[1] = mul_scalar(x[2], x[0]);
        save(0xf645e, 0x68, x[1]);
        x[1] = local(0xf6464, 0x84);
        x[4] = mul_scalar(x[1], x[0]);
        save(0xf6474, 0x6c, x[4]);
        x[0] = x[3];
        x[0] = mul_scalar(x[0], local(0xf647d, 0x1c));
        x[4] = x[2];
        x[4] = mul_scalar(x[4], local(0xf6486, 0x20));
        x[0] = add_scalar(x[0], x[4]);
        x[4] = mul_scalar(x[1], x[6]);
        x[0] = add_scalar(x[0], x[4]);
        x[1] = mul_scalar(x[1], x[0]);
        save(0xf649f, 0xac, x[1]);
        x[3] = mul_scalar(x[3], x[0]);
        x[2] = mul_scalar(x[2], x[0]);
        save(0xf64b0, 0x2c, x[0]);
        x[0] = local(0xf64b6, 0x14);
        push(0xf64bc, cx);
        x[1] = mul_scalar(x[0], x[5]);
        x[1] = mul_scalar(x[1], scalar(0xf64c4, bx + 0x238));
        sp = flags.minus(sp, 8, 4);
        save(0xf64cf, 4, x[1]);
        x[1] = mul_scalar(scalar(0xf64d5, bx + 0x234), x[0]);
        ax = sp + 0xa0; cx = sp + 0x70; dx = sp + 0xb0;
        save(0xf64f3, 0xb0, x[3]);
        save(0xf64fc, 0xb4, x[2]);
        save(0xf6505, 0, x[1]);
        call(0xf650a);
    }

    void strafe() {
        if (!allow_strafe()) return;
        strafe_fraction();
        strafe_limit();
        x[7] = local(0xf650f, 0x30);
        x[4] = local(0xf6515, 0x84);
        x[6] = local(0xf651e, 0x7c);
        x[5] = local(0xf6524, 0x80);
        x[0] = x[4];
        x[0] = mul_scalar(x[0], local(0xf6530, 0x38));
        x[1] = mul_scalar(x[7], x[6]);
        x[0] = add_scalar(x[0], x[1]);
        x[1] = mul_scalar(local(0xf6541, 0x34), x[5]);
        x[0] = add_scalar(x[0], x[1]);
        x[0] = mul_scalar(x[0], local(0xf654f, 0x14));
        x[1] = mul_scalar(x[0], x[6]);
        x[2] = mul_scalar(x[5], x[0]);
        x[3] = mul_scalar(x[4], x[0]);
        x[0] = _mm_sub_ss(x[7], x[1]);
        x[1] = _mm_sub_ss(local(0xf6571, 0x34), x[2]);
        x[2] = _mm_sub_ss(local(0xf657b, 0x38), x[3]);
        x[3] = add_scalar(local(0xf6585, 0x94), x[0]);
        x[0] = add_scalar(local(0xf6592, 0x98), x[1]);
        save(0xf659f, 0x34, x[0]);
        x[0] = add_scalar(local(0xf65a5, 0x9c), x[2]);
        save(0xf65b2, 0x38, x[0]);
        x[0] = scalar(0xf65b8, bp + 0x358);
        flags.scalar_compare(x[0], scalar(0xf65c0, 0x46a0e8), true);
        s.set(0, flags.bits() | 2u, 1, 8);
        save(0xf65c8, 0x30, x[3]);
        flags.logic((ax >> 8) & 0x44, 1);
        if (!flags.pf) lateral_drag();
        x[3] = local(0xf6659, 0x34);
        x[5] = local(0xf665f, 0x30);
        x[6] = local(0xf6665, 0x24);
        x[4] = _mm_setzero_ps();
    }

    void lateral_drag() {
        x[7] = local(0xf65d7, 0x2c);
        x[0] = _mm_setzero_ps();
        x[2] = magnitude(x[7], x[0]);
        x[1] = scalar(0xf65f1, 0x473e30);
        x[3] = x[1] = mul_scalar(x[1], scalar(0xf65f9, bx + 0x238));
        x[1] = _mm_sub_ss(x[0], x[2]);
        if (!above(x[1], x[3])) x[1] = above(x[3], x[2]) ? x[2] : x[3];
        x[0] = above(x[0], x[7]) ? x[1] : _mm_sub_ss(x[0], x[1]);
        for (Word i=0; i<3; ++i) {
            auto &component = x[6-i];
            component = mul_scalar(component, x[0]);
            component = add_scalar(component, local(0xf662d + 10*i, 0x30 + i*4));
        }
        for (Word i=0; i<3; ++i) save(0xf6647 + i*6, 0x30 + i*4, x[6-i]);
    }
};
} // namespace halo2::native_vehicle_flight

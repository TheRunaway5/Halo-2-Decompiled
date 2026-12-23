#pragma once
#include "physics/vehicles/native_tu15_vehicle_flight_orientation.hpp"

namespace halo2::native_vehicle_flight {
struct Control : Orientation {
    using Orientation::Orientation;

    // Transpose the body axes and multiply by the desired basis. The
    // resulting relative quaternion goes in the angular impulse buffer.
    void relative_rotation() {
        x[1] = x[3];
        x[3] = mul_scalar(x[3], local(0xf6dba, 0x3c));
        x[1] = mul_scalar(x[1], x[6]);
        x[0] = x[5];
        x[0] = mul_scalar(x[0], local(0xf6dc7, 0x44));
        x[5] = mul_scalar(x[5], local(0xf6dcd, 0x3c));
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = local(0xf6dd7, 0x88);
        save(0xf6de0, 0x48, x[0]);
        x[0] = x[7];
        x[0] = mul_scalar(x[0], local(0xf6de9, 0x44));
        x[3] = _mm_sub_ss(x[3], x[0]);
        x[0] = local(0xf6df3, 0x74);
        save(0xf6df9, 0x7c, x[0]);
        x[0] = local(0xf6dff, 0x78);
        save(0xf6e05, 0x78, x[1]);
        x[1] = local(0xf6e0b, 0x8c);
        save(0xf6e14, 0x88, x[0]);
        x[0] = local(0xf6e1d, 0x84);
        x[6] = _mm_sub_ss(mul_scalar(x[6], x[7]), x[5]);
        ax = sp + 0xc4; cx = sp + 0x70; dx = sp + 0x3c;
        save(0xf6e3d, 0x4c, x[3]);
        save(0xf6e43, 0x50, x[6]);
        save(0xf6e49, 0x74, x[2]);
        save(0xf6e4f, 0x84, x[1]);
        save(0xf6e58, 0x8c, x[0]);
        call(0xf6e61);
        bx = sp + 0x94; cx = ax;
        call(0xf6e6f);
    }

    void rotation_axis() {
        ax = slot(0xf6e74, 0x9c);
        dx = slot(0xf6e7b, 0x98);
        cx = slot(0xf6e82, 0x94);
        store(0xf6e89, sp + 0x24, ax);
        square(0xf6e8d, 0x24);
        store(0xf6e95, sp + 0x20, dx);
        st.push(real(0xf6e99, sp + 0x20));
        store(0xf6e9d, sp + 0x1c, cx);
        st.st(0) = fp::mul(st.st(0), real(0xf6ea1, sp + 0x20));
        x[3] = local(0xf6ea5, 0x24);
        x[2] = local(0xf6eab, 0x20);
        x[7] = scalar(0xf6eb1, 0x46a0d0);
        combine();
        square(0xf6ebb, 0x1c);
        combine();
        st.st(0) = fp::root(st.st(0));
        round(0xf6ec7, sp + 0x10, false);
        st.st(0) = std::fabs(st.st(0));
        st.push(real(0xf6ecd, 0x46a0ec));
        s.compare_and_pop(st.st(1));
        st.status &= ~0x200; st.pop();
        if (flags.cf || flags.zf) {
            x[0] = x[7];
            x[0] = _mm_div_ss(x[0], local(0xf6edc, 0x10));
            x[1] = x[0];
            x[1] = mul_scalar(x[1], local(0xf6ee5, 0x1c));
            x[2] = mul_scalar(x[2], x[0]);
            x[3] = mul_scalar(x[3], x[0]);
        } else {
            x[1] = local(0xf6ef5, 0x1c);
            save(0xf6efb, 0x10, x[4]);
        }
    }

    void rotation_angle() {
        st.push(real(0xf6f01, sp + 0x10));
        st.push(real(0xf6f05, sp + 0xa0));
        at(0xf6f0c); s.arctangent();
        st.st(0) = fp::add(st.st(0), st.st(0));
        round(0xf6f10, sp + 0x10);
        st.push(real(0xf6f14, 0x556554));
        st.push(real(0xf6f1a, sp + 0x10));
        s.compare_and_pop(st.st(1));
        st.status &= ~0x200; st.pop();
        if (!flags.cf && !flags.zf) {
            for (auto i : {1, 2, 3}) x[i] = x[0] = _mm_sub_ss(x[4], x[i]);
            x[0] = scalar(0xf6f42, 0x556558);
            x[0] = _mm_sub_ss(x[0], local(0xf6f4a, 0x10));
        } else x[0] = local(0xf6f52, 0x10);
        x[0] = mul_scalar(x[0], local(0xf6f58, 0xb4));
        x[0] = mul_scalar(x[0], scalar(0xf6f61, 0x46a4b8));
        cx = read(0xf6f69, 0x51df54);
        bx = slot(0xf6f6f, 0xf0);
        for (Word i=0; i<3; ++i) {
            auto &component = x[3-i];
            component = mul_scalar(component, x[0]);
            component = _mm_sub_ss(component, scalar(0xf6f7a + 12*i, bp + 0x9c - 4*i));
        }
        x[0] = x[7];
        x[0] = _mm_div_ss(x[0], scalar(0xf6f9d, cx + 4));
        x[5] = x[3];
    }

    void inertia_tensor() {
        src = bx + 12; cx = 9; dst = sp + 0x70;
        copy_basis(0xf6fb1);
        x[3] = x[0];
        x[2] = mul_scalar(x[2], x[0]);
        cx = bx + 0x3c; ax = sp + 0x3c; dx = sp + 0x70;
        x[3] = mul_scalar(x[3], x[1]);
        x[6] = x[2];
        x[5] = mul_scalar(x[5], x[0]);
        call(0xf6fd0);
        x[0] = local(0xf6fd5, 0x74);
        x[1] = local(0xf6fdb, 0x7c);
        save(0xf6fe1, 0x74, x[1]);
        x[1] = local(0xf6fe7, 0x88);
        save(0xf6ff0, 0x7c, x[0]);
        x[0] = local(0xf6ff6, 0x78);
        save(0xf6ffc, 0x78, x[1]);
        x[1] = local(0xf7002, 0x8c);
        save(0xf700b, 0x88, x[0]);
        x[0] = local(0xf7014, 0x84);
        cx = sp + 0x70; dx = ax;
        save(0xf7023, 0x84, x[1]);
        save(0xf702c, 0x8c, x[0]);
        call(0xf7035);
    }

    // Keep angular speed in extended precision across the torque stores.
    void torque() {
        st.push(real(0xf703a, bp + 0x9c));
        x[0] = local(0xf7040, 0x54);
        st.push(real(0xf7046, bp + 0x98));
        x[1] = local(0xf704c, 0x48);
        st.push(real(0xf7052, bp + 0x94));
        x[2] = local(0xf7058, 0x4c);
        at(0xf705e); st.push(st.st(0));
        dx = slot(0xf7060, 0xb0);
        st.st(0) = fp::mul(st.st(0), st.st(1));
        x[1] = mul_scalar(x[1], x[6]);
        at(0xf706d); st.push(st.st(2));
        x[0] = mul_scalar(x[0], x[5]);
        st.st(0) = fp::mul(st.st(0), st.st(3));
        x[0] = add_scalar(x[0], x[1]);
        x[1] = mul_scalar(local(0xf7079, 0x3c), x[3]);
        x[0] = add_scalar(x[0], x[1]);
        x[1] = local(0xf7087, 0x58);
        x[2] = mul_scalar(x[2], x[6]);
        x[1] = add_scalar(mul_scalar(x[1], x[5]), x[2]);
        x[2] = mul_scalar(local(0xf7099, 0x40), x[3]);
        x[1] = add_scalar(x[1], x[2]);
        x[2] = mul_scalar(local(0xf70a7, 0x5c), x[5]);
        x[5] = mul_scalar(local(0xf70b1, 0x50), x[6]);
        x[2] = add_scalar(x[2], x[5]);
        x[5] = mul_scalar(local(0xf70bf, 0x44), x[3]);
        x[3] = scalar(0xf70c9, dx + 0x270);
        x[3] = mul_scalar(x[3], scalar(0xf70d1, bp + 0x25c));
        x[2] = add_scalar(x[2], x[5]);
        for (auto i : {0, 1, 2}) x[i] = mul_scalar(x[i], x[3]);
        for (Word i=0; i<3; ++i) save(0xf70e9 + 9*i, 0x94 + 4*i, x[i]);
        combine();
        at(0xf7106); st.push(st.st(3));
        st.st(0) = fp::mul(st.st(0), st.st(4));
        combine();
        st.st(3) = fp::root(st.st(0));
        st.status &= ~0x200;
        st.pop(); st.pop(); st.pop();
        st.st(0) = fp::divide(st.st(0), real(0xf7114, sp + 0xb8));
        round(0xf711b, sp + 0x10);
    }

    void smooth_turn_rate() {
        st.push(real(0xf711f, bp + 0x374));
        st.push(real(0xf7125, sp + 0x10));
        s.compare_and_pop(st.st(1));
        st.status &= ~0x200; st.pop();
        if (!flags.cf && !flags.zf) {
            x[7] = _mm_sub_ss(x[7], scalar(0xf712f, bp + 0x374));
            x[1] = scalar(0xf7137, 0x46a18c);
            x[0] = mul_scalar(x[7], x[7]);
            x[0] = mul_scalar(x[0], scalar(0xf7146, 0x46a16c));
            if (above(x[1], x[0])) x[0] = x[1];
            else {
                x[1] = scalar(0xf7153, 0x46a12c);
                if (above(x[0], x[1])) x[0] = x[1];
            }
            x[1] = local(0xf7163, 0x10);
            x[1] = _mm_sub_ss(x[1], scalar(0xf7169, bp + 0x374));
            if (!above(x[1], x[0])) x[0] = x[1];
        } else {
            x[0] = scalar(0xf7178, bp + 0x374);
            x[1] = scalar(0xf7180, 0x46a784);
            x[0] = mul_scalar(x[0], x[0]);
            x[0] = mul_scalar(x[0], scalar(0xf718c, 0x46a12c));
            if (!above(x[0], x[1])) x[0] = x[1];
            x[1] = local(0xf719c, 0x10);
            x[1] = _mm_sub_ss(x[1], scalar(0xf71a2, bp + 0x374));
            x[0] = x[4] = _mm_sub_ss(x[4], x[0]);
            if (above(x[1], x[0])) x[0] = x[1];
        }
        x[1] = add_scalar(scalar(0xf71b9, bp + 0x374), x[0]);
        write(0xf71c5, bp + 0x374, x[1]);
    }

    void apply_impulses() {
        cx = read(0xf71cd, bx + 4);
        dx = read(0xf71d0, cx + 0x3c);
        ax = flags.logic(0, 4);
        flags.logic(dx, 4);
        if (!flags.zf && flags.sf == flags.of) {
            cx = bx + 0x12c;
            do {
                dx = read(0xf71e0, bp + 0x25c);
                store(0xf71e6, cx, dx);
                dx = read(0xf71e8, bx + 4);
                src = read(0xf71eb, dx + 0x3c);
                ax = flags.increment(ax, 4, false);
                cx = flags.plus(cx, 0xa8, 4);
                flags.minus(ax, src, 4);
            } while (flags.sf != flags.of);
        }
        dx = slot(0xf71f9, 0xec);
        ax = sp + 0x94;
        push(0xf7207, ax);
        cx = sp + 0xa8;
        push(0xf720f, cx);
        push(0xf7210, 0);
        push(0xf7212, bx);
        push(0xf7213, dx);
        call(0xf7214);
        dst = pop(0xf7219); src = pop(0xf721a);
        bp = pop(0xf721b); bx = pop(0xf721c);
        sp = flags.plus(sp, 0xd8, 4);
        finish(0xf7223, 8);
    }

    void update() {
        prepare_maneuver();
        pitch_multiplier();
        forward_velocity();
        throttle_fraction();
        forward_limit();
        brake();
        strafe();
        lift_fraction();
        body_axes();
        desired_axes();
        tilt();
        bank();
        relative_rotation();
        rotation_axis();
        rotation_angle();
        inertia_tensor();
        torque();
        smooth_turn_rate();
        apply_impulses();
    }
};
} // namespace halo2::native_vehicle_flight

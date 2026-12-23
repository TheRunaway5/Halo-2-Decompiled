#pragma once

#include "rendering/effects/native_tu15_lens_frame_projection_systems.hpp"

namespace halo2::native_lens_frame_projection {

// 2F2B0. Two modes project directly onto the view axes. The other two
// project through the double cross product of the flare direction and
// the camera axis. The camera is a graphics input. Its reads (and the
// temporary forward vector stores) stay interleaved with the math.
template<class Frame> struct Rotation {
    Frame &frame;
    decltype(Frame::x) x = frame.x;
    decltype(Frame::gp) gp = frame.gp;

    struct Vector {
        Frame &frame;
        Word base;
        Group group{};
        Vector(Frame &source, Word at) : frame(source), base(at) {
            group.bind(frame.s.memory, base, sizeof(Point));
        }
        __m128 component(Word site, unsigned offset) const {
            return scalar(group.data.empty() ? frame.read(site, base + offset) : group.load(offset));
        }
    };
    __m128 load(Word pc, Word address) const { return scalar(frame.read(pc, address)); }
    __m128 origin(Word pc, unsigned offset) const { return load(pc, view_origin + offset); }
    __m128 axis(Word pc, unsigned offset) const { return load(pc, first_axis + offset); }

    // The first product is direction x axis. The second is that result
    // crossed with direction. Keep the TU1.5 products separate, including
    // the signed zero of a subtraction and the payload of either NaN.
    template<bool Position> void perpendicular() {
        auto &cross_x = x[1];
        auto &cross_y = x[3];
        auto &cross_z = x[4];
        const auto d = gp[eax];
        x[2] = axis(Position ? 0x2f3fe : 0x2f2cc, 8);
        x[5] = axis(Position ? 0x2f406 : 0x2f2d4, 4);
        cross_x = load(Position ? 0x2f40e : 0x2f2dc, d + 4);
        cross_y = load(Position ? 0x2f413 : 0x2f2e1, d + 8);
        x[6] = axis(Position ? 0x2f418 : 0x2f2e6, 0);
        cross_z = load(Position ? 0x2f420 : 0x2f2ee, d);
        if constexpr (!Position) gp[ecx] = frame.read(0x2f2f2, view_forward);
        cross_x = mul_ss(cross_x, x[2]);
        if constexpr (!Position) gp[edx] = frame.read(0x2f2fc, view_forward + 4);
        cross_z = mul_ss(cross_z, x[2]);
        x[2] = load(Position ? 0x2f42c : 0x2f306, d + 4);
        if constexpr (Position) {
            x[7] = load(0x2f431, gp[ecx] + 8);
            x[7] = subtract(x[7], origin(0x2f436, 8));
        }
        // A fault on the next direction read exposes the scaled Z term.
        cross_y = mul_ss(cross_y, x[5]);
        cross_x = subtract(cross_x, cross_y);
        {
            const Vector direction{frame, d};
            cross_y = direction.component(Position ? 0x2f446 : 0x2f313, 8);
            x[2] = mul_ss(x[2], x[6]);
            cross_y = mul_ss(cross_y, x[6]);
            x[6] = direction.component(Position ? 0x2f453 : 0x2f320, 0);
            cross_y = subtract(cross_y, cross_z);
            cross_z = direction.component(Position ? 0x2f45b : 0x2f328, 0);
            cross_z = mul_ss(cross_z, x[5]);
            x[5] = direction.component(Position ? 0x2f463 : 0x2f330, 4);
            cross_z = subtract(cross_z, x[2]);
            x[2] = direction.component(Position ? 0x2f46c : 0x2f339, 0);
            x[2] = mul_ss(x[2], cross_y);
            x[5] = subtract(mul_ss(x[5], cross_x), x[2]);
            x[2] = direction.component(Position ? 0x2f47c : 0x2f349, 8);
            x[2] = mul_ss(x[2], cross_x);
            cross_x = direction.component(Position ? 0x2f485 : 0x2f352, 4);
            x[6] = subtract(mul_ss(x[6], cross_z), x[2]);
            x[2] = direction.component(Position ? 0x2f492 : 0x2f35f, 8);
            x[2] = mul_ss(x[2], cross_y);
        }
        if constexpr (Position) {
            cross_y = load(0x2f49b, gp[ecx]);
            cross_y = subtract(cross_y, origin(0x2f49f, 0));
        }
        cross_x = mul_ss(cross_x, cross_z);
        if constexpr (Position) {
            cross_z = load(0x2f4ab, gp[ecx] + 4);
            cross_z = subtract(cross_z, origin(0x2f4b0, 4));
        }
        x[2] = subtract(x[2], cross_x);
    }

    void project_forward() {
        perpendicular<false>();
        frame.store(0x2f370, gp[esp] + 12, gp[ecx]);
        gp[ecx] = frame.read(0x2f374, view_forward + 8);
        frame.store(0x2f37a, gp[esp] + 16, gp[edx]);
        x[3] = load(0x2f37e, gp[esp] + 16);
        x[1] = mul_ss(x[3], x[6]);
        frame.store(0x2f38b, gp[esp] + 20, gp[ecx]);
        x[4] = load(0x2f38f, gp[esp] + 20);
        x[6] = mul_ss(x[4], x[5]);
        x[5] = load(0x2f39c, gp[esp] + 12);
        x[2] = mul_ss(x[2], x[5]);
        x[1] = add_ss(add_ss(x[1], x[6]), x[2]);
        {
            const Vector direction{frame, gp[eax]};
            x[2] = mul_ss(direction.component(0x2f3ae, 8), x[4]);
            x[4] = mul_ss(direction.component(0x2f3b7, 4), x[3]);
            x[3] = mul_ss(direction.component(0x2f3c0, 0), x[5]);
        }
        x[2] = add_ss(add_ss(x[2], x[4]), x[3]);
        x[3] = subtract(x[0], x[2]);
        frame.store(0x2f3d7, gp[esp] + 4, bits(x[3]));
    }
    void project_position() {
        perpendicular<true>();
        x[1] = mul_ss(x[4], x[6]);
        x[2] = mul_ss(x[2], x[3]);
        x[6] = mul_ss(x[7], x[5]);
        {
            const Vector direction{frame, gp[eax]};
            x[5] = direction.component(0x2f4ce, 4);
            x[1] = add_ss(add_ss(x[1], x[6]), x[2]);
            x[2] = direction.component(0x2f4db, 8);
            x[5] = mul_ss(x[5], x[4]);
            x[4] = direction.component(0x2f4e4, 0);
        }
        x[2] = mul_ss(x[2], x[7]);
        x[4] = mul_ss(x[4], x[3]);
        x[2] = add_ss(add_ss(x[2], x[5]), x[4]);
        x[3] = subtract(x[0], x[2]);
        frame.store(0x2f4ff, gp[esp] + 4, bits(x[3]));
    }
    void project_axes(bool position) {
        if (position) {
            {
                const Vector point{frame, gp[ecx]};
                x[2] = point.component(0x2f50a, 0);
                x[3] = point.component(0x2f50e, 4);
                x[4] = point.component(0x2f513, 8);
            }
            x[2] = subtract(x[2], origin(0x2f518, 0));
            x[3] = subtract(x[3], origin(0x2f520, 4));
            x[4] = subtract(x[4], origin(0x2f528, 8));
        } else {
            const Vector direction{frame, gp[eax]};
            constexpr Word sites[]{0x2f3e5, 0x2f3ec, 0x2f3f4};
            for (unsigned i = 0; i != 3; ++i) {
                x[2+i] = x[0];
                x[2+i] = subtract(x[2+i], direction.component(sites[i], i * 4));
            }
        }
        x[1] = axis(0x2f530, 8);
        x[5] = mul_ss(axis(0x2f538, 4), x[3]);
        x[1] = add_ss(mul_ss(x[1], x[4]), x[5]);
        x[5] = mul_ss(axis(0x2f54c, 0), x[2]);
        x[1] = add_ss(x[1], x[5]);
        x[5] = mul_ss(load(0x2f55c, second_axis + 8), x[4]);
        x[4] = mul_ss(load(0x2f568, second_axis + 4), x[3]);
        x[3] = mul_ss(load(0x2f574, second_axis), x[2]);
        x[5] = add_ss(add_ss(x[5], x[4]), x[3]);
        x[2] = subtract(x[0], x[5]);
        frame.store(0x2f58f, gp[esp] + 4, bits(x[2]));
    }

    template<class Angle, class Spill> void angle_from_projection(Angle angle, Spill spill) {
        auto &s = frame.s;
        s.flags.scalar_compare(x[1], x[0], true);
        s.set(eax, s.flags.bits() | 2, 1, 8);
        s.flags.logic((gp[eax] >> 8) & 0x44, 1);
        frame.store(0x2f59c, gp[esp], bits(x[1]));
        if (!s.flags.pf) return;
        const auto real = [&](Word pc, Word address) {
            return physics_step_detail::ext(physics_step_detail::f(frame.read(pc, address)));
        };
        auto &fp = s.fp;
        fp.push(real(0x2f5a3, gp[esp]));
        fp.push(real(0x2f5a6, gp[esp] + 4));
        fp.st(1) = angle(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x2f5ac, gp[esp] + 28));
        fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x2f5b0, 0x46a4b8));
        frame.store(0x2f5b6, gp[esp] + 8, spill(fp.st(0), fp.status));
        fp.pop();
    }
    template<class Branch, class Angle, class Spill>
    Word run(Branch branch, Angle angle, Spill spill) {
        auto &flags = frame.flags;
        gp[esp] = flags.minus(gp[esp], 24, 4);
        flags.minus(gp[edx], 4, 4);
        x[0] = _mm_setzero_ps();
        frame.store(0x2f2b9, gp[esp] + 8, 0);
        if (gp[edx] <= 4) {
            const auto mode = branch(frame.read(0x2f2c5, 0x2f5c8 + gp[edx] * 4), frame.s.image);
            switch (mode) {
            case 0x2f2cc: project_forward(); break;
            case 0x2f3e2: project_axes(false); break;
            case 0x2f3fe: project_position(); break;
            case 0x2f50a: project_axes(true); break;
            case 0x2f5ba: break;
            default: throw std::runtime_error("Required original solver dispatch target unavailable");
            }
            if (mode != 0x2f5ba) angle_from_projection(angle, spill);
        }
        x[0] = load(0x2f5ba, gp[esp] + 8);
        gp[esp] = flags.plus(gp[esp], 24, 4);
        return frame.finish(0x2f5c3, 4);
    }
};
} // namespace halo2::native_lens_frame_projection

#pragma once

#include "physics/vehicles/native_tu15_vehicle_registers.hpp"
#include "physics/vehicles/physics_vehicle_motion_internal.hpp"
#include <cstdlib>

namespace halo2::native_vehicle_motion {
using namespace physics_vehicle_motion_detail;
using native_scalar_sse::add_scalar;
using native_scalar_sse::mul_scalar;
using Word = std::uint32_t;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_VEHICLE_MOTION_UPDATES") != nullptr;
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

// Native motion uses canonical instruction IDs for observation and the
// selected image for every pointer, child target and original return slot.
template<auto Select, auto Dispatch>
struct Frame : native_vehicle::Registers<MotionState, Select> {
    using IO = native_vehicle::Registers<MotionState, Select>;
    using IO::s; using IO::at; using IO::flags; using IO::v; using IO::fp;
    using IO::ax; using IO::cx; using IO::dx; using IO::bx;
    using IO::sp; using IO::bp; using IO::src; using IO::dst;
    using IO::address; using IO::global; using IO::slot; using IO::store;
    using IO::read; using IO::signed_byte; using IO::signed_short;
    using IO::push; using IO::pop; using IO::finish;
    using IO::scalar; using IO::constant; using IO::write_float;
    using IO::compare; using IO::above; using IO::different;
    using IO::extend; using IO::scale; using IO::real64; using IO::combine;
    using IO::exchange; using IO::round;

    explicit Frame(MotionState &state) : IO{state} {}

    void call(Word site, Word child) {
        at(site);
        const auto target = address(child);
        s.push(site, address(site + 5));
        Dispatch(s, target, site, false);
    }

    // F44E0. Fetch the vehicle and definition and sample both angular
    // components at the same extended precision as the original.
    void orientation() {
        at(0xf35c0); sp = flags.minus(sp, 0x30, 4);
        ax = global(0xf35c3, 0x518444);
        v[0] = scalar(0xf35c8, ax + 4);
        push(0xf35cd, bx); push(0xf35ce, bp);
        bp = global(0xf35cf, 0x4e78d0);
        cx = read(0xf35d5, bp + 0x44);
        push(0xf35d8, src); push(0xf35d9, dst);
        dst = slot(0xf35da, 0x44);
        at(0xf35de); ax = dst;
        at(0xf35e0); ax = flags.logic(ax & 0xffffu, 4);
        at(0xf35e5); src = ax * 3;
        at(0xf35e8); src = flags.shift(src, 2, 4);
        bx = read(0xf35eb, src + cx + 8);
        extend(0xf35ef, bx + 0x35c);
        dx = read(0xf35f5, bx);
        scale(0xf35f7, address(0x46502c));
        ax = global(0xf35fd, 0x4eb114);
        at(0xf3602); dx = flags.logic(dx & 0xffffu, 4);
        at(0xf3608); dx = flags.shift(dx, 4, 4);
        at(0xf360b); fp.push(fp.st(0));
        cx = read(0xf360d, dx + ax + 8);
        at(0xf3611); s.trigonometric(true);
        at(0xf3613); dx = dst;
        write_float(0xf3615, sp + 0x28, v[0]);
        store(0xf361b, sp + 0x2c, cx);
        round(0xf361f, sp + 0x20);
        at(0xf3623); s.trigonometric(false);
        round(0xf3625, sp + 0x1c);
        call(0xf3629, 0xf7230);
    }

    void drive_input() {
        dx = read(0xf362e, bp + 0x44);
        cx = read(0xf3631, src + dx + 8);
        s.set(0, read(0xf3635, cx + 0x384, 1), 1);
        at(0xf363b); flags.logic(ax & 255u, 1);
        at(0xf363d);
        bool active = !flags.zf;
        if (active) {
            dx = global(0xf363f, 0x518444);
            v[1] = constant(0xf3645, 0x46502c);
            at(0xf364d); ax &= 255u;
            at(0xf3650); v[0] = _mm_cvtsi32_ss(v[0], si(ax));
            v[0] = mul_scalar(v[0], scalar(0xf3654, dx + 4));
            compare(0xf3659, v[1], v[0]);
            at(0xf365c);
            if (!above()) {
                flags.logic(read(0xf365e, cx + 0x148, 1) & 2u, 1);
                at(0xf3665); active = !flags.zf;
            }
        }
        if (active) {
            store(0xf3667, sp + 0x13, 1, 1);
            at(0xf366c);
        } else store(0xf366e, sp + 0x13, 0, 1);

        v[1] = scalar(0xf3673, bx + 0x1b0);
        at(0xf367b); v[0] = _mm_setzero_ps();
        compare(0xf367e, v[1], v[0]);
        at(0xf3681);
        if (flags.cf) {
            v[0] = _mm_sub_ss(v[0], scalar(0xf3688, bx + 0x1b0));
        } else {
            at(0xf3683); v[0] = v[1];
            at(0xf3686);
        }
        ax = read(0xf3690, bx + 0x1b0);
        push(0xf3696, ax);
        at(0xf3697); ax = dst;
        write_float(0xf3699, sp + 0x1c, v[0]);
        call(0xf369f, 0xf2d80);
        cx = slot(0xf36a4, 0x18);
        push(0xf36a8, ax); push(0xf36a9, cx); push(0xf36aa, dst);
        call(0xf36ab, 0xf2f90);
        s.set(0, read(0xf36b0, sp + 0x13, 1), 1);
        at(0xf36b4); flags.logic(ax & 255u, 1);
        at(0xf36b6);
        if (!flags.zf) {
            at(0xf36b8); v[0] = _mm_setzero_ps();
            write_float(0xf36bb, sp + 0x18, v[0]);
            at(0xf36c1);
            return;
        }
        s.set(0, signed_byte(0xf36c3, bx + 0x38b), 2);
        at(0xf36cb); flags.minus(ax & 0xffffu, 0xffffu, 2);
        at(0xf36cf);
        if (flags.zf) {
            at(0xf36d1); v[0] = _mm_setzero_ps();
            at(0xf36d4);
        } else {
            at(0xf36d6); cx = dst;
            call(0xf36d8, 0xf2b30);
            dx = read(0xf36dd, bp + 0x44);
            ax = read(0xf36e0, src + dx + 8);
            v[0] = mul_scalar(v[0], scalar(0xf36e4, ax + 0x378));
        }
        write_float(0xf36ec, sp + 0x18, v[0]);
        at(0xf36f2); v[0] = _mm_setzero_ps();
    }

    // Two mirrored steering branches use the same return-slot offsets,
    // but the second branch subtracts from the live register (including -0).
    template<bool Mirrored> void steer_component() {
        constexpr Word base = Mirrored ? 0xf37bc : 0xf3755;
        write_float(base, sp + 0x30, v[0]);
        write_float(base + 6, sp + 0x34, v[0]);
        const auto sine = scalar(base + 12, sp + 0x1c);
        v[0] = Mirrored ? _mm_sub_ss(v[0], sine) : sine;
        write_float(base + 18, sp + 0x38, v[0]);
        v[0] = scalar(base + 24, sp + 0x20);
        at(base + 30); ax = bp - 0x24;
        at(base + 33); cx = sp + 0x30;
        write_float(base + 37, sp + 0x3c, v[0]);
        call(base + 43, 0x143580);
        at(base + 48); v[0] = _mm_setzero_ps();
        cx = slot(base + 51, 0x48);
        at(base + 55); dx = bp - 0x28;
        write_float(base + 58, bp, v[0]);
        write_float(base + 63, bp + 4, v[0]);
        write_float(base + 68, bp + 8, v[0]);
        v[0] = constant(base + 73, 0x465030);
        push(base + 81, dx);
        at(base + 82); cx = flags.plus(cx, 8, 4);
        write_float(base + 85, dx, v[0]);
        call(base + 89, 0x1441d0);
        at(base + 94); v[0] = _mm_setzero_ps();
        at(base + 97);
    }

    void copy_basis() {
        src = slot(0xf381f, 0x48);
        at(0xf3823); src = flags.plus(src, 0xc, 4);
        at(0xf3826); dst = bp - 0x24;
        at(0xf3829); cx = 9;
        // MOVSD is restartable, direction-sensitive and may overlap.
        at(0xf382e);
        while (cx) {
            const Word x = r(s.memory, src, 4);
            w(s.memory, s.observe, 0xf382e, dst, 4, x);
            const Word delta = (s.other_flags & 1024u) ? -4u : 4u;
            src += delta; dst += delta; --cx;
            at(0xf382e);
        }
    }

    void components() {
        bp = slot(0xf36f5, 0x48);
        ax = read(0xf36f9, bp + 4);
        dx = read(0xf36fc, ax + 0x44);
        at(0xf36ff); cx = flags.logic(0, 4);
        at(0xf3701); flags.minus(dx, cx, 4);
        store(0xf3703, sp + 0x24, cx);
        at(0xf3707);
        if (flags.zf || flags.sf != flags.of) return;
        store(0xf370d, sp + 0x14, cx);
        at(0xf3711); bp = flags.plus(bp, 0xb38, 4);
        at(0xf3717);
        do {
            ax = read(0xf3720, ax + 0x48);
            dst = slot(0xf3723, 0x14);
            cx = read(0xf3727, ax + dst + 4);
            s.set(2, read(0xf372b, sp + 0x13, 1), 1);
            v[1] = scalar(0xf372f, sp + 0x18);
            at(0xf3735); ax = flags.plus(ax, dst, 4);
            at(0xf3737); ax = cx;
            at(0xf3739); ax = flags.right(ax, 2, 4, false);
            at(0xf373c); cx = flags.right(cx, 3, 4, false);
            at(0xf373f); s.set(0, flags.logic(ax & 1, 1), 1);
            at(0xf3741); s.set(1, flags.logic(cx & 1, 1), 1);
            at(0xf3744); flags.logic(dx & 255, 1);
            write_float(0xf3746, bp + 0x64, v[1]);
            at(0xf374b);
            if (!flags.zf) store(0xf374d, bp + 0x5b, 1, 1);
            at(0xf3751); flags.logic(ax & 255, 1);
            at(0xf3753);
            if (!flags.zf) steer_component<false>();
            else {
                at(0xf37b8); flags.logic(cx & 255, 1);
                at(0xf37ba);
                if (!flags.zf) steer_component<true>();
                else copy_basis();
            }
            dx = slot(0xf3830, 0x48);
            cx = slot(0xf3834, 0x24);
            dst = slot(0xf3838, 0x14);
            ax = read(0xf383c, dx + 4);
            dx = read(0xf383f, ax + 0x44);
            at(0xf3842); cx = flags.increment(cx, 4, false);
            at(0xf3843); dst = flags.plus(dst, 0x4c, 4);
            at(0xf3846); bp = flags.plus(bp, 0xd8, 4);
            at(0xf384c); flags.minus(cx, dx, 4);
            store(0xf384e, sp + 0x24, cx);
            store(0xf3852, sp + 0x14, dst);
            at(0xf3856);
        } while (flags.sf != flags.of);
        dst = slot(0xf385c, 0x44);
        bp = slot(0xf3860, 0x48);
    }

    void advance_phases() {
        v[0] = scalar(0xf388c, sp + 0x18);
        v[0] = mul_scalar(v[0], scalar(0xf3892, sp + 0x28));
        src = slot(0xf3898, 0x2c);
        at(0xf389c); v[1] = v[0];
        v[0] = scalar(0xf389f, bx + 0x360);
        at(0xf38a7); v[0] = add_scalar(v[0], v[1]);
        write_float(0xf38ab, sp + 0x48, v[0]);
        write_float(0xf38b1, bx + 0x360, v[0]);
        v[0] = scalar(0xf38b9, src + 0x20c);
        flags.scalar_compare(v[0], constant(0xf38c1, 0x4650e0), false);
        write_float(0xf38c8, sp + 0x44, v[1]);
        at(0xf38ce);
        if (above()) {
            extend(0xf38d0, sp + 0x48);
            extend(0xf38d4, src + 0x20c);
            call(0xf38da, 0x37a15a);
            v[1] = scalar(0xf38df, sp + 0x44);
            at(0xf38e5); v[2] = _mm_setzero_ps();
            round(0xf38e8, sp + 0x48);
            v[0] = scalar(0xf38ec, sp + 0x48);
            at(0xf38f2);
        } else {
            at(0xf38f4); v[2] = _mm_setzero_ps();
            at(0xf38f7); v[0] = v[2];
        }
        compare(0xf38fa, v[2], v[0]);
        write_float(0xf38fd, bx + 0x360, v[0]);
        at(0xf3905);
        if (above()) {
            v[3] = scalar(0xf3907, src + 0x20c);
            at(0xf390f); v[3] = add_scalar(v[3], v[0]);
            write_float(0xf3913, bx + 0x360, v[3]);
        }
        s.set(0, read(0xf391b, bx + 0x348, 1), 1);
        at(0xf3921); s.set(0, flags.right(ax & 255, 5, 1, false), 1);
        at(0xf3924); flags.logic(ax & 1, 1);
        at(0xf3926);
        if (!flags.zf) return;
        v[0] = scalar(0xf3928, bx + 0x364);
        at(0xf3930); v[0] = add_scalar(v[0], v[1]);
        write_float(0xf3934, sp + 0x48, v[0]);
        write_float(0xf393a, bx + 0x364, v[0]);
        v[0] = scalar(0xf3942, src + 0x20c);
        flags.scalar_compare(v[0], constant(0xf394a, 0x4650e0), false);
        at(0xf3951);
        if (above()) {
            extend(0xf3953, sp + 0x48);
            extend(0xf3957, src + 0x20c);
            call(0xf395d, 0x37a15a);
            at(0xf3962); v[2] = _mm_setzero_ps();
            round(0xf3965, sp + 0x48);
            v[0] = scalar(0xf3969, sp + 0x48);
            at(0xf396f);
        } else {
            at(0xf3971); v[0] = v[2];
        }
        compare(0xf3974, v[2], v[0]);
        write_float(0xf3977, bx + 0x364, v[0]);
        at(0xf397f);
        if (above()) {
            v[1] = scalar(0xf3981, src + 0x20c);
            at(0xf3989); v[1] = add_scalar(v[1], v[0]);
            write_float(0xf398d, bx + 0x364, v[1]);
        }
    }

    void update_components() {
        orientation();
        drive_input();
        components();
        push(0xf3864, 0); push(0xf3866, 0);
        at(0xf3868); ax = dst;
        call(0xf386a, 0xf7440);
        push(0xf386f, cx);
        write_float(0xf3870, sp, v[0]);
        push(0xf3875, bp); push(0xf3876, dst);
        call(0xf3877, 0x2090a0);
        at(0xf387c); dx = bp;
        at(0xf387e); ax = dst;
        call(0xf3880, 0xf32c0);
        at(0xf3885); ax = dst;
        call(0xf3887, 0xf7520);
        advance_phases();
        dst = pop(0xf3995); src = pop(0xf3996); bp = pop(0xf3997); bx = pop(0xf3998);
        at(0xf3999); sp = flags.plus(sp, 0x30, 4);
        finish(0xf399c, 8);
    }

    // F5570. Resolve the datum, the selected definition and the two initial
    // vectors, then request the current velocities from the original owner.
    bool motion_inputs() {
        at(0xf4650); sp = flags.minus(sp, 0x74, 4);
        ax = global(0xf4653, 0x518444);
        v[0] = scalar(0xf4658, ax + 4);
        cx = global(0xf465d, 0x4e78d0);
        dx = read(0xf4663, cx + 0x44);
        cx = global(0xf4666, 0x4eb114);
        push(0xf466c, bx);
        bx = global(0xf466d, 0x46fc44);
        push(0xf4673, bp); push(0xf4674, src); push(0xf4675, dst);
        dst = slot(0xf4676, 0x88);
        bp = slot(0xf467d, 0x8c);
        at(0xf4684); ax = dst;
        at(0xf4686); ax = flags.logic(ax & 0xffffu, 4);
        at(0xf468b); ax *= 3;
        at(0xf468e); ax = flags.shift(ax, 2, 4);
        src = read(0xf4691, ax + dx + 8);
        v[2] = scalar(0xf4695, src + 0x25c);
        store(0xf469d, sp + 0x44, ax);
        ax = read(0xf46a1, src);
        at(0xf46a3); ax = flags.logic(ax & 0xffffu, 4);
        at(0xf46a8); ax = flags.shift(ax, 4, 4);
        dx = read(0xf46ab, ax + cx + 8);
        store(0xf46af, sp + 0x10, dx);
        at(0xf46b3); ax = bx;
        cx = read(0xf46b5, ax);
        dx = read(0xf46b7, ax + 4);
        ax = read(0xf46ba, ax + 8);
        store(0xf46bd, sp + 0x54, cx);
        store(0xf46c1, sp + 0x58, dx);
        at(0xf46c5); cx = bx;
        dx = read(0xf46c7, cx);
        store(0xf46c9, sp + 0x5c, ax);
        ax = read(0xf46cd, cx + 4);
        cx = read(0xf46d0, cx + 8);
        store(0xf46d3, sp + 0x48, dx);
        at(0xf46d7); dx = sp + 0x6c;
        store(0xf46db, sp + 0x4c, ax);
        store(0xf46df, sp + 0x50, cx);
        push(0xf46e3, dx);
        at(0xf46e4); cx = sp + 0x7c;
        at(0xf46e8); ax = dst;
        write_float(0xf46ea, sp + 0x1c, v[0]);
        write_float(0xf46f0, sp + 0x38, v[2]);
        call(0xf46f6, 0xbb0c0);
        v[0] = scalar(0xf46fb, src + 0x84);
        flags.scalar_compare(v[0], constant(0xf4703, 0x465354), false);
        at(0xf470a);
        return above();
    }

    // Project the sampled vector onto the first two local axes. Scale the
    // vector first, in the original order, to preserve the rounded dot products.
    void local_velocity() {
        v[4] = scalar(0xf4710, bp + 8);
        v[0] = constant(0xf4715, 0x465030);
        v[1] = scalar(0xf471d, sp + 0x78);
        v[2] = scalar(0xf4723, sp + 0x7c);
        v[3] = scalar(0xf4729, sp + 0x80);
        if (different(0xf4732, 0xf4735, 0xf4736, 0xf4739, v[4], v[0])) {
            at(0xf473b); v[0] = _mm_div_ss(v[0], v[4]);
            at(0xf473f); v[1] = mul_scalar(v[1], v[0]);
            at(0xf4743); v[2] = mul_scalar(v[2], v[0]);
            at(0xf4747); v[3] = mul_scalar(v[3], v[0]);
        }
        v[0] = scalar(0xf474b, bp + 0x14);
        v[4] = scalar(0xf4750, bp + 0x10);
        at(0xf4755); v[0] = mul_scalar(v[0], v[3]);
        at(0xf4759); v[4] = mul_scalar(v[4], v[2]);
        at(0xf475d); v[0] = add_scalar(v[0], v[4]);
        v[4] = scalar(0xf4761, bp + 0xc);
        at(0xf4766); v[4] = mul_scalar(v[4], v[1]);
        at(0xf476a); v[0] = add_scalar(v[0], v[4]);
        write_float(0xf476e, sp + 0x60, v[0]);
        v[0] = scalar(0xf4774, bp + 0x20);
        at(0xf4779); v[0] = mul_scalar(v[0], v[3]);
        v[3] = scalar(0xf477d, bp + 0x1c);
        at(0xf4782); v[3] = mul_scalar(v[3], v[2]);
        v[2] = scalar(0xf4786, bp + 0x18);
        at(0xf478b); v[0] = add_scalar(v[0], v[3]);
        at(0xf478f); v[2] = mul_scalar(v[2], v[1]);
        at(0xf4793); v[0] = add_scalar(v[0], v[2]);
        write_float(0xf4797, sp + 0x64, v[0]);
    }

    bool project_drive() {
        v[0] = scalar(0xf479d, src + 0x150);
        write_float(0xf47a5, sp + 0x2c, v[0]);
        v[0] = scalar(0xf47ab, src + 0x154);
        at(0xf47b3); ax = sp + 0x2c;
        write_float(0xf47b7, sp + 0x30, v[0]);
        call(0xf47bd, 0x2b3e0);
        v[0] = scalar(0xf47c2, src + 0x70);
        write_float(0xf47c7, sp + 0x38, v[0]);
        v[0] = scalar(0xf47cd, src + 0x74);
        at(0xf47d2); ax = sp + 0x38;
        write_float(0xf47d6, sp + 0x3c, v[0]);
        call(0xf47dc, 0x2b3e0);
        v[3] = scalar(0xf47e1, sp + 0x38);
        v[2] = scalar(0xf47e7, sp + 0x3c);
        v[4] = scalar(0xf47ed, sp + 0x2c);
        v[1] = scalar(0xf47f3, sp + 0x30);
        at(0xf47f9); v[5] = v[2];
        at(0xf47fc); v[0] = v[3];
        at(0xf47ff); v[0] = mul_scalar(v[0], v[4]);
        at(0xf4803); v[5] = mul_scalar(v[5], v[1]);
        at(0xf4807); v[1] = mul_scalar(v[1], v[3]);
        at(0xf480b); v[2] = mul_scalar(v[2], v[4]);
        at(0xf480f); v[4] = _mm_setzero_ps();
        at(0xf4812); v[0] = add_scalar(v[0], v[5]);
        at(0xf4816); v[1] = _mm_sub_ss(v[1], v[2]);
        at(0xf481a); v[3] = v[0];
        v[0] = mul_scalar(v[0], scalar(0xf481d, src + 0x1b4));
        v[3] = mul_scalar(v[3], scalar(0xf4825, src + 0x1b0));
        at(0xf482d); v[2] = v[1];
        v[1] = mul_scalar(v[1], scalar(0xf4830, src + 0x1b0));
        v[2] = mul_scalar(v[2], scalar(0xf4838, src + 0x1b4));
        at(0xf4840); v[0] = add_scalar(v[0], v[1]);
        write_float(0xf4844, sp + 0x70, v[0]);
        v[0] = scalar(0xf484a, src + 0x370);
        compare(0xf4852, v[0], v[4]);
        at(0xf4855); v[3] = _mm_sub_ss(v[3], v[2]);
        write_float(0xf4859, sp + 0x6c, v[3]);
        at(0xf485f);
        return above();
    }

    void retain_x87(Word site, unsigned to) {
        at(site);
        fp.st(to) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
    }

    // Split the projected input angle into signed axis weights, preserving
    // the two unrounded intermediates across their single-precision spills.
    bool drive_weights() {
        s.set(3, read(0xf4865, src + 0x348, 2), 2);
        v[6] = constant(0xf486c, 0x465030);
        at(0xf4874); s.set(0, bx & 255, 1);
        at(0xf4876); s.set(0, flags.right(ax & 255, 4, 1, false), 1);
        at(0xf4879); flags.logic(ax & 1, 1);
        at(0xf487b); v[0] = v[6];
        write_float(0xf487e, sp + 0x1c, v[0]);
        at(0xf4884);
        if (!flags.zf) {
            at(0xf4886); ax = dst;
            call(0xf4888, 0xd26c0);
            cx = slot(0xf488d, 0x10);
            v[1] = scalar(0xf4891, cx + 0x1d0);
            at(0xf4899); v[1] = _mm_sub_ss(v[1], v[6]);
            at(0xf489d); v[0] = mul_scalar(v[0], v[1]);
            at(0xf48a1); v[0] = add_scalar(v[0], v[6]);
            write_float(0xf48a5, sp + 0x1c, v[0]);
        }
        extend(0xf48ab, sp + 0x70);
        extend(0xf48af, sp + 0x6c);
        at(0xf48b3); s.arctangent();
        at(0xf48b5); fp.push(fp.st(0));
        at(0xf48b7); fp.st(0) = std::fabs(fp.st(0));
        fp.st(0) = sub(ext(f(global(0xf48b9, 0x418a2c))), fp.st(0));
        scale(0xf48bf, address(0x46571c));
        round(0xf48c5, sp + 0x20, false);
        at(0xf48c9); fp.st(0) = std::fabs(fp.st(0));
        round(0xf48cb, sp + 0x2c);
        extend(0xf48cf, address(0x465048));
        exchange(0xf48d5);
        at(0xf48d7); s.compare_and_pop(fp.st(1));
        retain_x87(0xf48d9, 0);
        at(0xf48db);
        if (above()) {
            write_float(0xf48dd, sp + 0x14, v[6]);
            at(0xf48e3);
        } else {
            v[1] = constant(0xf48e5, 0x46503c);
            write_float(0xf48ed, sp + 0x14, v[1]);
        }
        extend(0xf48f3, address(0x465030));
        v[1] = scalar(0xf48f9, sp + 0x20);
        compare(0xf48ff, v[1], v[4]);
        fp.st(0) = sub(fp.st(0), ext(f(slot(0xf4902, 0x2c))));
        scale(0xf4906, sp + 0x14);
        round(0xf490a, sp + 0x14, false);
        at(0xf490e); fp.st(0) = std::fabs(fp.st(0));
        round(0xf4910, sp + 0x38);
        at(0xf4914);
        if (above()) {
            at(0xf4916); s.set(1, 1, 1);
            at(0xf4918);
        } else {
            at(0xf491a); s.set(1, flags.logic(0, 1), 1);
        }
        v[1] = scalar(0xf491c, sp + 0x14);
        compare(0xf4922, v[1], v[4]);
        at(0xf4925);
        if (above()) {
            at(0xf4927); s.set(2, 1, 1);
            at(0xf4929);
        } else {
            at(0xf492b); s.set(2, flags.logic(0, 1), 1);
        }
        at(0xf492d); flags.logic(cx & 255, 1);
        ax = slot(0xf492f, 0x10);
        at(0xf4933);
        if (!flags.zf) {
            v[7] = scalar(0xf4935, ax + 0x1f4);
            at(0xf493d);
        } else v[7] = scalar(0xf493f, ax + 0x1f8);
        at(0xf4947); flags.logic(dx & 255, 1);
        at(0xf4949);
        if (!flags.zf) {
            v[2] = scalar(0xf494b, ax + 0x22c);
            at(0xf4953);
        } else v[2] = scalar(0xf4955, ax + 0x230);
        flags.minus(read(0xf495d, ax + 0x218, 2), 1, 2);
        write_float(0xf4965, sp + 0x14, v[2]);
        at(0xf496b);
        return flags.zf;
    }

    // Each axis uses atan2(z, sqrt(x*x + y*y)). FPATAN and FSQRT use the
    // original extended-precision stack, including C1 on register copies.
    template<Word Site, Word Offset> void elevation() {
        at(Site); fp.push(fp.st(1));
        at(Site + 2); fp.st(0) = mul(fp.st(0), fp.st(2));
        at(Site + 4); fp.push(fp.st(3));
        at(Site + 6); fp.st(0) = mul(fp.st(0), fp.st(4));
        combine(Site + 8);
        at(Site + 10); fp.st(0) = root(fp.st(0));
        retain_x87(Site + 12, 3);
        exchange(Site + 14);
        at(Site + 16); std::swap(fp.st(0), fp.st(2));
        at(Site + 18); s.arctangent();
        retain_x87(Site + 20, 1);
        round(Site + 22, sp + Offset);
    }

    template<bool Lateral> void elevation_sign() {
        constexpr Word base = Lateral ? 0xf4a43 : 0xf49f4;
        constexpr unsigned axis = Lateral ? 2 : 0;
        constexpr unsigned input = Lateral ? 1 : 0;
        Word &direction = Lateral ? dx : cx;
        at(base);
        if (!flags.cf) {
            at(base + 2); v[5] = v[axis];
            at(base + 5);
        } else {
            at(base + 7); v[5] = v[4];
            at(base + 10); v[5] = _mm_sub_ss(v[5], v[axis]);
        }
        v[input] = scalar(base + 14, sp + (Lateral ? 0x24 : 0x20));
        compare(base + 20, v[input], v[4]);
        at(base + 23);
        if (above()) {
            at(base + 25); ax = 1;
            at(base + 30);
        } else {
            at(base + 32); ax = flags.logic(0, 4);
        }
        at(base + 34); direction &= 255;
        at(base + 37); flags.minus(direction, ax, 4);
        at(base + 39); v[1] = v[6];
        at(base + 42);
        if (!flags.zf) v[1] = constant(base + 44, 0x46503c);
    }

    void slope_response() {
        extend(0xf4971, bp + 0x10);
        v[2] = constant(0xf4974, 0x465aac);
        extend(0xf497c, bp + 0xc);
        at(0xf497f); v[0] = v[6];
        extend(0xf4982, bp + 0x14);
        elevation<0xf4985, 0x20>();
        extend(0xf499f, bp + 0x1c);
        v[1] = scalar(0xf49a2, sp + 0x20);
        extend(0xf49a8, bp + 0x18);
        at(0xf49ab); v[1] = mul_scalar(v[1], v[2]);
        extend(0xf49af, bp + 0x20);
        at(0xf49b2); v[1] = mul_scalar(v[1], v[1]);
        compare(0xf49b6, v[1], v[6]);
        elevation<0xf49b9, 0x24>();
        at(0xf49d3);
        if (!above()) { at(0xf49d5); v[0] = v[1]; }
        v[1] = scalar(0xf49d8, sp + 0x24);
        at(0xf49de); v[1] = mul_scalar(v[1], v[2]);
        at(0xf49e2); v[1] = mul_scalar(v[1], v[1]);
        compare(0xf49e6, v[1], v[6]);
        at(0xf49e9); v[2] = v[6];
        at(0xf49ec);
        if (!above()) { at(0xf49ee); v[2] = v[1]; }
        compare(0xf49f1, v[0], v[4]);
        elevation_sign<false>();
        compare(0xf4a28, v[2], v[4]);
        v[0] = constant(0xf4a2b, 0x4656a4);
        at(0xf4a33); v[1] = mul_scalar(v[1], v[5]);
        at(0xf4a37); v[1] = mul_scalar(v[1], v[7]);
        at(0xf4a3b); v[1] = mul_scalar(v[1], v[0]);
        at(0xf4a3f); v[7] = _mm_sub_ss(v[7], v[1]);
        elevation_sign<true>();
        v[2] = scalar(0xf4a77, sp + 0x14);
        at(0xf4a7d); v[1] = mul_scalar(v[1], v[5]);
        at(0xf4a81); v[1] = mul_scalar(v[1], v[2]);
        at(0xf4a85); v[1] = mul_scalar(v[1], v[0]);
        v[0] = scalar(0xf4a89, sp + 0x1c);
        at(0xf4a8f); v[2] = _mm_sub_ss(v[2], v[1]);
        write_float(0xf4a93, sp + 0x14, v[2]);
    }

    // Derive the target change per second. On a zero drive input the
    // angular response is measured from the negative velocity error.
    void acceleration_direction() {
        v[2] = mul_scalar(v[2], scalar(0xf4a99, sp + 0x38));
        v[7] = mul_scalar(v[7], scalar(0xf4a9f, sp + 0x2c));
        at(0xf4aa5); s.set(3, flags.right(bx & 255, 3, 1, false), 1);
        at(0xf4aa8); flags.logic(bx & 1, 1);
        at(0xf4aab); v[2] = add_scalar(v[2], v[7]);
        at(0xf4aaf);
        if (!flags.zf) v[2] = mul_scalar(v[2], constant(0xf4ab1, 0x451ff8));
        at(0xf4ab9); v[2] = mul_scalar(v[2], v[0]);
        at(0xf4abd); v[1] = v[2];
        v[2] = mul_scalar(v[2], scalar(0xf4ac0, sp + 0x70));
        at(0xf4ac6); v[1] = mul_scalar(v[1], v[3]);
        write_float(0xf4aca, sp + 0x38, v[1]);
        v[1] = _mm_sub_ss(v[1], scalar(0xf4ad0, sp + 0x60));
        at(0xf4ad6); v[3] = v[1];
        at(0xf4ad9); v[1] = v[6];
        v[1] = _mm_div_ss(v[1], scalar(0xf4adc, sp + 0x18));
        at(0xf4ae2); v[0] = v[1];
        at(0xf4ae5); v[0] = mul_scalar(v[0], v[3]);
        write_float(0xf4ae9, sp + 0x60, v[0]);
        v[0] = scalar(0xf4aef, src + 0x1b0);
        at(0xf4af7); flags.scalar_compare(v[0], v[4], true);
        at(0xf4afa); s.set(0, flags.bits() | 2u, 1, 8);
        at(0xf4afb); flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
        write_float(0xf4afe, sp + 0x3c, v[2]);
        v[2] = _mm_sub_ss(v[2], scalar(0xf4b04, sp + 0x64));
        at(0xf4b0a); v[1] = mul_scalar(v[1], v[2]);
        write_float(0xf4b0e, sp + 0x64, v[1]);
        write_float(0xf4b14, sp + 0x68, v[4]);
        at(0xf4b1a);
        bool driven = flags.pf;
        if (!driven) {
            v[0] = scalar(0xf4b1c, src + 0x1b4);
            driven = different(0xf4b24, 0xf4b27, 0xf4b28, 0xf4b2b, v[0], v[4]);
        }
        if (driven) {
            extend(0xf4b6c, sp + 0x3c);
            at(0xf4b70); s.set(0, 1, 1);
            extend(0xf4b72, sp + 0x38);
            at(0xf4b76);
        } else {
            extend(0xf4b2d, sp + 0x64);
            at(0xf4b31); s.set(0, flags.logic(0, 1), 1);
            at(0xf4b33); fp.st(0) = -fp.st(0);
            extend(0xf4b35, sp + 0x60);
            at(0xf4b39); fp.st(0) = -fp.st(0);
        }
        at(0xf4b3b); s.arctangent();
        round(0xf4b3d, sp + 0x14);
        extend(0xf4b41, sp + 0x14);
        v[0] = scalar(0xf4b45, sp + 0x14);
        compare(0xf4b4b, v[0], v[4]);
        at(0xf4b4e); fp.st(0) = std::fabs(fp.st(0));
        fp.st(0) = sub(ext(f(global(0xf4b50, 0x418a2c))), fp.st(0));
        scale(0xf4b56, address(0x46571c));
        at(0xf4b5c); fp.st(0) = std::fabs(fp.st(0));
        round(0xf4b5e, sp + 0x24);
        at(0xf4b62);
        if (above()) {
            write_float(0xf4b64, sp + 0x2c, v[6]);
            at(0xf4b6a);
        } else {
            v[0] = constant(0xf4b78, 0x46503c);
            write_float(0xf4b80, sp + 0x2c, v[0]);
        }
    }

    void acceleration_limit() {
        extend(0xf4b86, address(0x465030));
        at(0xf4b8c); flags.logic(ax & 255, 1);
        fp.st(0) = sub(fp.st(0), ext(f(slot(0xf4b8e, 0x24))));
        ax = slot(0xf4b92, 0x10);
        scale(0xf4b96, sp + 0x2c);
        at(0xf4b9a); fp.st(0) = std::fabs(fp.st(0));
        round(0xf4b9c, sp + 0x38);
        at(0xf4ba0);
        if (!flags.zf) {
            v[2] = scalar(0xf4ba2, ax + 0x1fc);
            v[1] = scalar(0xf4baa, ax + 0x234);
            at(0xf4bb2);
        } else {
            v[2] = scalar(0xf4bb4, ax + 0x200);
            v[1] = scalar(0xf4bbc, ax + 0x238);
        }
        s.set(0, read(0xf4bc4, src + 0x34f, 1), 1);
        at(0xf4bca); flags.logic(ax & 255, 1);
        v[1] = mul_scalar(v[1], scalar(0xf4bcc, sp + 0x38));
        v[2] = mul_scalar(v[2], scalar(0xf4bd2, sp + 0x24));
        at(0xf4bd8); v[1] = add_scalar(v[1], v[2]);
        at(0xf4bdc);
        if (!above()) return;
        extend(0xf4bde, sp + 0x90);
        at(0xf4be5); fp.st(0) = std::fabs(fp.st(0));
        extend(0xf4be7, address(0x4654b0));
        exchange(0xf4bed);
        at(0xf4bef); s.compare_and_pop(fp.st(1));
        retain_x87(0xf4bf1, 0);
        at(0xf4bf3);
        if (!above()) return;
        v[0] = constant(0xf4bf5, 0x46510c);
        at(0xf4bfd); ax &= 255;
        at(0xf4c00); v[2] = _mm_cvtsi32_ss(v[2], si(ax));
        v[2] = mul_scalar(v[2], constant(0xf4c04, 0x46508c));
        compare(0xf4c0c, v[2], v[0]);
        at(0xf4c0f);
        if (above()) { at(0xf4c11); v[2] = v[0]; }
        at(0xf4c14); v[6] = _mm_sub_ss(v[6], v[2]);
        at(0xf4c18); v[6] = mul_scalar(v[6], v[1]);
        at(0xf4c1c); v[1] = v[6];
    }

    void scale_acceleration() {
        v[1] = mul_scalar(v[1], scalar(0xf4c1f, sp + 0x1c));
        push(0xf4c25, cx);
        at(0xf4c26); ax = sp + 0x64;
        write_float(0xf4c2a, sp, v[1]);
        call(0xf4c2f, 0xa8380);
        s.set(0, read(0xf4c34, src + 0x352, 2), 2);
        at(0xf4c3b); flags.logic(ax & 0x20, 1);
        v[1] = scalar(0xf4c3d, sp + 0x68);
        v[2] = scalar(0xf4c43, sp + 0x64);
        v[3] = scalar(0xf4c49, sp + 0x60);
        at(0xf4c4f);
        bool scale_axes = !flags.zf;
        if (scale_axes) {
            v[0] = constant(0xf4c51, 0x46502c);
            at(0xf4c59);
        } else {
            at(0xf4c5b); flags.logic(ax & 0x10, 1);
            at(0xf4c5d);
            scale_axes = !flags.zf;
            if (scale_axes) v[0] = constant(0xf4c5f, 0x4650f4);
        }
        if (scale_axes) {
            at(0xf4c67); v[3] = mul_scalar(v[3], v[0]);
            at(0xf4c6b); v[2] = mul_scalar(v[2], v[0]);
            at(0xf4c6f); v[1] = mul_scalar(v[1], v[0]);
        }
        v[6] = scalar(0xf4c73, bp + 8);
        flags.scalar_compare(v[6], constant(0xf4c78, 0x465030), true);
        at(0xf4c7f); s.set(0, flags.bits() | 2u, 1, 8);
        at(0xf4c80); flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
        at(0xf4c83); v[0] = v[3];
        at(0xf4c86); v[4] = v[2];
        at(0xf4c89); v[5] = v[1];
        at(0xf4c8c);
        if (flags.pf) {
            at(0xf4c8e); v[0] = v[6];
            at(0xf4c91); v[4] = v[6];
            at(0xf4c94); v[5] = v[6];
            at(0xf4c97); v[0] = mul_scalar(v[0], v[3]);
            at(0xf4c9b); v[4] = mul_scalar(v[4], v[2]);
            at(0xf4c9f); v[5] = mul_scalar(v[5], v[1]);
        }
    }

    // Transform the three axis components to world space and accumulate the
    // scaled result, without contracting the individual multiplies and adds.
    void accumulate_linear() {
        v[1] = scalar(0xf4ca3, bp + 0x24);
        v[2] = scalar(0xf4ca8, bp + 0x18);
        v[3] = scalar(0xf4cad, bp + 0x1c);
        at(0xf4cb2); v[2] = mul_scalar(v[2], v[4]);
        bx = global(0xf4cb6, 0x46fc44);
        at(0xf4cbc); v[1] = mul_scalar(v[1], v[5]);
        at(0xf4cc0); v[1] = add_scalar(v[1], v[2]);
        v[2] = scalar(0xf4cc4, bp + 0xc);
        at(0xf4cc9); v[3] = mul_scalar(v[3], v[4]);
        at(0xf4ccd); v[2] = mul_scalar(v[2], v[0]);
        at(0xf4cd1); v[1] = add_scalar(v[1], v[2]);
        v[2] = scalar(0xf4cd5, bp + 0x28);
        at(0xf4cda); v[2] = mul_scalar(v[2], v[5]);
        at(0xf4cde); v[2] = add_scalar(v[2], v[3]);
        v[3] = scalar(0xf4ce2, bp + 0x10);
        at(0xf4ce7); v[3] = mul_scalar(v[3], v[0]);
        at(0xf4ceb); v[2] = add_scalar(v[2], v[3]);
        v[3] = scalar(0xf4cef, bp + 0x2c);
        at(0xf4cf4); v[3] = mul_scalar(v[3], v[5]);
        v[5] = scalar(0xf4cf8, bp + 0x20);
        at(0xf4cfd); v[5] = mul_scalar(v[5], v[4]);
        v[4] = scalar(0xf4d01, bp + 0x14);
        at(0xf4d06); v[4] = mul_scalar(v[4], v[0]);
        v[0] = scalar(0xf4d0a, bp + 0x6c);
        v[0] = mul_scalar(v[0], scalar(0xf4d0f, src + 0x370));
        at(0xf4d17); v[3] = add_scalar(v[3], v[5]);
        at(0xf4d1b); v[3] = add_scalar(v[3], v[4]);
        at(0xf4d1f); v[4] = v[0];
        at(0xf4d22); v[4] = mul_scalar(v[4], v[1]);
        v[4] = add_scalar(v[4], scalar(0xf4d26, sp + 0x54));
        at(0xf4d2c); v[1] = v[0];
        at(0xf4d2f); v[1] = mul_scalar(v[1], v[2]);
        v[1] = add_scalar(v[1], scalar(0xf4d33, sp + 0x58));
        at(0xf4d39); v[0] = mul_scalar(v[0], v[3]);
        v[0] = add_scalar(v[0], scalar(0xf4d3d, sp + 0x5c));
        write_float(0xf4d43, sp + 0x54, v[4]);
        at(0xf4d49); v[4] = _mm_setzero_ps();
        write_float(0xf4d4c, sp + 0x58, v[1]);
        write_float(0xf4d52, sp + 0x5c, v[0]);
    }

    // The three special definition types use the mean of a projection
    // and its vertical component. Opposing directions apply a bounded gain.
    void angular_gain() {
        cx = slot(0xf4d69, 0x10);
        s.set(0, read(0xf4d6d, cx + 0x218, 2), 2);
        at(0xf4d74); flags.minus(ax & 0xffff, 1, 2);
        at(0xf4d78);
        if (!flags.zf) {
            at(0xf4d7a); flags.minus(ax & 0xffff, 2, 2);
            at(0xf4d7e);
            if (!flags.zf) {
                at(0xf4d80); flags.minus(ax & 0xffff, 3, 2);
                at(0xf4d84);
            }
        }
        if (!flags.zf) {
            v[0] = scalar(0xf4d86, src + 0x9c);
            v[0] = mul_scalar(v[0], scalar(0xf4d8e, src + 0x84));
            v[1] = scalar(0xf4d96, src + 0x98);
            v[1] = mul_scalar(v[1], scalar(0xf4d9e, src + 0x80));
            v[6] = constant(0xf4da6, 0x46524c);
            v[7] = scalar(0xf4dae, sp + 0x90);
            at(0xf4db7); v[0] = add_scalar(v[0], v[1]);
            v[1] = scalar(0xf4dbb, src + 0x94);
            v[1] = mul_scalar(v[1], scalar(0xf4dc3, src + 0x7c));
            at(0xf4dc8); v[0] = add_scalar(v[0], v[1]);
            at(0xf4dcc);
        } else {
            v[0] = scalar(0xf4dd1, src + 0x84);
            v[0] = mul_scalar(v[0], scalar(0xf4dd9, src + 0x9c));
            v[1] = scalar(0xf4de1, src + 0x80);
            v[1] = mul_scalar(v[1], scalar(0xf4de9, src + 0x98));
            v[7] = scalar(0xf4df1, sp + 0x90);
            compare(0xf4dfa, v[7], v[4]);
            v[6] = constant(0xf4dfd, 0x465aa8);
            at(0xf4e05); v[0] = add_scalar(v[0], v[1]);
            v[1] = scalar(0xf4e09, src + 0x94);
            v[1] = mul_scalar(v[1], scalar(0xf4e11, src + 0x7c));
            at(0xf4e16); v[0] = add_scalar(v[0], v[1]);
            v[0] = add_scalar(v[0], scalar(0xf4e1a, src + 0x9c));
            v[0] = mul_scalar(v[0], constant(0xf4e22, 0x46502c));
            write_float(0xf4e2a, sp + 0x1c, v[6]);
            at(0xf4e30);
            if (above()) {
                at(0xf4e32); cx = 1;
                at(0xf4e37);
            } else {
                at(0xf4e39); cx = flags.logic(0, 4);
            }
            compare(0xf4e3b, v[0], v[4]);
            at(0xf4e3e);
            if (above()) {
                at(0xf4e40); ax = 1;
                at(0xf4e45);
            } else {
                at(0xf4e47); ax = flags.logic(0, 4);
            }
            at(0xf4e49); flags.minus(cx, ax, 4);
            at(0xf4e4b);
            if (flags.zf) return;
            compare(0xf4e4d, v[0], v[4]);
            at(0xf4e50);
            if (!flags.cf) {
                at(0xf4e52); v[1] = v[0];
                at(0xf4e55);
            } else {
                at(0xf4e57); v[1] = v[4];
                at(0xf4e5a); v[1] = _mm_sub_ss(v[1], v[0]);
            }
            v[2] = constant(0xf4e5e, 0x4654b0);
            compare(0xf4e66, v[2], v[1]);
            at(0xf4e69);
            if (above()) {
                at(0xf4e6b); v[1] = v[2];
                at(0xf4e6e);
            } else {
                v[3] = constant(0xf4e70, 0x46524c);
                compare(0xf4e78, v[1], v[3]);
                at(0xf4e7b);
                if (above()) { at(0xf4e7d); v[1] = v[3]; }
            }
            at(0xf4e80); v[1] = _mm_sub_ss(v[1], v[2]);
            v[1] = mul_scalar(v[1], constant(0xf4e84, 0x465a0c));
            at(0xf4e8c); v[1] = add_scalar(v[1], v[6]);
            at(0xf4e90); v[6] = v[1];
        }
        write_float(0xf4e93, sp + 0x1c, v[6]);
    }

    // A sign is assigned only to an ordered, nonzero magnitude. The flag
    // test itself and the signed multiplier are observable on faults.
    template<Word Site, Word Offset, unsigned Value, unsigned Zero> void store_sign() {
        at(Site);
        if (!flags.pf) return store(Site + 27, sp + Offset, 0);
        compare(Site + 2, v[Zero], v[Value]);
        at(Site + 5);
        if (above()) {
            store(Site + 7, sp + Offset, -1u);
            at(Site + 15);
        } else {
            store(Site + 17, sp + Offset, 1);
            at(Site + 25);
        }
    }
    void sign_bits(Word lahf, Word test) {
        at(lahf); s.set(0, flags.bits() | 2u, 1, 8);
        at(test); flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
    }
    void signed_scale(Word site, Word offset) {
        const auto sign = si(slot(site, offset));
        fp.st(0) = mul(fp.st(0), static_cast<long double>(sign));
    }

    bool angular_target() {
        at(0xf4e99); flags.scalar_compare(v[7], v[4], true);
        sign_bits(0xf4e9c, 0xf4e9d);
        store_sign<0xf4ea0, 0x14, 7, 4>();
        extend(0xf4ec3, sp + 0x90);
        at(0xf4eca); flags.scalar_compare(v[7], v[4], true);
        at(0xf4ecd); fp.st(0) = std::fabs(fp.st(0));
        sign_bits(0xf4ecf, 0xf4ed0);
        scale(0xf4ed3, sp + 0x1c);
        at(0xf4ed7); fp.st(0) = add(fp.st(0), fp.st(0));
        at(0xf4ed9); fp.st(0) = root(fp.st(0));
        signed_scale(0xf4edb, 0x14);
        round(0xf4edf, sp + 0x38);
        at(0xf4ee3);
        if (flags.pf) {
            compare(0xf4ee5, v[4], v[7]);
            at(0xf4ee8);
            if (above()) {
                at(0xf4eea); cx = flags.logic(-1u, 4);
                at(0xf4eed);
            } else {
                at(0xf4eef); cx = 1;
                at(0xf4ef4);
            }
        } else {
            at(0xf4ef6); cx = flags.logic(0, 4);
        }
        v[1] = scalar(0xf4ef8, sp + 0x38);
        if (different(0xf4efe, 0xf4f01, 0xf4f02, 0xf4f05, v[1], v[4])) {
            compare(0xf4f07, v[4], v[1]);
            at(0xf4f0a);
            if (above()) {
                at(0xf4f0c); ax = -1u;
                at(0xf4f11);
            } else {
                at(0xf4f13); ax = 1;
                at(0xf4f18);
            }
        } else {
            at(0xf4f1a); ax = flags.logic(0, 4);
        }
        at(0xf4f1c); flags.minus(cx, ax, 4);
        at(0xf4f1e);
        return flags.zf;
    }

    void limit_angular_target() {
        compare(0xf4f20, v[7], v[4]);
        at(0xf4f23);
        if (!flags.cf) {
            at(0xf4f25); v[5] = v[7];
            at(0xf4f28);
        } else {
            at(0xf4f2a); v[5] = v[4];
            at(0xf4f2d); v[5] = _mm_sub_ss(v[5], v[7]);
        }
        compare(0xf4f31, v[1], v[4]);
        at(0xf4f34);
        if (!flags.cf) {
            at(0xf4f36); v[2] = v[1];
            at(0xf4f39);
        } else {
            at(0xf4f3b); v[2] = v[4];
            at(0xf4f3e); v[2] = _mm_sub_ss(v[2], v[1]);
        }
        v[3] = scalar(0xf4f42, sp + 0x18);
        at(0xf4f48); v[2] = mul_scalar(v[2], v[3]);
        v[2] = mul_scalar(v[2], constant(0xf4f4c, 0x46507c));
        compare(0xf4f54, v[2], v[5]);
        at(0xf4f57);
        if (!above()) return;
        at(0xf4f59); v[1] = v[7];
        at(0xf4f5c); v[1] = _mm_div_ss(v[1], v[3]);
        v[1] = mul_scalar(v[1], constant(0xf4f60, 0x46502c));
        at(0xf4f68);
    }

    void accumulate_angular() {
        v[0] = scalar(0xf4d58, src + 0x370);
        compare(0xf4d60, v[0], v[4]);
        at(0xf4d63);
        if (!above()) {
            v[7] = scalar(0xf4fe9, sp + 0x4c);
            v[5] = scalar(0xf4fef, sp + 0x48);
            return;
        }
        angular_gain();
        if (angular_target()) limit_angular_target();
        else v[3] = scalar(0xf4f6a, sp + 0x18);
        at(0xf4f70); v[1] = _mm_sub_ss(v[1], v[0]);
        at(0xf4f74); v[0] = v[4];
        at(0xf4f77); v[1] = _mm_div_ss(v[1], v[3]);
        at(0xf4f7b); v[0] = _mm_sub_ss(v[0], v[6]);
        compare(0xf4f7f, v[0], v[1]);
        at(0xf4f82);
        if (above()) {
            at(0xf4f84); v[1] = v[0];
            at(0xf4f87);
        } else {
            compare(0xf4f89, v[1], v[6]);
            at(0xf4f8c);
            if (above()) { at(0xf4f8e); v[1] = v[6]; }
        }
        v[0] = scalar(0xf4f91, bp + 0x5c);
        v[5] = scalar(0xf4f96, src + 0x7c);
        v[7] = scalar(0xf4f9b, src + 0x80);
        at(0xf4fa3); v[0] = mul_scalar(v[0], v[1]);
        v[0] = mul_scalar(v[0], scalar(0xf4fa7, src + 0x370));
        v[1] = scalar(0xf4faf, src + 0x84);
        at(0xf4fb7); v[5] = mul_scalar(v[5], v[0]);
        v[5] = add_scalar(v[5], scalar(0xf4fbb, sp + 0x48));
        at(0xf4fc1); v[7] = mul_scalar(v[7], v[0]);
        v[7] = add_scalar(v[7], scalar(0xf4fc5, sp + 0x4c));
        at(0xf4fcb); v[1] = mul_scalar(v[1], v[0]);
        v[1] = add_scalar(v[1], scalar(0xf4fcf, sp + 0x50));
        write_float(0xf4fd5, sp + 0x48, v[5]);
        write_float(0xf4fdb, sp + 0x4c, v[7]);
        write_float(0xf4fe1, sp + 0x50, v[1]);
        at(0xf4fe7);
    }

    void in_air_axes() {
        v[0] = scalar(0xf500a, src + 0x78);
        v[0] = mul_scalar(v[0], scalar(0xf500f, src + 0x80));
        v[1] = scalar(0xf5017, src + 0x74);
        v[1] = mul_scalar(v[1], scalar(0xf501c, src + 0x84));
        dst = global(0xf5024, 0x46fc14);
        ax = read(0xf502a, dst + 4);
        dx = read(0xf502d, dst);
        cx = read(0xf502f, src + 0x70);
        at(0xf5032); v[0] = _mm_sub_ss(v[0], v[1]);
        v[1] = scalar(0xf5036, src + 0x78);
        v[1] = mul_scalar(v[1], scalar(0xf503b, src + 0x7c));
        write_float(0xf5040, sp + 0x60, v[0]);
        v[0] = scalar(0xf5046, src + 0x70);
        v[0] = mul_scalar(v[0], scalar(0xf504b, src + 0x84));
        at(0xf5053); v[0] = _mm_sub_ss(v[0], v[1]);
        v[1] = scalar(0xf5057, src + 0x70);
        v[1] = mul_scalar(v[1], scalar(0xf505c, src + 0x80));
        write_float(0xf5064, sp + 0x64, v[0]);
        v[0] = scalar(0xf506a, src + 0x74);
        v[0] = mul_scalar(v[0], scalar(0xf506f, src + 0x7c));
        store(0xf5074, sp + 0x30, ax);
        ax = slot(0xf5078, 0x60);
        store(0xf507c, sp + 0x2c, dx);
        dx = read(0xf5080, src + 0x74);
        store(0xf5083, sp + 0x38, cx);
        cx = slot(0xf5087, 0x64);
        store(0xf508b, sp + 0x24, ax);
        at(0xf508f); v[0] = _mm_sub_ss(v[0], v[1]);
        at(0xf5093); ax = sp + 0x38;
        write_float(0xf5097, sp + 0x68, v[0]);
        store(0xf509d, sp + 0x3c, dx);
        store(0xf50a1, sp + 0x28, cx);
        call(0xf50a5, 0x2b3e0);
        at(0xf50aa); ax = sp + 0x24;
        call(0xf50ae, 0x2b3e0);
    }

    // Resolve both signed control errors before clamping their gains.
    void upright_correction() {
        v[6] = scalar(0xf50c7, sp + 0x3c);
        v[1] = scalar(0xf50cd, sp + 0x38);
        v[4] = scalar(0xf50d3, src + 0x80);
        v[0] = scalar(0xf50db, src + 0x7c);
        v[7] = scalar(0xf50e0, sp + 0x28);
        v[2] = scalar(0xf50e6, sp + 0x24);
        v[5] = scalar(0xf50ec, src + 0x80);
        dx = read(0xf50f4, dst);
        ax = read(0xf50f6, dst + 4);
        at(0xf50f9); v[0] = mul_scalar(v[0], v[1]);
        v[1] = mul_scalar(v[1], scalar(0xf50fd, src + 0x94));
        at(0xf5105); v[4] = mul_scalar(v[4], v[6]);
        at(0xf5109); v[4] = add_scalar(v[4], v[0]);
        v[0] = scalar(0xf510d, src + 0x7c);
        at(0xf5112); v[0] = mul_scalar(v[0], v[2]);
        v[2] = mul_scalar(v[2], scalar(0xf5116, src + 0x94));
        at(0xf511e); v[5] = mul_scalar(v[5], v[7]);
        at(0xf5122); v[5] = add_scalar(v[5], v[0]);
        v[0] = scalar(0xf5126, src + 0x98);
        at(0xf512e); v[0] = mul_scalar(v[0], v[7]);
        at(0xf5132); v[0] = add_scalar(v[0], v[2]);
        v[2] = scalar(0xf5136, src + 0x98);
        at(0xf513e); v[2] = mul_scalar(v[2], v[6]);
        at(0xf5142); v[2] = add_scalar(v[2], v[1]);
        at(0xf5146); v[1] = v[3];
        at(0xf5149); v[1] = _mm_sub_ss(v[1], v[2]);
        store(0xf514d, sp + 0x38, dx);
        v[2] = scalar(0xf5151, sp + 0x38);
        at(0xf5157); v[2] = _mm_sub_ss(v[2], v[4]);
        store(0xf515b, sp + 0x3c, ax);
        v[4] = scalar(0xf515f, sp + 0x3c);
        at(0xf5165); v[4] = _mm_sub_ss(v[4], v[5]);
        v[5] = constant(0xf5169, 0x46502c);
        at(0xf5171); v[0] = mul_scalar(v[0], v[5]);
        at(0xf5175); v[2] = _mm_sub_ss(v[2], v[0]);
        at(0xf5179); v[1] = mul_scalar(v[1], v[5]);
        v[5] = scalar(0xf517d, sp + 0x6c);
        at(0xf5183); v[0] = v[2];
        at(0xf5186); v[0] = mul_scalar(v[0], v[5]);
        at(0xf518a); flags.scalar_compare(v[0], v[3], true);
        sign_bits(0xf518d, 0xf518e);
        at(0xf5191); v[4] = _mm_sub_ss(v[4], v[1]);
        write_float(0xf5195, sp + 0x38, v[2]);
        write_float(0xf519b, sp + 0x3c, v[4]);
        store_sign<0xf51a1, 0x1c, 0, 3>();
        extend(0xf51c4, sp + 0x38);
        at(0xf51c8); v[0] = v[4];
        v[0] = mul_scalar(v[0], scalar(0xf51cb, sp + 0x70));
        at(0xf51d1); fp.st(0) = std::fabs(fp.st(0));
        signed_scale(0xf51d3, 0x1c);
        at(0xf51d7); flags.scalar_compare(v[0], v[3], true);
        sign_bits(0xf51da, 0xf51db);
        round(0xf51de, sp + 0x24);
        store_sign<0xf51e2, 0x1c, 0, 3>();
        extend(0xf5205, sp + 0x3c);
        v[1] = scalar(0xf5209, sp + 0x24);
        v[7] = constant(0xf520f, 0x465030);
        at(0xf5217); fp.st(0) = std::fabs(fp.st(0));
        v[0] = constant(0xf5219, 0x452000);
        v[6] = constant(0xf5221, 0x465064);
        signed_scale(0xf5229, 0x1c);
        at(0xf522d); v[1] = add_scalar(v[1], v[7]);
        compare(0xf5231, v[0], v[1]);
        round(0xf5234, sp + 0x28);
        at(0xf5238);
        if (above()) {
            at(0xf523a); v[1] = v[0];
            at(0xf523d);
        } else {
            compare(0xf523f, v[1], v[6]);
            at(0xf5242);
            if (above()) { at(0xf5244); v[1] = v[6]; }
        }
        v[6] = constant(0xf5247, 0x465aa4);
        at(0xf524f); v[1] = mul_scalar(v[1], v[5]);
        v[5] = scalar(0xf5253, sp + 0x28);
        at(0xf5259); v[5] = add_scalar(v[5], v[7]);
        compare(0xf525d, v[0], v[5]);
        at(0xf5260); v[1] = mul_scalar(v[1], v[6]);
        v[1] = add_scalar(v[1], scalar(0xf5264, sp + 0x2c));
        at(0xf526a);
        if (!above()) {
            v[0] = constant(0xf526c, 0x465064);
            compare(0xf5274, v[5], v[0]);
            at(0xf5277);
            if (!above()) { at(0xf5279); v[0] = v[5]; }
        }
        v[0] = mul_scalar(v[0], scalar(0xf527c, sp + 0x70));
        at(0xf5282); v[0] = mul_scalar(v[0], v[6]);
        v[0] = add_scalar(v[0], scalar(0xf5286, sp + 0x30));
        at(0xf528c); v[5] = v[0];
        at(0xf528f); v[0] = v[7];
        v[0] = _mm_sub_ss(v[0], scalar(0xf5292, src + 0x84));
        v[0] = mul_scalar(v[0], constant(0xf529a, 0x465aa0));
        at(0xf52a2); v[2] = mul_scalar(v[2], v[0]);
        at(0xf52a6); v[4] = mul_scalar(v[4], v[0]);
        at(0xf52aa); v[2] = add_scalar(v[2], v[1]);
        at(0xf52ae); v[4] = add_scalar(v[4], v[5]);
        at(0xf52b2);
    }

    void accumulate_air() {
        v[0] = constant(0xf4ff5, 0x465030);
        flags.scalar_compare(v[0], scalar(0xf4ffd, src + 0x370), false);
        at(0xf5004);
        if (!above()) return;
        in_air_axes();
        v[0] = scalar(0xf50b3, src + 0x84);
        at(0xf50bb); v[3] = _mm_setzero_ps();
        compare(0xf50be, v[0], v[3]);
        at(0xf50c1);
        if (above()) upright_correction();
        else {
            v[0] = constant(0xf52b4, 0x465aa4);
            v[2] = scalar(0xf52bc, sp + 0x6c);
            v[4] = scalar(0xf52c2, sp + 0x70);
            v[7] = constant(0xf52c8, 0x465030);
            at(0xf52d0); v[2] = mul_scalar(v[2], v[0]);
            v[2] = add_scalar(v[2], scalar(0xf52d4, sp + 0x2c));
            at(0xf52da); v[4] = mul_scalar(v[4], v[0]);
            v[4] = add_scalar(v[4], scalar(0xf52de, sp + 0x30));
        }
        dx = read(0xf52e4, bx + 4);
        v[1] = scalar(0xf52e7, bp + 0x4c);
        v[0] = scalar(0xf52ec, sp + 0x64);
        ax = read(0xf52f2, bx + 8);
        cx = read(0xf52f5, bx);
        at(0xf52f7); v[1] = mul_scalar(v[1], v[2]);
        at(0xf52fb); v[0] = mul_scalar(v[0], v[1]);
        store(0xf52ff, sp + 0x70, dx);
        v[0] = add_scalar(v[0], scalar(0xf5303, sp + 0x70));
        at(0xf5309); v[5] = v[0];
        v[0] = scalar(0xf530c, sp + 0x68);
        at(0xf5312); v[0] = mul_scalar(v[0], v[1]);
        store(0xf5316, sp + 0x74, ax);
        v[0] = add_scalar(v[0], scalar(0xf531a, sp + 0x74));
        at(0xf5320); v[6] = v[0];
        v[0] = scalar(0xf5323, bp + 0x3c);
        at(0xf5328); v[0] = mul_scalar(v[0], v[4]);
        at(0xf532c); v[4] = _mm_setzero_ps();
        at(0xf532f); v[3] = _mm_sub_ss(v[3], v[0]);
        at(0xf5333); v[2] = v[1];
        v[2] = mul_scalar(v[2], scalar(0xf5336, sp + 0x60));
        v[1] = scalar(0xf533c, src + 0x74);
        at(0xf5341); v[0] = v[3];
        v[0] = mul_scalar(v[0], scalar(0xf5344, src + 0x70));
        store(0xf5349, sp + 0x6c, cx);
        v[2] = add_scalar(v[2], scalar(0xf534d, sp + 0x6c));
        at(0xf5353); v[0] = add_scalar(v[0], v[2]);
        v[2] = scalar(0xf5357, src + 0x78);
        at(0xf535c); v[1] = mul_scalar(v[1], v[3]);
        at(0xf5360); v[2] = mul_scalar(v[2], v[3]);
        at(0xf5364); v[1] = add_scalar(v[1], v[5]);
        at(0xf5368); v[3] = v[7];
        v[3] = _mm_sub_ss(v[3], scalar(0xf536b, src + 0x370));
        at(0xf5373); v[2] = add_scalar(v[2], v[6]);
        at(0xf5377); v[0] = mul_scalar(v[0], v[3]);
        v[0] = add_scalar(v[0], scalar(0xf537b, sp + 0x48));
        at(0xf5381); v[1] = mul_scalar(v[1], v[3]);
        v[1] = add_scalar(v[1], scalar(0xf5385, sp + 0x4c));
        at(0xf538b); v[2] = mul_scalar(v[2], v[3]);
        v[2] = add_scalar(v[2], scalar(0xf538f, sp + 0x50));
        write_float(0xf5395, sp + 0x48, v[0]);
        write_float(0xf539b, sp + 0x4c, v[1]);
        write_float(0xf53a1, sp + 0x50, v[2]);
        at(0xf53a7); v[7] = v[1];
        at(0xf53aa); v[5] = v[0];
    }

    // Accumulate the cross-axis contribution while the corresponding
    // vehicle flag is set. Keep the normalization call on the original ABI.
    void cross_axis() {
        s.set(1, read(0xf53ad, src + 0x348, 1), 1);
        at(0xf53b3); s.set(1, flags.right(cx & 255, 3, 1, false), 1);
        at(0xf53b6); flags.logic(cx & 1, 1);
        at(0xf53b9);
        if (flags.zf) return;
        v[1] = scalar(0xf53bf, src + 0x74);
        v[1] = mul_scalar(v[1], scalar(0xf53c4, sp + 0x7c));
        v[0] = scalar(0xf53ca, src + 0x78);
        v[0] = mul_scalar(v[0], scalar(0xf53cf, sp + 0x80));
        dx = slot(0xf53d8, 0x10);
        at(0xf53dc); v[1] = add_scalar(v[1], v[0]);
        v[0] = scalar(0xf53e0, sp + 0x78);
        v[0] = mul_scalar(v[0], scalar(0xf53e6, src + 0x70));
        at(0xf53eb); v[1] = add_scalar(v[1], v[0]);
        v[1] = _mm_div_ss(v[1], scalar(0xf53ef, dx + 0x1f4));
        compare(0xf53f7, v[4], v[1]);
        at(0xf53fa);
        if (above()) {
            at(0xf53fc); v[1] = v[4];
            at(0xf53ff);
        } else {
            v[0] = constant(0xf5401, 0x465030);
            compare(0xf5409, v[1], v[0]);
            at(0xf540c);
            if (above()) { at(0xf540e); v[1] = v[0]; }
        }
        compare(0xf5411, v[1], v[4]);
        v[6] = scalar(0xf5414, src + 0x78);
        v[0] = scalar(0xf5419, src + 0x74);
        v[0] = mul_scalar(v[0], scalar(0xf541e, src + 0x84));
        v[6] = mul_scalar(v[6], scalar(0xf5426, src + 0x80));
        v[3] = scalar(0xf542e, src + 0x70);
        v[3] = mul_scalar(v[3], scalar(0xf5433, src + 0x84));
        v[2] = scalar(0xf543b, src + 0x7c);
        v[2] = mul_scalar(v[2], scalar(0xf5440, src + 0x74));
        dst = global(0xf5445, 0x46fc50);
        at(0xf544b); v[6] = _mm_sub_ss(v[6], v[0]);
        v[0] = scalar(0xf544f, src + 0x7c);
        v[0] = mul_scalar(v[0], scalar(0xf5454, src + 0x78));
        at(0xf5459); v[3] = _mm_sub_ss(v[3], v[0]);
        v[0] = scalar(0xf545d, src + 0x70);
        v[0] = mul_scalar(v[0], scalar(0xf5462, src + 0x80));
        at(0xf546a); v[2] = _mm_sub_ss(v[2], v[0]);
        at(0xf546e);
        if (above()) {
            v[0] = scalar(0xf5474, bp + 0x4c);
            at(0xf5479); v[0] = mul_scalar(v[0], v[1]);
            v[0] = mul_scalar(v[0], scalar(0xf547d, src + 0x370));
            v[0] = mul_scalar(v[0], constant(0xf5485, 0x465a9c));
            at(0xf548d); v[7] = v[0];
            at(0xf5490); v[7] = mul_scalar(v[7], v[6]);
            at(0xf5494); v[7] = add_scalar(v[7], v[5]);
            at(0xf5498); v[5] = v[3];
            at(0xf549b); v[5] = mul_scalar(v[5], v[0]);
            v[5] = add_scalar(v[5], scalar(0xf549f, sp + 0x4c));
            write_float(0xf54a5, sp + 0x4c, v[5]);
            at(0xf54ab); v[5] = v[2];
            at(0xf54ae); v[5] = mul_scalar(v[5], v[0]);
            v[0] = scalar(0xf54b2, bp + 0x6c);
            v[5] = add_scalar(v[5], scalar(0xf54b7, sp + 0x50));
            at(0xf54bd); v[0] = mul_scalar(v[0], v[1]);
            v[0] = mul_scalar(v[0], scalar(0xf54c1, src + 0x370));
            v[0] = mul_scalar(v[0], constant(0xf54c9, 0x465a98));
            at(0xf54d1); v[1] = v[0];
            v[1] = mul_scalar(v[1], scalar(0xf54d4, dst));
            v[1] = add_scalar(v[1], scalar(0xf54d8, sp + 0x54));
            write_float(0xf54de, sp + 0x54, v[1]);
            v[1] = scalar(0xf54e4, dst + 4);
            at(0xf54e9); v[1] = mul_scalar(v[1], v[0]);
            v[1] = add_scalar(v[1], scalar(0xf54ed, sp + 0x58));
            write_float(0xf54f3, sp + 0x58, v[1]);
            v[1] = scalar(0xf54f9, dst + 8);
            write_float(0xf54fe, sp + 0x48, v[7]);
            v[7] = scalar(0xf5504, sp + 0x4c);
            at(0xf550a); v[1] = mul_scalar(v[1], v[0]);
            v[1] = add_scalar(v[1], scalar(0xf550e, sp + 0x5c));
            write_float(0xf5514, sp + 0x50, v[5]);
            v[5] = scalar(0xf551a, sp + 0x48);
            write_float(0xf5520, sp + 0x5c, v[1]);
        }
        s.set(3, read(0xf5526, src + 0x34c, 1), 1);
        at(0xf552c); flags.logic(bx & 255, 1);
        at(0xf552e);
        if (!above()) return;
        at(0xf5534); v[1] = v[2];
        v[1] = mul_scalar(v[1], scalar(0xf5537, dst + 4));
        v[2] = mul_scalar(v[2], scalar(0xf553c, dst));
        at(0xf5540); v[0] = v[3];
        v[0] = mul_scalar(v[0], scalar(0xf5543, dst + 8));
        v[3] = mul_scalar(v[3], scalar(0xf5548, dst));
        at(0xf554c); v[0] = _mm_sub_ss(v[0], v[1]);
        write_float(0xf5550, sp + 0x78, v[0]);
        at(0xf5556); v[0] = v[6];
        v[0] = mul_scalar(v[0], scalar(0xf5559, dst + 8));
        at(0xf555e); v[2] = _mm_sub_ss(v[2], v[0]);
        v[0] = scalar(0xf5562, dst + 4);
        at(0xf5567); v[0] = mul_scalar(v[0], v[6]);
        at(0xf556b); v[0] = _mm_sub_ss(v[0], v[3]);
        at(0xf556f); ax = sp + 0x78;
        write_float(0xf5573, sp + 0x7c, v[2]);
        write_float(0xf5579, sp + 0x80, v[0]);
        call(0xf5582, 0x30bd0);
        flags.scalar_compare(v[0], constant(0xf5587, 0x465048), false);
        at(0xf558e);
        if (above()) timed_weight();
        v[7] = scalar(0xf564f, sp + 0x4c);
        v[5] = scalar(0xf5655, sp + 0x48);
        at(0xf565b); v[4] = _mm_setzero_ps();
    }

    void timed_weight() {
        v[0] = constant(0xf5594, 0x465030);
        at(0xf559c); ax = bx & 255;
        at(0xf559f); v[2] = _mm_cvtsi32_ss(v[2], si(ax));
        v[2] = mul_scalar(v[2], scalar(0xf55a3, sp + 0x18));
        at(0xf55a9); v[1] = v[0];
        at(0xf55ac); v[1] = _mm_sub_ss(v[1], v[2]);
        at(0xf55b0); v[2] = _mm_setzero_ps();
        compare(0xf55b3, v[2], v[1]);
        at(0xf55b6);
        if (above()) {
            at(0xf55b8); v[1] = v[2];
            at(0xf55bb);
        } else {
            compare(0xf55bd, v[1], v[0]);
            at(0xf55c0);
            if (above()) { at(0xf55c2); v[1] = v[0]; }
        }
        v[0] = _mm_sub_ss(v[0], scalar(0xf55c5, src + 0x370));
        v[0] = mul_scalar(v[0], scalar(0xf55cd, bp + 0x6c));
        v[2] = scalar(0xf55d2, sp + 0x78);
        v[3] = scalar(0xf55d8, sp + 0x7c);
        v[4] = scalar(0xf55de, sp + 0x80);
        at(0xf55e7); v[0] = mul_scalar(v[0], v[1]);
        at(0xf55eb); v[1] = v[0];
        v[1] = mul_scalar(v[1], constant(0xf55ee, 0x465a94));
        v[0] = mul_scalar(v[0], constant(0xf55f6, 0x465a90));
        at(0xf55fe); v[2] = mul_scalar(v[2], v[1]);
        v[2] = add_scalar(v[2], scalar(0xf5602, sp + 0x54));
        at(0xf5608); v[3] = mul_scalar(v[3], v[1]);
        v[3] = add_scalar(v[3], scalar(0xf560c, sp + 0x58));
        at(0xf5612); v[4] = mul_scalar(v[4], v[1]);
        v[4] = add_scalar(v[4], scalar(0xf5616, sp + 0x5c));
        at(0xf561c); v[1] = v[0];
        v[1] = mul_scalar(v[1], scalar(0xf561f, dst));
        at(0xf5623); v[1] = add_scalar(v[1], v[2]);
        write_float(0xf5627, sp + 0x54, v[1]);
        v[1] = scalar(0xf562d, dst + 4);
        at(0xf5632); v[1] = mul_scalar(v[1], v[0]);
        v[0] = mul_scalar(v[0], scalar(0xf5636, dst + 8));
        at(0xf563b); v[1] = add_scalar(v[1], v[3]);
        at(0xf563f); v[0] = add_scalar(v[0], v[4]);
        write_float(0xf5643, sp + 0x58, v[1]);
        write_float(0xf5649, sp + 0x5c, v[0]);
    }

    void scale_motion() {
        v[0] = scalar(0xf565e, sp + 0x34);
        v[1] = scalar(0xf5664, sp + 0x54);
        at(0xf566a); v[1] = mul_scalar(v[1], v[0]);
        write_float(0xf566e, sp + 0x54, v[1]);
        v[1] = scalar(0xf5674, sp + 0x58);
        at(0xf567a); v[1] = mul_scalar(v[1], v[0]);
        write_float(0xf567e, sp + 0x58, v[1]);
        v[1] = scalar(0xf5684, sp + 0x5c);
        at(0xf568a); v[1] = mul_scalar(v[1], v[0]);
        write_float(0xf568e, sp + 0x5c, v[1]);
        v[1] = scalar(0xf5694, sp + 0x50);
        at(0xf569a); v[5] = mul_scalar(v[5], v[0]);
        at(0xf569e); v[7] = mul_scalar(v[7], v[0]);
        at(0xf56a2); v[1] = mul_scalar(v[1], v[0]);
        write_float(0xf56a6, sp + 0x48, v[5]);
        write_float(0xf56ac, sp + 0x4c, v[7]);
        write_float(0xf56b2, sp + 0x50, v[1]);
        at(0xf56b8); v[2] = v[0];
        at(0xf56bb);
    }

    bool contact_value() {
        flags.logic(read(0xf572f, ax + 4, 1) & 1u, 1);
        at(0xf5733);
        if (flags.zf) return false;
        s.set(2, read(0xf5735, ax + 0x32, 2), 2);
        at(0xf5739); flags.logic(dx & 0xffff, 2);
        at(0xf573c);
        if (flags.sf != flags.of) return false;
        at(0xf573e); dx = ((dx & 0xffff) ^ 0x8000) - 0x8000u;
        at(0xf5741); flags.minus(dx, dst, 4);
        at(0xf5743);
        if (flags.sf == flags.of) return false;
        bx = slot(0xf5745, 0x44);
        dx = signed_byte(0xf5749, bx + dx * 8 + 1);
        ax = read(0xf574e, ax + dx * 4 + 0x38);
        bx = slot(0xf5752, 0x10);
        store(0xf5756, cx, ax);
        at(0xf5758);
        return true;
    }

    // Original signed byte-size / 10 and base offset. Keep both halves of
    // the multiply visible through the next load and the count shift.
    void contact_rows() {
        cx = global(0xf56c0, 0x4e78d0);
        dx = read(0xf56c6, cx + 0x44);
        ax = slot(0xf56c9, 0x44);
        ax = read(0xf56cd, ax + dx + 8);
        cx = signed_short(0xf56d1, ax + 0x11a);
        dx = signed_short(0xf56d8, ax + 0x118);
        bx = slot(0xf56df, 0x10);
        at(0xf56e3); cx = flags.plus(cx, ax, 4);
        at(0xf56e5); ax = 0x66666667;
        at(0xf56ea);
        const auto product = std::int64_t(si(ax)) * si(dx);
        ax = Word(product); dx = Word(std::uint64_t(product) >> 32);
        flags.cf = flags.of = product != si(ax);
        ax = read(0xf56ec, bx + 0x2e8);
        at(0xf56f2); dx = flags.right(dx, 2, 4, true);
        at(0xf56f5); dst = dx;
        at(0xf56f7); dst = flags.right(dst, 31, 4, false);
        at(0xf56fa); dst = flags.plus(dst, dx, 4);
        at(0xf56fc); cx += dst * 2;
        at(0xf56ff); bp = flags.logic(0, 4);
        at(0xf5701); flags.logic(ax, 4);
        store(0xf5703, sp + 0x44, cx);
        at(0xf5707);
        if (flags.zf || flags.sf != flags.of) return;
        cx = slot(0xf5709, 0x8c);
        store(0xf5710, sp + 0x1c, bp);
        at(0xf5714); cx = flags.plus(cx, 0x130, 4);
        at(0xf571a);
        do {
            ax = read(0xf5720, bx + 0x2ec);
            ax = flags.plus(ax, slot(0xf5726, 0x1c), 4);
            write_float(0xf572a, cx - 4, v[2]);
            if (!contact_value()) write_float(0xf575a, cx, v[4]);
            const Word offset = flags.plus(slot(0xf575e, 0x1c), 0x4c, 4);
            w(s.memory, s.observe, 0xf575e, sp + 0x1c, 4, offset);
            ax = read(0xf5763, bx + 0x2e8);
            at(0xf5769); bp = flags.increment(bp, 4, false);
            at(0xf576a); cx = flags.plus(cx, 0xa8, 4);
            at(0xf5770); flags.minus(bp, ax, 4);
            at(0xf5772);
        } while (flags.sf != flags.of);
    }

    void integrate() {
        dst = slot(0xf5774, 0x8c);
        ax = slot(0xf577b, 0x88);
        v[0] = scalar(0xf5782, sp + 0x90);
        at(0xf578b); cx = sp + 0x48;
        push(0xf578f, cx);
        at(0xf5790); dx = sp + 0x58;
        push(0xf5794, dx); push(0xf5795, 0);
        push(0xf5797, dst); push(0xf5798, ax);
        write_float(0xf5799, dst + 0x8c, v[0]);
        call(0xf57a1, 0x2090a0);
    }

    void contact_fraction() {
        v[2] = constant(0xf57a6, 0x4651a0);
        flags.scalar_compare(v[2], scalar(0xf57ae, src + 0x84), false);
        at(0xf57b5);
        if (!above()) v[2] = scalar(0xf57b7, src + 0x84);
        cx = read(0xf57bf, bx + 0x2e8);
        at(0xf57c5); v[1] = _mm_setzero_ps();
        at(0xf57c8); bp = flags.logic(0, 4);
        at(0xf57ca); flags.logic(cx, 4);
        at(0xf57cc); v[0] = v[1];
        at(0xf57cf);
        if (flags.zf || flags.sf != flags.of) return;
        at(0xf57d1); ax = dst + 0x110;
        at(0xf57d7); dx = cx;
        at(0xf57d9);
        do {
            flags.minus(read(0xf57e0, ax, 1), 0, 1);
            at(0xf57e3);
            if (!flags.zf) { at(0xf57e5); bp = flags.increment(bp, 4, false); }
            at(0xf57e6); ax = flags.plus(ax, 0xa8, 4);
            at(0xf57eb); cx = flags.increment(cx, 4, true);
            at(0xf57ec);
        } while (!flags.zf);
        at(0xf57ee); flags.logic(dx, 4);
        at(0xf57f0);
        if (flags.zf || flags.sf != flags.of) return;
        at(0xf57f2); v[0] = _mm_cvtsi32_ss(v[0], si(bp));
        at(0xf57f6); v[3] = _mm_cvtsi32_ss(v[3], si(dx));
        at(0xf57fa); v[0] = _mm_div_ss(v[0], v[3]);
    }

    void finish_motion(Word site) {
        src = pop(site);
        bp = pop(site + 1);
        bx = pop(site + 2);
        at(site + 3); sp = flags.plus(sp, 0x74, 4);
        finish(site + 6, 12);
    }

    void blend_contacts() {
        at(0xf57fe); v[0] = mul_scalar(v[0], v[2]);
        compare(0xf5802, v[1], v[0]);
        at(0xf5805);
        if (!above()) {
            v[1] = constant(0xf5807, 0x465030);
            compare(0xf580f, v[0], v[1]);
            at(0xf5812);
            if (!above()) { at(0xf5814); v[1] = v[0]; }
        }
        v[2] = constant(0xf5817, 0x4650d8);
        at(0xf581f); v[0] = v[1];
        v[0] = _mm_sub_ss(v[0], scalar(0xf5822, src + 0x370));
        compare(0xf582a, v[0], v[2]);
        at(0xf582d);
        if (above()) {
            v[0] = scalar(0xf582f, src + 0x370);
            dst = pop(0xf5837);
            at(0xf5838); v[0] = add_scalar(v[0], v[2]);
            write_float(0xf583c, src + 0x370, v[0]);
            return finish_motion(0xf5844);
        }
        v[3] = constant(0xf584d, 0x44c804);
        compare(0xf5855, v[3], v[0]);
        at(0xf5858);
        if (above()) {
            v[0] = scalar(0xf585a, src + 0x370);
            dst = pop(0xf5862);
            at(0xf5863); v[0] = _mm_sub_ss(v[0], v[2]);
            write_float(0xf5867, src + 0x370, v[0]);
            return finish_motion(0xf586f);
        }
        dst = pop(0xf5878);
        write_float(0xf5879, src + 0x370, v[1]);
        finish_motion(0xf5881);
    }

    void update_motion() {
        if (motion_inputs()) {
            local_velocity();
            if (project_drive()) {
                if (drive_weights()) slope_response();
                acceleration_direction();
                acceleration_limit();
                scale_acceleration();
                accumulate_linear();
            }
            accumulate_angular();
            accumulate_air();
            cross_axis();
            scale_motion();
        } else {
            at(0xf56bd); v[4] = _mm_setzero_ps();
        }
        contact_rows();
        integrate();
        contact_fraction();
        blend_contacts();
    }
};
} // namespace halo2::native_vehicle_motion

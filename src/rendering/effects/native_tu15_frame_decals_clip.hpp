#pragma once

#include "rendering/effects/native_tu15_frame_decals_boundary.hpp"

namespace halo2::native_frame_decals {

// 182BB0. The first surface scans append more candidate IDs and update
// the pending count. The second pass groups compatible planes, picks a
// shared edge, rotates the decal and submits each selected surface once.
template<class State> void Frame<State>::clip(Trig cosine, Trig sine) {
    auto &[a, arg, index, definition, stack, frame, scan, geometry] = gp;
    push(0x182bb0, frame);
    frame = stack;
    stack = flags.logic(stack & ~7u, 4);
    a = 0x21dc;
    call(0x182bbb, 0x182bc0);
    a = read(0x182bc0, frame + 12);
    arg = read(0x182bc3, 0x4f0414);
    push(0x182bc9, definition);
    a = flags.logic(a & 0xffff, 4);
    push(0x182bcf, scan);
    a = flags.shift(a, 4, 4);
    definition = read(0x182bd3, a + arg + 8);
    scan = flags.logic(0, 4);
    push(0x182bd9, geometry);
    geometry = read(0x182bda, frame + 16);
    store(0x182bdd, geometry + 0x5802, Half(scan), 2);
    store(0x182be4, geometry + 0x5000, Half(scan), 2);
    a = read(0x182beb, index + 80);
    store(0x182bee, stack + 148, definition);
    store(0x182bf5, stack + 488, a);
    store(0x182bfc, stack + 32, 1);
    store(0x182c04, stack + 84, scan);
    do {
        arg = extend(scan);
        a = read(0x182c13, stack + 488 + arg * 4);
        index = stack + 84;
        push(0x182c1e, index);
        arg = stack + 0x11ec;
        push(0x182c26, arg);
        index = stack + 40;
        push(0x182c2b, index);
        index = flags.logic(0, 4);
        s.set(2, half(0x182c2e, definition + 2), 2, 0);
        arg = stack + 500;
        push(0x182c39, arg);
        arg = read(0x182c3a, frame + 20);
        scan = flags.increment(scan, 4, false);
        push(0x182c3e, index);
        index = read(0x182c3f, arg + 164);
        push(0x182c45, index);
        push(0x182c46, 1);
        push(0x182c48, a);
        a = read(0x182c49, frame + 8);
        push(0x182c4c, geometry);
        push(0x182c4d, arg);
        push(0x182c4e, a);
        call(0x182c4f, 0x182c54);
        flags.minus(Half(scan), half(0x182c54, stack + 32), 2);
    } while (less());
    arg = signed_half(0x182c5b, definition + 2);
    arg = flags.shift(arg, 4, 4);
    low(0, byte(0x182c62, 0x44eb3c + arg));
    if (test(Byte(a), 1)) {
        geometry = read(0x182c70, stack + 84);
        test(Half(geometry), 2);
        store(0x182c77, stack + 32, geometry);
        if (greater()) {
            do {
                index = flags.logic(0, 4);
                store(0x182c83, stack + 20, 0);
                store(0x182c8b, stack + 136, index);
                for (;;) {
                    flags.minus(Half(index), Half(geometry), 2);
                    if (!less()) break;
                    scan = extend(index);
                    arg = read(0x182c9e, stack + 0x11e8 + scan * 4);
                    equal(arg, none);
                    scan = stack + 0x11e8 + scan * 4;
                    store(0x182caf, stack + 16, arg);
                    if (!flags.zf) {
                        group_planes();
                        select_edge();
                        if (!rotate(cosine, sine)) {
                            scan = read(0x18393b, frame + 20);
                            arg = 35;
                            geometry = stack + 344;
                            at(0x18394a);
                            while (arg) {
                                store(0x18394a, geometry, read(0x18394a, scan));
                                const Word step = (s.other_flags & 1024) ? Word(-4) : 4;
                                scan += step;
                                geometry += step;
                                --arg;
                            }
                            scan = read(0x18394c, frame + 20);
                        }
                        flags.minus(half(0x18394f, stack + 20), 0, 2);
                        if (greater()) {
                            definition = half(0x183957, stack + 20);
                            geometry = stack + 488;
                            do {
                                index = read(0x183970, stack + 148);
                                arg = read(0x183977, scan + 164);
                                push(0x18397d, 0);
                                push(0x18397f, 0);
                                push(0x183981, 0);
                                a = flags.logic(0, 4);
                                s.set(0, half(0x183985, index + 2), 2, 0);
                                index = read(0x183989, geometry);
                                push(0x18398b, 0);
                                push(0x18398d, a);
                                a = read(0x18398e, frame + 16);
                                push(0x183991, arg);
                                push(0x183992, 0);
                                push(0x183994, index);
                                index = read(0x183995, frame + 8);
                                push(0x183998, a);
                                arg = stack + 380;
                                push(0x1839a0, arg);
                                push(0x1839a1, index);
                                call(0x1839a2, 0x1839a7);
                                geometry = flags.plus(geometry, 4, 4);
                                definition = flags.increment(definition, 4, true);
                            } while (!flags.zf);
                        }
                        arg = read(0x1839ad, stack + 32);
                        a = read(0x1839b1, stack + 20);
                        index = read(0x1839b5, stack + 136);
                        geometry = read(0x1839bc, stack + 84);
                        arg = flags.minus(arg, a, 4);
                        store(0x1839c2, stack + 32, arg);
                    }
                    index = flags.increment(index, 4, false);
                    equal(half(0x1839c7, stack + 20), 0, 2);
                    store(0x1839cd, stack + 136, index);
                    if (!flags.zf) break;
                }
                flags.minus(half(0x1839da, stack + 32), 0, 2);
            } while (greater());
        }
    }
    geometry = pop(0x1839e6);
    scan = pop(0x1839e7);
    definition = pop(0x1839e8);
    stack = frame;
    frame = pop(0x1839eb);
    finish(0x1839ec, 16);
}

// 182CB9. A negative plane index reverses the normal by subtracting
// from positive zero. Test bitwise equality before asking for the angle.
template<class State> void Frame<State>::group_planes() {
    auto &[plane, arg, index, list, stack, frame, surface, count] = gp;
    auto &x = s.xmm;
    list = read(0x182cb9, frame + 8);
    plane = read(0x182cbc, list + 44);
    arg = signed_half(0x182cbf, plane + arg * 8);
    list = read(0x182cc3, list + 12);
    x[2] = _mm_setzero_ps();
    store(0x182cc9, stack + 104, plane);
    plane = flags.plus(flags.shift(flags.logic(arg & 0x7fff, 4), 4, 4), list, 4);
    test(Byte(arg >> 8), 1);
    store(0x182cdb, stack + 144, list);
    if (flags.sf) {
        x[6] = x[2];
        x[6] = sub(x[6], scalar(0x182ce7, plane));
        x[5] = x[2];
        x[5] = sub(x[5], scalar(0x182cee, plane + 4));
        x[4] = x[2];
        x[4] = sub(x[4], scalar(0x182cf6, plane + 8));
        x[0] = x[2];
        x[0] = sub(x[0], scalar(0x182cfe, plane + 12));
        store(0x182d03, stack + 68, bits(x[6]));
        store(0x182d09, stack + 72, bits(x[5]));
        store(0x182d0f, stack + 76, bits(x[4]));
        store(0x182d15, stack + 80, bits(x[0]));
    } else {
        arg = read(0x182d1d, plane);
        store(0x182d1f, stack + 68, arg);
        arg = read(0x182d23, plane + 4);
        x[6] = scalar(0x182d26, stack + 68);
        store(0x182d2c, stack + 72, arg);
        arg = read(0x182d30, plane + 8);
        plane = read(0x182d33, plane + 12);
        x[5] = scalar(0x182d36, stack + 72);
        store(0x182d3c, stack + 76, arg);
        x[4] = scalar(0x182d40, stack + 76);
        store(0x182d46, stack + 80, plane);
    }
    plane = read(0x182d4a, stack + 20);
    list = read(0x182d4e, stack + 16);
    arg = extend(plane);
    plane = flags.increment(plane, 4, false);
    store(0x182d56, stack + 20, plane);
    plane = index + 1;
    flags.minus(Half(plane), Half(count), 2);
    store(0x182d60, stack + 488 + 4 * arg, list);
    store(0x182d67, surface, none);
    if (!less()) return;
    count = flags.minus(count, plane, 4);
    list = extend(plane);
    index = Half(count);
    list = stack + 0x11e8 + list * 4;
    store(0x182d82, stack + 48, index);
    do {
        surface = read(0x182d90, list);
        if (!equal(surface, none)) {
            plane = read(0x182d9b, stack + 104);
            arg = signed_half(0x182d9f, plane + surface * 8);
            count = read(0x182da3, stack + 144);
            plane = flags.plus(flags.shift(flags.logic(arg & 0x7fff, 4), 4, 4), count, 4);
            test(Byte(arg >> 8), 1);
            if (flags.sf) {
                x[0] = x[2];
                x[0] = sub(x[0], scalar(0x182dbd, plane));
                x[3] = x[2];
                x[3] = sub(x[3], scalar(0x182dc4, plane + 4));
                x[1] = x[2];
                x[1] = sub(x[1], scalar(0x182dcc, plane + 8));
                x[7] = x[2];
                x[7] = sub(x[7], scalar(0x182dd4, plane + 12));
                store(0x182dd9, stack + 112, bits(x[0]));
                store(0x182ddf, stack + 116, bits(x[3]));
                store(0x182de5, stack + 120, bits(x[1]));
                store(0x182deb, stack + 124, bits(x[7]));
            } else {
                arg = read(0x182df3, plane);
                index = read(0x182df5, plane + 4);
                store(0x182df8, stack + 112, arg);
                arg = read(0x182dfc, plane + 8);
                x[0] = scalar(0x182dff, stack + 112);
                store(0x182e05, stack + 116, index);
                index = read(0x182e09, plane + 12);
                x[3] = scalar(0x182e0c, stack + 116);
                store(0x182e12, stack + 120, arg);
                x[1] = scalar(0x182e16, stack + 120);
                store(0x182e1c, stack + 124, index);
            }
            plane = read(0x182e20, stack + 112);
            if (equal(read(0x182e24, stack + 68), plane)) {
                arg = read(0x182e2a, stack + 116);
                if (equal(read(0x182e2e, stack + 72), arg)) {
                    index = read(0x182e34, stack + 120);
                    equal(read(0x182e38, stack + 76), index);
                }
            }
            if (flags.zf) x[0] = x[2];
            else {
                x[0] = mul(x[0], x[6]);
                x[1] = mul(x[1], x[4]);
                x[0] = add(x[0], x[1]);
                x[1] = scalar(0x182e52, 0x46a0dc);
                x[3] = mul(x[3], x[5]);
                x[0] = add(x[0], x[3]);
                if (above(x[1], x[0])) x[0] = x[1];
                else {
                    x[2] = scalar(0x182e6c, 0x46a0d0);
                    if (above(x[0], x[2])) x[0] = x[2];
                    else {
                        above(x[1], x[0]);
                        above(x[0], x[2]);
                        store(0x182e8e, stack + 108, bits(x[2]));
                    }
                }
                store(0x182e96, stack + 108, bits(x[0]));
                s.fp.push(real(0x182e9c, stack + 108));
                call(0x182ea0, 0x182ea5);
                x[4] = scalar(0x182ea5, stack + 76);
                x[5] = scalar(0x182eab, stack + 72);
                x[6] = scalar(0x182eb1, stack + 68);
                x[2] = _mm_setzero_ps();
                spill(0x182eba, stack + 24);
                x[0] = scalar(0x182ebe, stack + 24);
            }
            plane = read(0x182ec4, stack + 148);
            arg = signed_half(0x182ecb, plane + 2);
            arg = flags.shift(arg, 4, 4);
            x[1] = scalar(0x182ed2, 0x44eb30 + arg);
            x[1] = mul(x[1], scalar(0x182eda, 0x46a164));
            flags.scalar_compare(x[1], x[0], false);
            if (!flags.cf) {
                index = read(0x182ee7, frame + 20);
                x[1] = scalar(0x182eea, index + 164);
                index = read(0x182ef2, frame + 8);
                x[1] = mul(x[1], scalar(0x182ef5, 0x46a12c));
                arg = stack + 68;
                count = surface;
                call(0x182f03, 0x182f08);
                if (above(x[1], x[0])) {
                    count = read(0x182f0d, stack + 16);
                    index = read(0x182f11, frame + 8);
                    arg = stack + 112;
                    call(0x182f18, 0x182f1d);
                    if (above(x[1], x[0])) {
                        plane = read(0x182f22, stack + 20);
                        arg = extend(plane);
                        plane = flags.increment(plane, 4, false);
                        store(0x182f2a, stack + 488 + arg * 4, surface);
                        store(0x182f31, stack + 20, plane);
                        store(0x182f35, list, none);
                    }
                }
            }
        }
        plane = read(0x182f3b, stack + 48);
        list = flags.plus(list, 4, 4);
        plane = flags.increment(plane, 4, true);
        store(0x182f43, stack + 48, plane);
    } while (!flags.zf);
}

// 182F4D. Traverse each surface's oriented edge ring. The first endpoint
// uses the plane as the left x87 operand, while the second swaps operands
// for Z and Y. Compare the first rounded scalar with the unrounded second.
template<class State> void Frame<State>::select_edge() {
    auto &[a, start, end, side, stack, frame, edge, surface] = gp;
    auto &x = s.xmm;
    auto &fp = s.fp;
    flags.minus(half(0x182f4d, stack + 20), 0, 2);
    store(0x182f53, stack + 128, none);
    if (!greater()) return;
    a = read(0x182f64, frame + 8);
    end = read(0x182f67, a + 52);
    a = read(0x182f6a, a + 60);
    store(0x182f6d, stack + 248, end);
    end = half(0x182f74, stack + 20);
    start = stack + 488;
    store(0x182f80, stack + 132, a);
    store(0x182f87, stack + 16, start);
    store(0x182f8b, stack + 24, end);
    do {
        a = read(0x182f90, stack + 16);
        surface = read(0x182f94, a);
        start = read(0x182f96, stack + 104);
        a = half(0x182f9a, start + 2 + surface * 8);
        store(0x182f9f, stack + 244, surface);
        store(0x182fa6, stack + 240, a);
        do {
            end = a * 3;
            a = read(0x182fb3, stack + 248);
            start = signed_half(0x182fba, a + end * 4 + 10);
            edge = a + end * 4;
            low(0, equal(start, surface));
            end = flags.logic(0, 4);
            low(2, !test(Byte(a), 1));
            side = Byte(a);
            a = read(0x182fd1, stack + 132);
            store(0x182fd8, stack + 252, side);
            start = half(0x182fdf, edge + end * 2);
            end = read(0x182fe3, stack + 132);
            start = flags.plus(flags.shift(start, 4, 4), end, 4);
            end = half(0x182fef, edge + side * 2);
            end = flags.plus(flags.shift(end, 4, 4), a, 4);
            a = read(0x182ff8, frame + 20);

            fp.push(real(0x182ffb, a + 76));
            fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x182ffe, start + 8));
            fp.push(real(0x183001, a + 72));
            fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x183004, start + 4));
            accumulate();
            fp.push(real(0x183009, a + 68));
            fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x18300c, start));
            accumulate();
            fp.st(0) = std::fabs(physics_step_detail::sub(fp.st(0), real(0x183010, a + 80)));
            spill(0x183015, stack + 28);
            fp.push(real(0x183019, end + 8));
            fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x18301c, a + 76));
            fp.push(real(0x18301f, end + 4));
            fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x183022, a + 72));
            accumulate();
            fp.push(real(0x183027, a + 68));
            fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x18302a, end));
            accumulate();
            fp.st(0) = std::fabs(physics_step_detail::sub(fp.st(0), real(0x18302e, a + 80)));
            round_top(0x183033, stack + 48);
            fp.push(real(0x183037, stack + 28));
            s.compare_and_pop(fp.st(1));
            fp.pop();
            if (!flags.cf && !flags.zf) {
                x[3] = scalar(0x183041, stack + 28);
                x[1] = scalar(0x183047, stack + 48);
            } else {
                x[1] = scalar(0x18304f, stack + 28);
                x[3] = scalar(0x183055, stack + 48);
            }
            bool accept = equal(read(0x18305b, stack + 128), none);
            if (!accept) {
                x[0] = scalar(0x183065, stack + 232);
                flags.scalar_compare(x[0], x[1], false);
                if (!flags.cf) {
                    x[0] = scalar(0x183077, stack + 208);
                    flags.scalar_compare(x[0], x[3], false);
                    accept = !flags.cf;
                }
            }
            if (accept) {
                a = read(0x183089, stack + 104);
                surface = signed_half(0x18308d, a + 8 * surface);
                side = read(0x183091, stack + 144);
                a = flags.plus(flags.shift(flags.logic(surface & 0x7fff, 4), 4, 4), side, 4);
                if (test(surface & 0x8000)) {
                    x[0] = x[2];
                    x[0] = sub(x[0], scalar(0x1830af, a));
                    store(0x1830b3, stack + 52, bits(x[0]));
                    x[0] = x[2];
                    x[0] = sub(x[0], scalar(0x1830bc, a + 4));
                    store(0x1830c1, stack + 56, bits(x[0]));
                    x[0] = x[2];
                    x[0] = sub(x[0], scalar(0x1830ca, a + 8));
                    store(0x1830cf, stack + 60, bits(x[0]));
                } else {
                    surface = read(0x1830d7, a);
                    store(0x1830d9, stack + 52, surface);
                    surface = read(0x1830dd, a + 4);
                    store(0x1830e0, stack + 56, surface);
                    surface = read(0x1830e4, a + 8);
                    a = read(0x1830e7, a + 12);
                    store(0x1830ea, stack + 60, surface);
                    store(0x1830ee, stack + 64, a);
                }
                a = read(0x1830f2, start);
                surface = read(0x1830f4, stack + 244);
                side = read(0x1830fb, stack + 252);
                store(0x183102, stack + 88, a);
                a = read(0x183106, start + 4);
                start = read(0x183109, start + 8);
                store(0x18310c, stack + 92, a);
                a = read(0x183110, end);
                store(0x183112, stack + 96, start);
                start = read(0x183116, end + 4);
                end = read(0x183119, end + 8);
                store(0x18311c, stack + 232, bits(x[1]));
                store(0x183125, stack + 208, bits(x[3]));
                store(0x18312e, stack + 212, a);
                store(0x183135, stack + 216, start);
                store(0x18313c, stack + 220, end);
                store(0x183143, stack + 128, surface);
            }
            a = half(0x18314a, edge + 4 + side * 2);
        } while (!equal(a, read(0x18314f, stack + 240)));
        start = read(0x18315c, stack + 16);
        a = read(0x183160, stack + 24);
        start = flags.plus(start, 4, 4);
        a = flags.increment(a, 4, true);
        store(0x183168, stack + 16, start);
        store(0x18316c, stack + 24, a);
    } while (!flags.zf);
}
} // namespace halo2::native_frame_decals

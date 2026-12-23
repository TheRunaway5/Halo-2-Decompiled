#pragma once

#include "rendering/effects/native_tu15_frame_decals_boundary.hpp"

namespace halo2::native_frame_decals {

// 181500. Resolve the first collision against world geometry or an
// instanced section. The scripted seed is temporarily based on the exact
// position words. Surface callbacks can change both seed and hit records.
template<class State> void Frame<State>::request() {
    auto &[a, arg, temp, context, stack, normal, hit, point] = gp;
    auto &x = s.xmm;
    const auto complete = [&](Word site) {
        point = pop(site);
        hit = pop(site + 1);
        normal = pop(site + 2);
        stack = flags.plus(stack, 0x1170, 4);
        finish(site + 9, 24);
    };
    a = 0x1170;
    call(0x181505, 0x18150a);
    low(0, byte(0x18150a, 0x47a2a8));
    test(Byte(a), 1);
    push(0x181511, normal);
    normal = read(0x181512, stack + 0x117c);
    push(0x181519, hit);
    push(0x18151a, point);
    hit = arg;
    point = temp;
    if (flags.zf) return complete(0x181bef);
    a = read(0x181525, stack + 0x1180);
    arg = read(0x18152c, 0x4f0414);
    a = flags.shift(flags.logic(a & 0xffff, 4), 4, 4);
    temp = read(0x18153a, arg + a + 8);
    a = read(0x18153e, 0x4f3cd8);
    arg = read(0x181543, a + 4);
    push(0x181546, context);
    context = read(0x181547, stack + 0x1190);
    store(0x18154e, stack + 56, arg);
    arg = flags.logic(none, 4);
    test(Byte(context), 1);
    store(0x181557, stack + 48, temp);
    store(0x18155b, stack + 19, 0, 1);
    store(0x181560, stack + 52, arg);
    store(0x181564, stack + 20, arg);
    if (!flags.zf) {
        arg = read(0x18156a, point + 4);
        temp = read(0x18156d, point + 8);
        temp = flags.logic(temp ^ arg, 4);
        temp = flags.logic(temp ^ read(0x181572, point), 4);
        temp = flags.logic(temp ^ 0xdeadc0de, 4);
        store(0x18157a, a + 4, temp);
    }
    a = normal;
    arg = read(0x18157f, a);
    temp = read(0x181581, a + 4);
    a = read(0x181584, a + 8);
    store(0x181587, stack + 32, a);
    a = stack + 24;
    store(0x18158f, stack + 24, arg);
    store(0x181593, stack + 28, temp);
    call(0x181597, 0x18159c);
    test(hit);
    x[0] = scalar(0x18159e, 0x46a18c);
    x[1] = scalar(0x1815a6, stack + 24);
    x[2] = scalar(0x1815ac, point);
    x[1] = mul(x[1], x[0]);
    x[2] = sub(x[2], x[1]);
    x[1] = scalar(0x1815b8, stack + 28);
    x[1] = mul(x[1], x[0]);
    store(0x1815c2, stack + 96, bits(x[2]));
    x[2] = scalar(0x1815c8, point + 4);
    x[2] = sub(x[2], x[1]);
    x[1] = scalar(0x1815d1, stack + 32);
    x[1] = mul(x[1], x[0]);
    x[0] = scalar(0x1815db, point + 8);
    x[0] = sub(x[0], x[1]);
    store(0x1815e4, stack + 100, bits(x[2]));
    store(0x1815ea, stack + 104, bits(x[0]));
    store(0x1815f0, stack + 144, 0xffff, 2);
    bool accepted = true;
    if (flags.zf || equal(read(0x1815fc, hit), 4)) {
        arg = stack + 108;
        push(0x181605, arg);
        push(0x181606, none);
        push(0x181608, none);
        push(0x18160a, normal);
        temp = stack + 112;
        push(0x18160f, temp);
        push(0x181610, 0x20800007);
        call(0x181615, 0x18161a);
        accepted = test(Byte(a), 1);
    }
    if (accepted) {
        if (!test(hit) || equal(read(0x181626, hit), 4)) hit = stack + 108;
        a = signed_half(0x18162f, hit + 32);
        store(0x181633, stack + 20, a);
        a = read(0x181637, hit);
        if (equal(a, 1)) {
            store(0x18163e, stack + 19, Byte(a), 1);
            a = hit + 8;
            arg = a;
            temp = read(0x181647, arg);
            store(0x181649, stack + 36, temp);
            temp = read(0x18164d, arg + 4);
            arg = read(0x181650, arg + 8);
            store(0x181653, stack + 40, temp);
            temp = read(0x181657, a);
            store(0x181659, stack + 44, arg);
            arg = read(0x18165d, a + 4);
            store(0x181660, 0x51df80, temp);
            temp = read(0x181666, a + 8);
            a = read(0x181669, stack + 0x1198);
            push(0x181670, a);
            a = read(0x181671, 0x4ecc10);
            store(0x181676, 0x51df84, arg);
            arg = read(0x18167c, stack + 0x1198);
            push(0x181683, arg);
            arg = read(0x181684, stack + 0x118c);
            push(0x18168b, context);
            store(0x18168c, 0x51df88, temp);
            temp = read(0x181692, stack + 0x1198);
            push(0x181699, temp);
            push(0x18169a, normal);
            push(0x18169b, 0);
            push(0x18169d, a);
            context = hit;
            store(0x1816a0, 0x47a2ac, 0);
            call(0x1816aa, 0x1816af);
        } else if (equal(a, 3)) {
            point = read(0x1816bd, hit + 60);
            a = read(0x1816c0, 0x4ecc18);
            point = flags.product(point, 88);
            temp = read(0x1816c8, a + 0x144);
            context = signed_half(0x1816ce, point + temp + 52);
            arg = read(0x1816d3, a + 0x13c);
            context = flags.product(context, 200);
            point = flags.plus(point, temp, 4);
            context = flags.plus(context, arg, 4);
            arg = stack + 108;
            if (!equal(hit, arg)) {
                arg = hit;
                a = stack + 108;
                call(0x1816f1, 0x1816f6);
            }
            temp = read(0x1816f6, hit + 60);
            hit = flags.plus(hit, 8, 4);
            a = read(0x1816fc, hit);
            arg = read(0x1816fe, hit + 4);
            store(0x181701, stack + 52, temp);
            temp = read(0x181705, hit + 8);
            store(0x181708, stack + 44, temp);
            temp = stack + 116;
            store(0x181710, stack + 40, arg);
            hit = temp;
            arg = point;
            store(0x181718, stack + 36, a);
            call(0x18171c, 0x181721);
            hit = stack + 148;
            temp = hit;
            call(0x18172a, 0x18172f);
            temp = stack + 60;
            a = normal;
            call(0x181735, 0x18173a);
            a = read(0x18173a, stack + 36);
            arg = read(0x18173e, stack + 40);
            hit = read(0x181742, stack + 0x1198);
            temp = read(0x181749, stack + 44);
            push(0x18174d, hit);
            store(0x18174e, 0x51df80, a);
            a = read(0x181753, stack + 0x1198);
            push(0x18175a, a);
            store(0x18175b, 0x51df84, arg);
            arg = read(0x181761, stack + 0x1198);
            push(0x181768, arg);
            arg = read(0x181769, stack + 0x1190);
            store(0x181770, 0x51df88, temp);
            temp = read(0x181776, stack + 0x1198);
            push(0x18177d, temp);
            a = stack + 76;
            push(0x181782, a);
            push(0x181783, point);
            context = flags.plus(context, 112, 4);
            push(0x181787, context);
            context = stack + 136;
            store(0x18178f, 0x47a2ac, 1);
            call(0x181799, 0x18179e);
            if (test(Byte(a), 1) && test(hit)) {
                push(0x1817a6, hit);
                push(0x1817a7, hit);
                push(0x1817a8, 4);
                push(0x1817aa, point);
                call(0x1817ab, 0x1817b0);
            }
        }
    }
    a = read(0x1817b0, stack + 48);
    x[0] = scalar(0x1817b4, a + 20);
    x[0] = mul(x[0], scalar(0x1817b9, 0x46a11c));
    bool seeded = false;
    if (above(x[0], scalar(0x1817c1, 0x46a16c))) {
        low(1, byte(0x1817ce, stack + 0x1190));
        seeded = test(Byte(arg), 1);
        if (!seeded) {
            low(1, byte(0x1817dd, stack + 19));
            if (test(Byte(arg), 1) || !equal(read(0x1817e5, stack + 52), none)) {
                nearby();
                low(0, byte(0x1819f4, stack + 19));
                if (!test(Byte(a), 1) && !axis_search()) {
                    context = pop(0x181bca);
                    return complete(0x181bcb);
                }
            }
        }
    } else {
        low(0, byte(0x181bd7, stack + 0x1190));
        seeded = test(Byte(a), 1);
    }
    if (seeded) {
        temp = read(0x181be2, stack + 56);
        a = read(0x181be6, 0x4f3cd8);
        store(0x181beb, a + 4, temp);
    }
    context = pop(0x181bee);
    complete(0x181bef);
}

// Broad phase and per-instance narrow phase. The length used to bound
// collection is computed on x87 and rounds once at the argument spill.
template<class State> void Frame<State>::nearby() {
    auto &[a, arg, temp, section, stack, index, count, instance] = gp;
    auto &x = s.xmm;
    auto &extended = s.fp;
    extended.push(real(0x1817f0, stack + 0x118c));
    arg = stack + 384;
    extended.st(0) = physics_step_detail::mul(extended.st(0), real(0x1817fe, a + 20));
    push(0x181801, arg);
    arg = read(0x181802, stack + 24);
    push(0x181806, 1024);
    extended.st(0) = physics_step_detail::mul(extended.st(0), real(0x18180b, 0x46a130));
    a = stack + 44;
    spill(0x181815, stack + 56);
    temp = read(0x181819, stack + 56);
    push(0x18181d, temp);
    push(0x18181e, a);
    a = read(0x18181f, stack + 68);
    call(0x181823, 0x181828);
    count = a;
    index = flags.logic(0, 4);
    test(count);
    store(0x18182e, stack + 20, count);
    if (!greater()) return;
    do {
        instance = read(0x181840, stack + 384 + index * 4);
        section = signed_half(0x181847, instance + 52);
        arg = read(0x18184b, 0x4ecc18);
        section = flags.product(section, 200);
        a = read(0x181857, arg + 0x13c);
        store(0x18185d, stack + 236, 0xffff, 2);
        for (Word i = 0; i < 3; ++i) {
            const auto site = 0x181867 + 17 * i;
            x[0] = scalar(site, instance + 60 + 4 * i);
            x[0] = sub(x[0], scalar(site + 5, stack + 36 + 4 * i));
            if (i < 2) store(site + 11, stack + 24 + 4 * i, bits(x[0]));
        }
        section = flags.plus(section, a, 4);
        a = stack + 24;
        store(0x18189a, stack + 32, bits(x[0]));
        call(0x1818a0, 0x1818a5);
        flags.scalar_compare(x[0], scalar(0x1818a5, 0x46a0ec), false);
        if (!flags.cf) {
            x[3] = scalar(0x1818b2, stack + 24);
            x[0] = scalar(0x1818b8, 0x46a18c);
            x[1] = mul(x[3], x[0]);
            x[1] = add(x[1], scalar(0x1818c7, stack + 36));
            store(0x1818cd, stack + 84, bits(x[1]));
            x[1] = scalar(0x1818d3, stack + 28);
            temp = stack + 200;
            push(0x1818e0, temp);
            x[2] = mul(x[1], x[0]);
            x[2] = add(x[2], scalar(0x1818e8, stack + 44));
            push(0x1818ee, none);
            store(0x1818f0, stack + 96, bits(x[2]));
            x[2] = scalar(0x1818f6, stack + 40);
            push(0x1818fc, none);
            x[4] = mul(x[2], x[0]);
            x[4] = add(x[4], scalar(0x181905, stack + 56));
            x[0] = scalar(0x18190b, stack + 60);
            x[0] = mul(x[0], scalar(0x181911, 0x46a11c));
            a = stack + 36;
            push(0x18191d, a);
            arg = stack + 100;
            store(0x181922, stack + 108, bits(x[4]));
            push(0x181928, arg);
            x[4] = mul(x[0], x[3]);
            x[1] = mul(x[1], x[0]);
            x[2] = mul(x[2], x[0]);
            push(0x181938, 0x800005);
            store(0x18193d, stack + 48, bits(x[4]));
            store(0x181943, stack + 52, bits(x[1]));
            store(0x181949, stack + 56, bits(x[2]));
            call(0x18194f, 0x181954);
            if (test(Byte(a), 1) && equal(read(0x18195c, stack + 200), 3)) {
                temp = read(0x18196a, stack + 260);
                a = read(0x181971, 0x4ecc18);
                temp = flags.product(temp, 88);
                temp = flags.plus(temp, read(0x181979, a + 0x144), 4);
                if (equal(instance, temp)) {
                    temp = stack + 208;
                    count = temp;
                    arg = instance;
                    call(0x18198e, 0x181993);
                    count = stack + 240;
                    temp = count;
                    call(0x18199c, 0x1819a1);
                    temp = stack + 24;
                    a = temp;
                    call(0x1819a7, 0x1819ac);
                    arg = read(0x1819ac, stack + 0x1194);
                    temp = read(0x1819b3, stack + 0x118c);
                    push(0x1819ba, 0);
                    push(0x1819bc, arg);
                    arg = read(0x1819bd, stack + 0x118c);
                    push(0x1819c4, 0);
                    push(0x1819c6, temp);
                    a = stack + 40;
                    push(0x1819cb, a);
                    section = flags.plus(section, 112, 4);
                    push(0x1819cf, instance);
                    push(0x1819d0, section);
                    section = stack + 228;
                    store(0x1819d8, 0x47a2ac, 2);
                    call(0x1819e2, 0x1819e7);
                    count = read(0x1819e7, stack + 20);
                }
            }
        }
        index = flags.increment(index, 4, false);
        flags.minus(index, count, 4);
    } while (less());
}

// If an instanced hit did not project onto the world, cast in each of
// TU1.5's six directions until the first accepted world projection.
template<class State> bool Frame<State>::axis_search() {
    auto &[a, arg, temp, context, stack, index, axis, attempt] = gp;
    auto &x = s.xmm;
    x[0] = _mm_setzero_ps();
    x[1] = scalar(0x181a03, 0x46a0d0);
    x[2] = scalar(0x181a0b, 0x46a0dc);
    constexpr Word zero_offsets[]{112, 116, 124, 128, 132, 140, 144, 152, 156, 160, 168, 172};
    for (Word i = 0; i < std::size(zero_offsets); ++i) {
        const auto site = i < 3 ? 0x181a13 + 6 * i : 0x181a25 + 9 * (i - 3);
        store(site, stack + zero_offsets[i], 0);
    }
    x[0] = scalar(0x181a76, stack + 48);
    x[0] = mul(x[0], scalar(0x181a7c, 0x46a11c));
    constexpr Word axes[]{108, 120, 136, 148, 164, 176};
    for (Word i = 0; i < std::size(axes); ++i) {
        const auto site = i < 2 ? 0x181a84 + 6 * i : 0x181a90 + 9 * (i - 2);
        store(site, stack + axes[i], bits(x[1 + (i & 1)]));
    }
    attempt = flags.logic(0, 4);
    store(0x181ab6, stack + 20, bits(x[0]));
    axis = stack + 116;
    for (;;) {
        x[1] = scalar(0x181ad0, 0x46a18c);
        x[2] = scalar(0x181ad8, axis - 8);
        x[2] = mul(x[2], x[1]);
        x[2] = add(x[2], scalar(0x181ae1, stack + 36));
        store(0x181ae7, stack + 60, bits(x[2]));
        x[2] = scalar(0x181aed, axis - 4);
        x[2] = mul(x[2], x[1]);
        x[2] = add(x[2], scalar(0x181af6, stack + 40));
        store(0x181afc, stack + 64, bits(x[2]));
        x[2] = scalar(0x181b02, axis);
        x[2] = mul(x[2], x[1]);
        x[1] = scalar(0x181b0a, axis - 8);
        x[2] = add(x[2], scalar(0x181b0f, stack + 44));
        arg = stack + 292;
        push(0x181b1c, arg);
        push(0x181b1d, none);
        x[1] = mul(x[1], x[0]);
        store(0x181b23, stack + 80, bits(x[1]));
        x[1] = scalar(0x181b29, axis - 4);
        push(0x181b2e, none);
        temp = stack + 84;
        x[1] = mul(x[1], x[0]);
        push(0x181b38, temp);
        a = stack + 76;
        store(0x181b3d, stack + 92, bits(x[1]));
        x[1] = scalar(0x181b43, axis);
        push(0x181b47, a);
        x[1] = mul(x[1], x[0]);
        push(0x181b4c, 0x20800007);
        store(0x181b51, stack + 352, 0xffff, 2);
        store(0x181b5b, stack + 92, bits(x[2]));
        store(0x181b61, stack + 104, bits(x[1]));
        call(0x181b67, 0x181b6c);
        if (test(Byte(a), 1) && equal(read(0x181b70, stack + 292), 1)) {
            arg = read(0x181b7a, stack + 0x1194);
            temp = read(0x181b81, stack + 0x118c);
            push(0x181b88, 0);
            push(0x181b8a, arg);
            arg = read(0x181b8b, 0x4ecc10);
            push(0x181b91, 0);
            push(0x181b93, temp);
            a = stack + 88;
            push(0x181b98, a);
            push(0x181b99, 0);
            push(0x181b9b, arg);
            arg = read(0x181b9c, stack + 0x11a0);
            context = stack + 320;
            store(0x181baa, 0x47a2ac, 3);
            call(0x181bb4, 0x181bb9);
            if (test(Byte(a), 1)) return true;
        }
        attempt = flags.increment(attempt, 4, false);
        axis = flags.plus(axis, 12, 4);
        flags.minus(attempt, 6, 4);
        if (!flags.cf) return false;
        x[0] = scalar(0x181ac2, stack + 20);
    }
}
} // namespace halo2::native_frame_decals

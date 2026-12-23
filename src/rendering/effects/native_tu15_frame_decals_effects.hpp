#pragma once

#include "rendering/effects/native_tu15_frame_decals_boundary.hpp"

namespace halo2::native_frame_decals {

// 18A850. Each of the four slots has its own object association. Only
// matching slots lose their timers, handles and count.
template<class State> void Frame<State>::clear_object() {
    auto &[table, invalid, object, b, stack, frame, zero, first] = gp;
    table = read(0x18a850, 0x4f9b54);
    s.xmm[0] = _mm_setzero_ps();
    push(0x18a858, zero);
    push(0x18a859, first);
    first = read(0x18a85a, table + 0x58);
    invalid = flags.logic(none, 4);
    zero = flags.logic(0, 4);
    const auto reset = [&](Word address, Word pos, Word second, Word handle) {
        store(pos, address + 0x1c, 0);
        store(second, address + 0x20, 0);
        const Word step = address == table + 0x58 ? 3 : 6;
        store(handle, address, invalid);
        store(handle + step, address + 4, invalid);
        store(handle + 2 * step, address + 8, invalid);
        store(handle + 3 * step, address + 0x18, zero, 2);
    };
    if (equal(first, object)) reset(table + 0x58, 0x18a866, 0x18a86b, 0x18a870);
    for (Word i = 0; i < 3; ++i) {
        const Word slot = table + 0xec + i * 0x94;
        const Word site = 0x18a87d + i * 0x31;
        if (equal(read(site, slot), object)) reset(slot, site + 8, site + 16, site + 24);
    }
    first = pop(0x18a910);
    zero = pop(0x18a911);
    finish(0x18a912);
}

// 18D540. The allocator may invalidate or replace the backing table.
template<class State> void Frame<State>::create_event() {
    auto &[result, event, table, b, stack, frame, object, d] = gp;
    result = flags.logic(none, 4);
    if (!equal(object, none)) {
        table = read(0x18d548, 0x4f9b5c);
        call(0x18d54e, 0x18d553);
        if (!equal(result, none)) {
            table = read(0x18d558, table + 0x44);
            s.xmm[0] = _mm_setzero_ps();
            event = table + 24 * flags.logic(result & 0xffffu, 4);
            low(2, 3);
            store(0x18d56e, event + 3, 3, 1);
            store(0x18d571, event + 2, 3, 1);
            table = read(0x18d574, stack + 4);
            store(0x18d578, event + 16, table);
            store(0x18d57b, event + 4, 0, 2);
            store(0x18d581, event + 5, flags.logic(byte(0x18d581, event + 5) | 1, 1), 1);
            store(0x18d585, event + 8, 0);
            store(0x18d58a, event + 12, object);
            store(0x18d58d, event + 6, 0xffff, 2);
            store(0x18d593, event + 4, flags.logic(byte(0x18d593, event + 4) | 1, 1), 1);
        }
    }
    finish(0x18d597, 4);
}

// 185910. Widen the three axes and origin to four lanes, load both
// sentinels, then traverse the shape. Maintain source/output alias order.
template<class State> void Frame<State>::shape_bounds() {
    auto &[matrix, maximum, minimum, b, stack, frame, c, d] = gp;
    auto &x = s.xmm;
    push(0x185910, frame);
    frame = stack;
    stack = flags.minus(flags.logic(stack & ~15u, 4), 0x50, 4);
    matrix = read(0x185919, 0x474d30);
    x[1] = scalar(0x18591e, matrix + 16);
    x[0] = scalar(0x185923, matrix + 4);
    store(0x185928, stack + 32, bits(x[1]));
    x[1] = scalar(0x18592e, matrix + 20);
    store(0x185933, stack + 36, bits(x[1]));
    x[1] = scalar(0x185939, matrix + 24);
    store(0x18593e, stack + 40, bits(x[1]));
    x[1] = scalar(0x185944, matrix + 28);
    store(0x185949, stack + 48, bits(x[1]));
    x[1] = scalar(0x18594f, matrix + 32);
    store(0x185954, stack + 16, bits(x[0]));
    x[0] = scalar(0x18595a, matrix + 8);
    store(0x18595f, stack + 52, bits(x[1]));
    x[1] = scalar(0x185965, matrix + 36);
    store(0x18596a, stack + 20, bits(x[0]));
    x[0] = scalar(0x185970, matrix + 12);
    store(0x185975, stack + 56, bits(x[1]));
    x[1] = scalar(0x18597b, matrix + 40);
    store(0x185980, stack, bits(x[1]));
    x[1] = scalar(0x185985, matrix + 44);
    store(0x18598a, stack + 24, bits(x[0]));
    x[0] = _mm_setzero_ps();
    store(0x185993, stack + 4, bits(x[1]));
    x[1] = scalar(0x185999, matrix + 48);
    push(0x18599e, maximum);
    store(0x18599f, stack + 32, 0);
    store(0x1859a5, stack + 48, 0);
    store(0x1859ab, stack + 64, 0);
    store(0x1859b1, stack + 16, 0);
    store(0x1859b7, stack + 12, bits(x[1]));
    x[0] = vector(0x1859bd, stack + 4);
    publish(0x1859c2, stack + 68, x[0]);
    x[0] = scalar(0x1859c7, 0x45695c);
    push(0x1859cf, minimum);
    store(0x1859d0, minimum, bits(x[0]));
    x[0] = scalar(0x1859d4, 0x44aac8);
    matrix = stack + 24;
    push(0x1859e0, matrix);
    store(0x1859e1, maximum, bits(x[0]));
    maximum = read(0x1859e5, frame + 8);
    push(0x1859e8, 0);
    push(0x1859ea, maximum);
    call(0x1859eb, 0x1859f0);
    stack = frame;
    frame = pop(0x1859f2);
    finish(0x1859f3, 4);
}

// 1870C0. Gather candidate pieces around the contact in a local array.
// Calls may replace both the array and its backing map. A grown buffer
// belongs to the Havok allocator. Notify only if a piece actually changed.
template<class State> void Frame<State>::radial() {
    auto &[a, owner, input, group, stack, frame, piece, index] = gp;
    auto &x = s.xmm;
    push(0x1870c0, frame);
    frame = stack;
    stack = flags.minus(flags.logic(stack & ~15u, 4), 0x834, 4);
    a = read(0x1870cc, 0x4f9b50);
    equal(byte(0x1870d1, a), 0, 1);
    push(0x1870d4, group);
    push(0x1870d5, piece);
    push(0x1870d6, index);

    const auto enabled = [&] {
        if (flags.zf) return false;
        input = read(0x1870dd, frame + 8);
        owner = read(0x1870e0, input);
        a = read(0x1870e2, 0x4f0414);
        x[0] = _mm_setzero_ps();
        owner = flags.shift(flags.logic(owner & 0xffff, 4), 4, 4);
        owner = read(0x1870f3, a + owner + 8);
        x[1] = scalar(0x1870f7, owner + 32);
        if (!different(x[1], x[0])) {
            x[1] = scalar(0x187105, owner + 36);
            if (!different(x[1], x[0])) return false;
        }
        a = read(0x187117, 0x502088);
        x[1] = scalar(0x18711c, owner + 4);
        piece = flags.logic(0, 4);
        equal(a, piece);
        store(0x187125, stack + 24, bits(x[1]));
        store(0x18712b, stack + 23, 0, 1);
        return !flags.zf;
    };
    if (enabled()) {
        for (Word i = 0; i < 3; ++i) {
            x[1] = scalar(0x187136 + 11 * i, input + 48 + 4 * i);
            if (i == 2) owner = stack + 60;
            store(i == 2 ? 0x187155 : 0x18713b + 11 * i, stack + 32 + 4 * i, bits(x[1]));
        }
        store(0x18715b, stack + 44, bits(x[0]));
        store(0x187161, stack + 48, owner);
        store(0x187165, stack + 52, piece);
        store(0x187169, stack + 56, 0x80000200);
        call(0x187171, 0x187176);
        x[1] = _mm_setzero_ps();
        x[0] = scalar(0x187179, stack + 24);
        if (above(x[1], x[0])) x[0] = x[1];
        x[1] = vector(0x187187, stack + 32);
        owner = read(0x18718c, 0x502088);
        input = read(0x187192, owner);
        a = stack + 48;
        push(0x187198, a);
        a = stack + 36;
        publish(0x18719d, stack + 36, x[1]);
        push(0x1871a2, a);
        store(0x1871a3, stack + 52, bits(x[0]));
        call(0x1871a9, 0x1871ac, read(0x1871a9, input + 40));
        call(0x1871ac, 0x1871b1);
        a = read(0x1871b1, stack + 52);
        flags.minus(a, piece, 4);
        if (greater()) {
            owner = flags.plus(read(0x1871b9, 0x4ecc18), 0x210, 4);
            store(0x1871c5, stack + 24, piece);
            store(0x1871c9, stack + 28, owner);
            do {
                input = read(0x1871d0, stack + 48);
                a = read(0x1871d4, stack + 24);
                piece = read(0x1871d8, input + 4 * a);
                owner = read(0x1871db, stack + 28);
                input = read(0x1871df, owner);
                piece = flags.shift(piece, 5, 4);
                index = signed_half(0x1871e4, input + piece + 2);
                group = signed_half(0x1871e9, input + piece);
                piece = flags.plus(piece, input, 4);
                a = index;
                owner = group;
                call(0x1871f3, 0x1871f8);
                if (test(Byte(a), 1)) {
                    input = read(0x1871fc, piece + 4);
                    a = read(0x1871ff, frame + 8);
                    push(0x187202, input);
                    push(0x187203, a);
                    push(0x187204, index);
                    a = group;
                    call(0x187207, 0x18720c);
                    store(0x18720c, stack + 23, 1, 1);
                }
                a = read(0x187211, stack + 24);
                owner = read(0x187215, stack + 52);
                a = flags.increment(a, 4, false);
                flags.minus(a, owner, 4);
                store(0x18721c, stack + 24, a);
            } while (less());
        }
        a = read(0x187222, stack + 56);
        test(a);
        if (!flags.sf) {
            owner = read(0x18722a, 0x48c938);
            input = read(0x187230, owner);
            a = flags.logic(a & 0x7fffffffu, 4);
            push(0x187237, 18);
            a = flags.shift(a, 2, 4);
            push(0x18723c, a);
            a = read(0x18723d, stack + 56);
            push(0x187241, a);
            call(0x187242, 0x187245, read(0x187242, input + 20));
        }
        low(0, byte(0x187245, stack + 23));
        if (test(Byte(a), 1)) {
            push(0x18724d, owner);
            a = stack;
            store(0x187250, a, 0, 1);
            call(0x187253, 0x187258);
            stack = flags.plus(stack, 4, 4);
        }
    }
    index = pop(0x18725b);
    piece = pop(0x18725c);
    group = pop(0x18725d);
    stack = frame;
    frame = pop(0x187260);
    finish(0x187261, 4);
}
} // namespace halo2::native_frame_decals

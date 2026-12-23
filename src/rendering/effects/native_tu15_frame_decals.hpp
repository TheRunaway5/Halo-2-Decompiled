#pragma once

#include "rendering/effects/native_tu15_frame_decals_effects.hpp"
#include "rendering/effects/native_tu15_frame_decals_shape.hpp"
#include "rendering/effects/native_tu15_frame_decals_request.hpp"
#include "rendering/effects/native_tu15_frame_decals_orientation.hpp"
#include "rendering/effects/native_tu15_frame_decals_placement.hpp"
#include "rendering/effects/native_tu15_frame_decals_clip.hpp"
#include "rendering/effects/native_tu15_frame_decals_rotation.hpp"
#include "rendering/effects/native_tu15_frame_decals_publication.hpp"

namespace halo2::native_frame_decals {

// 181320. Collect instances in intersecting clusters. The exclusion bit
// and the per-instance visited bits share one 1024-bit mask. TU1.5 marks
// a hit only after publishing its pointer, even when the output aliases
// the mask, and measures distance in X, Z, Y accumulation order.
template<class State> void Frame<State>::collect() {
    auto &[i, cluster, count, point, stack, found, entry, j] = gp;
    auto &x = s.xmm;
    stack = flags.minus(stack, 0x488, 4);
    push(0x181326, found);
    push(0x181327, entry);
    entry = i;
    i = flags.logic(0, 4);
    equal(Half(cluster), none, 2);
    push(0x181330, j);
    bool single = false;
    if (!flags.zf) {
        x[4] = scalar(0x181333, stack + 0x49c);
        if (above(x[4], scalar(0x18133c, 0x46a0e8))) {
            i = read(0x181349, 0x4f3ce4);
            count = read(0x18134e, stack + 0x49c);
            i = flags.increment(i, 4, false);
            store(0x181356, 0x4f3ce4, i);
            i = stack + 0x94;
            push(0x181362, i);
            i = read(0x181363, stack + 0x49c);
            push(0x18136a, 512);
            push(0x18136f, count);
            push(0x181370, i);
            push(0x181371, cluster);
            store(0x181372, 0x4f3ce1, 1, 1);
            call(0x181379, 0x18137e);
            flags.minus(Half(i), 512, 2);
            store(0x181382, 0x4f3ce1, 0, 1);
            if (greater()) i = 512;
        } else {
            single = true;
            i = 1;
            store(0x1814ee, stack + 0x94, Half(cluster), 2);
        }
    }
    if (!single) x[4] = scalar(0x181390, stack + 0x49c);
    count = extend(i);
    i = flags.logic(0, 4);
    found = flags.logic(0, 4);
    equal(entry, none);
    cluster = 32;
    j = stack + 20;
    store(0x1813ac, stack + 16, count);
    fill(0x1813b0);
    if (!flags.zf) {
        cluster = flags.right(entry, 5, 4, true);
        i = stack + 20 + 4 * cluster;
        cluster = flags.logic(entry & 31, 4);
        entry = flags.shift(1, cluster, 4);
        store(0x1813c9, i, flags.logic(read(0x1813c9, i) | entry, 4));
    }
    i = flags.logic(0, 4);
    test(count);
    store(0x1813cf, stack + 12, i);
    if (greater()) {
        push(0x1813d9, point);
        do {
            entry = signed_half(0x1813e0, stack + 0x98 + i * 2);
            cluster = read(0x1813e8, 0x4ecc18);
            entry = flags.product(entry, 0xb0);
            j = read(0x1813f4, cluster + 0xa0);
            cluster = read(0x1813fa, j + entry + 0x98);
            entry = flags.plus(entry, j, 4);
            j = flags.logic(0, 4);
            test(cluster);
            if (greater()) {
                do {
                    count = read(0x181410, entry + 0x9c);
                    i = signed_half(0x181416, count + j * 2);
                    cluster = flags.logic(i & 31, 4);
                    count = flags.shift(1, cluster, 4);
                    cluster = flags.right(i, 5, 4, true);
                    point = read(0x18142b, stack + 24 + 4 * cluster);
                    test(count & point);
                    cluster = stack + 24 + 4 * cluster;
                    if (flags.zf) {
                        flags.minus(found, read(0x181437, stack + 0x4a4), 4);
                        if (less()) {
                            point = read(0x181440, 0x4ecc18);
                            i = flags.product(i, 88);
                            i = flags.plus(i, read(0x181449, point + 0x144), 4);
                            point = read(0x18144f, stack + 0x49c);
                            x[1] = scalar(0x181456, point);
                            x[1] = sub(x[1], scalar(0x18145a, i + 60));
                            x[3] = scalar(0x18145f, point + 8);
                            x[3] = sub(x[3], scalar(0x181464, i + 68));
                            x[2] = scalar(0x181469, point + 4);
                            x[2] = sub(x[2], scalar(0x18146e, i + 64));
                            x[0] = scalar(0x181473, i + 72);
                            x[5] = add(mul(x[1], x[1]), mul(x[3], x[3]));
                            x[1] = mul(x[2], x[2]);
                            x[5] = add(x[5], x[1]);
                            x[0] = add(x[0], x[4]);
                            x[1] = mul(x[0], x[0]);
                            flags.scalar_compare(x[1], x[5], false);
                            if (!flags.cf) {
                                point = read(0x1814a5, stack + 0x4a8);
                                store(0x1814ac, point + found * 4, i);
                                i = read(0x1814af, cluster);
                                found = flags.increment(found, 4, false);
                                i = flags.logic(i | count, 4);
                                store(0x1814b4, cluster, i);
                            }
                        }
                    }
                    i = read(0x1814b6, entry + 0x98);
                    j = flags.increment(j, 4, false);
                    flags.minus(j, i, 4);
                } while (less());
                i = read(0x1814c5, stack + 16);
                count = read(0x1814c9, stack + 20);
            }
            i = flags.increment(i, 4, false);
            flags.minus(i, count, 4);
            store(0x1814d0, stack + 16, i);
        } while (less());
        point = pop(0x1814da);
    }
    j = pop(0x1814db);
    entry = pop(0x1814dc);
    i = found;
    found = pop(0x1814df);
    stack = flags.plus(stack, 0x488, 4);
    finish(0x1814e6, 16);
}

// 181CB0. Walk the authored chain, resolve placement, clip against the
// current surfaces and publish decal geometry. Keep stack probing and the
// child-visible temporary buffers intact. The result accumulates hits.
template<class State> void Frame<State>::project() {
    auto &[a, arg, temp, surface, stack, frame, datum, position] = gp;
    push(0x181cb0, frame);
    frame = stack;
    stack = flags.logic(stack & ~7u, 4);
    a = 0x5938;
    call(0x181cbb, 0x181cc0);
    push(0x181cc0, datum);
    datum = arg;
    arg = flags.logic(0, 4);
    for (Word i = 0; i < 5; ++i)
        store(0x181cc5 + 4 * i, stack + 8 + 4 * i, arg);
    low(0, flags.logic(0, 1));
    equal(datum, none);
    store(0x181cde, stack + 28, arg);
    push(0x181ce2, position);
    store(0x181ce3, stack + 11, Byte(a), 1);
    store(0x181ce7, stack + 36, arg);
    store(0x181ceb, stack + 12, Byte(arg), 1);
    if (!flags.zf) {
        do {
            if (equal(half(0x181cf5, surface + 32), none, 2)) break;
            a = flags.logic(0, 4);
            arg = 68;
            position = stack + 40;
            fill(0x181d0b);
            arg = read(0x181d0d, frame + 32);
            position = read(0x181d10, frame + 24);
            temp = stack + 12;
            push(0x181d17, temp);
            temp = read(0x181d18, frame + 28);
            a = stack + 44;
            push(0x181d1f, a);
            a = read(0x181d20, frame + 20);
            push(0x181d23, arg);
            arg = read(0x181d24, frame + 16);
            push(0x181d27, temp);
            push(0x181d28, position);
            push(0x181d29, a);
            push(0x181d2a, arg);
            arg = read(0x181d2b, frame + 12);
            push(0x181d2e, surface);
            push(0x181d2f, datum);
            call(0x181d30, 0x181d35);
            if (!test(Byte(a), 1)) break;
            arg = read(0x181d39, frame + 8);
            temp = stack + 40;
            push(0x181d40, temp);
            a = stack + 316;
            push(0x181d48, a);
            push(0x181d49, datum);
            push(0x181d4a, arg);
            temp = surface;
            store(0x181d4d, stack + 0x594a, 0, 2);
            call(0x181d57, 0x181d5c);
            arg = read(0x181d5c, frame + 12);
            temp = stack + 12;
            push(0x181d63, temp);
            a = stack + 316;
            push(0x181d6b, a);
            push(0x181d6c, position);
            push(0x181d6d, surface);
            push(0x181d6e, datum);
            push(0x181d6f, arg);
            arg = stack + 64;
            call(0x181d74, 0x181d79);
            flags.minus(half(0x181d79, stack + 0x593a), 0, 2);
            datum = a;
            if (greater()) store(0x181d86, stack + 11, 1, 1);
        } while (!equal(datum, none));
        low(0, byte(0x181d94, stack + 11));
    }
    position = pop(0x181d98);
    datum = pop(0x181d99);
    stack = frame;
    frame = pop(0x181d9c);
    finish(0x181d9d, 28);
}
} // namespace halo2::native_frame_decals

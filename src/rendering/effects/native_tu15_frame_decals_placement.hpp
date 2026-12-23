#pragma once

#include "rendering/effects/native_tu15_frame_decals_boundary.hpp"

namespace halo2::native_frame_decals {

// 181DA0. Count nearby matching requests in the 24-entry history before
// reserving a free/expired entry or replacing the oldest eligible entry.
// The two insertion paths publish their fields in different orders.
template<class State> bool Frame<State>::history() {
    auto &[slot, row, identity, definition, stack, output, clock, index] = gp;
    auto &x = s.xmm;
    slot = read(0x181eda, 0x51df54);
    equal(slot, index);
    x[1] = scalar(0x181ee1, definition + 24);
    store(0x181ee6, stack + 20, bits(x[1]));
    if (!flags.zf && !equal(byte(0x181eee, slot), 0, 1)) {
        x[0] = convert(x[0], read(0x181ef3, slot + 8));
        x[0] = mul(x[0], scalar(0x181ef8, slot + 4));
    } else x[0] = x[7];
    different(x[1], x[7]);
    store(0x181f09, stack + 16, bits(x[0]));
    store(0x181f0f, stack + 140, index);
    if (!flags.pf) {
        x[1] = scalar(0x181f18, 0x46a0d0);
        store(0x181f20, stack + 20, bits(x[1]));
    }
    clock = read(0x181f26, 0x4f721c);
    row = clock + 0x3830;
    do {
        identity = read(0x181f32, row - 36);
        if (test(identity)) {
            x[2] = scalar(0x181f3d, row);
            if ((!different(x[2], x[7]) || above(x[2], x[0])) &&
                equal(identity, read(0x181f53, stack + 116))) {
                x[2] = scalar(0x181f5d, row - 20);
                if (above(x[2], x[7])) {
                    x[0] = scalar(0x181f67, definition + 20);
                    x[3] = scalar(0x181f6c, row - 24);
                    x[0] = mul(x[0], x[1]);
                    x[1] = scalar(0x181f75, row - 32);
                    x[1] = sub(x[1], x[6]);
                    x[7] = mul(x[1], x[1]);
                    x[0] = add(x[0], x[2]);
                    x[2] = scalar(0x181f89, row - 28);
                    x[3] = sub(x[3], x[4]);
                    x[1] = mul(x[3], x[3]);
                    x[7] = add(x[7], x[1]);
                    x[2] = sub(x[2], x[5]);
                    x[1] = mul(x[2], x[2]);
                    x[7] = add(x[7], x[1]);
                    x[1] = mul(x[0], x[0]);
                    flags.scalar_compare(x[1], x[7], false);
                    if (!flags.cf) {
                        slot = read(0x181fb8, stack + 140);
                        identity = half(0x181fbf, definition + 6);
                        slot = flags.increment(slot, 4, false);
                        flags.minus(slot, identity, 4);
                        store(0x181fc6, stack + 140, slot);
                        if (!less()) return false;
                    }
                    x[7] = _mm_setzero_ps();
                    x[0] = scalar(0x181fd6, stack + 16);
                    x[1] = scalar(0x181fdc, stack + 20);
                }
            }
        }
        index = flags.increment(index, 4, false);
        row = flags.plus(row, 44, 4);
        flags.minus(index, 24, 4);
    } while (less());
    slot = flags.logic(none, 4);
    index = flags.logic(0, 4);
    identity = flags.logic(0, 4);
    row = clock + 0x3834;
    do {
        equal(read(0x181ffc, row - 40), 0);
        clock = read(0x182000, 0x51df54);
        if (!flags.zf) x[2] = scalar(0x18200c, row - 4);
        if (flags.zf || (above(x[2], x[7]) && above(x[0], x[2]))) {
            slot = read(0x1820e4, stack + 116);
            store(0x1820e8, row - 40, slot);
            slot = read(0x1820eb, stack + 36);
            identity = row - 36;
            store(0x1820f2, identity, slot);
            slot = read(0x1820f4, stack + 40);
            store(0x1820f8, identity + 4, slot);
            slot = read(0x1820fb, stack + 44);
            store(0x1820ff, identity + 8, slot);
            x[0] = scalar(0x182102, definition + 20);
            slot = read(0x182107, 0x51df80);
            identity = row - 20;
            store(0x18210f, identity, slot);
            slot = read(0x182111, 0x51df84);
            store(0x182116, identity + 4, slot);
            slot = read(0x182119, 0x51df88);
            store(0x18211e, identity + 8, slot);
            identity = read(0x182121, 0x47a2ac);
            x[0] = mul(x[0], x[1]);
            store(0x18212b, row - 24, bits(x[0]));
            store(0x182130, row - 8, identity);
            store(0x182133, row - 4, bits(x[7]));
            slot = read(0x182138, 0x4922c0);
            store(0x18213d, row, slot);
            x[0] = scalar(0x18213f, definition + 56);
            if (different(x[0], x[7])) {
                if (test(clock) && !equal(byte(0x182151, clock), 0, 1)) {
                    x[0] = convert(x[0], read(0x182156, clock + 8));
                    x[0] = mul(x[0], scalar(0x18215b, clock + 4));
                    x[1] = scalar(0x182160, definition + 56);
                    x[1] = add(x[1], x[0]);
                    store(0x182169, row - 4, bits(x[1]));
                } else {
                    x[1] = scalar(0x182170, definition + 56);
                    x[0] = x[7];
                    x[1] = add(x[1], x[0]);
                    store(0x18217c, row - 4, bits(x[1]));
                }
            }
            return true;
        }
        clock = read(0x18201f, row);
        flags.minus(clock, index, 4);
        if (flags.cf || flags.zf || !test(index)) {
            slot = identity;
            index = clock;
        }
        identity = flags.increment(identity, 4, false);
        row = flags.plus(row, 44, 4);
        flags.minus(identity, 24, 4);
    } while (flags.cf);
    if (equal(slot, none)) return true;
    row = read(0x18203f, 0x4f721c);
    slot = flags.product(slot, 44);
    identity = read(0x182048, stack + 116);
    row += 0x380c + slot;
    store(0x182053, row, identity);
    identity = read(0x182055, stack + 36);
    slot = row + 4;
    store(0x18205c, slot, identity);
    identity = read(0x18205e, stack + 40);
    store(0x182062, slot + 4, identity);
    identity = read(0x182065, stack + 44);
    store(0x182069, slot + 8, identity);
    x[0] = scalar(0x18206c, definition + 20);
    identity = read(0x182071, 0x51df80);
    slot = row + 20;
    store(0x18207a, slot, identity);
    identity = read(0x18207c, 0x51df84);
    store(0x182082, slot + 4, identity);
    identity = read(0x182085, 0x51df88);
    store(0x18208b, slot + 8, identity);
    slot = read(0x18208e, 0x47a2ac);
    x[0] = mul(x[0], x[1]);
    store(0x182097, row + 32, slot);
    store(0x18209a, row + 16, bits(x[0]));
    store(0x18209f, row + 36, bits(x[7]));
    identity = read(0x1820a4, 0x4922c0);
    store(0x1820aa, row + 40, identity);
    x[0] = scalar(0x1820ad, definition + 56);
    if (different(x[0], x[7])) {
        slot = read(0x1820bf, 0x51df54);
        if (test(slot) && !equal(byte(0x1820cc, slot), 0, 1)) {
            x[0] = convert(x[0], read(0x1820d5, slot + 8));
            x[0] = mul(x[0], scalar(0x1820da, slot + 4));
        } else x[0] = x[7];
        x[1] = scalar(0x182186, definition + 56);
        x[1] = add(x[1], x[0]);
        store(0x18218f, row + 36, bits(x[1]));
    }
    return true;
}

// 18288C. Select the sequence/image and size, then resolve sprite bounds
// or ordinary bitmap aspect. Keep the original callback argument row for
// both required residency calls. The frame owner may remap it to MCC data.
template<class State> bool Frame<State>::texture() {
    auto &[a, count, parameters, definition, stack, output, row, seed] = gp;
    auto &x = s.xmm;
    auto &fp = s.fp;
    a = read(0x18288c, definition + 140);
    a = flags.shift(flags.logic(a & 0xffff, 4), 4, 4);
    a = read(0x18289a, a + count + 8);
    store(0x18289e, output + 260, a);
    count = read(0x1828a4, a + 60);
    row = flags.logic(0, 4);
    flags.minus(count, row, 4);
    if (greater()) {
        s.set(1, half(0x1828ad, stack + 136), 2, 0);
        if (!equal(Half(count), none, 2)) {
            store(0x1828bb, output + 252, Half(count), 2);
        } else {
            if (equal(byte(0x1828c4, parameters), 0, 1)) {
                s.set(1, half(0x1828c9, a + 60), 2, 0);
                a = read(0x1828cd, seed + 4);
                a = flags.plus(flags.product(a, 0x19660d), 0x3c6ef35f, 4);
                s.set(1, flags.increment(Half(count), 2, true), 2, 0);
                store(0x1828dd, seed + 4, a);
                a = flags.right(a, 16, 4, false);
                count = extend(count);
                a = flags.product(a, count);
                a = extend(flags.right(a, 16, 4, false));
                store(0x1828ef, parameters + 24, a);
            }
            a = read(0x1828f2, parameters + 24);
            flags.minus(a, row, 4);
            if (less()) {
                a = flags.logic(0, 4);
                store(0x1828fb, output + 252, Half(a), 2);
            } else {
                count = read(0x182904, output + 260);
                count = read(0x18290a, count + 60);
                count = flags.increment(count, 4, true);
                flags.minus(a, count, 4);
                if (greater()) a = count;
                store(0x182914, output + 252, Half(a), 2);
            }
        }
    } else store(0x18291d, output + 252, Half(row), 2);
    x[1] = scalar(0x182924, stack + 128);
    x[4] = _mm_setzero_ps();
    x[5] = scalar(0x182930, 0x46a0d0);
    different(x[1], x[4]);
    store(0x18293f, output + 254, Half(row), 2);
    if (!flags.pf) x[1] = x[5];
    if (equal(byte(0x18294b, parameters), 0, 1)) {
        a = read(0x182950, seed + 4);
        a = flags.plus(flags.product(a, 0x19660d), 0x3c6ef35f, 4);
        store(0x18295e, seed + 4, a);
        a = flags.right(a, 16, 4, false);
        test(a);
        store(0x182966, stack + 136, a);
        fp.push(physics_step_detail::si(read(0x18296d, stack + 136)));
        if (less()) fp.st(0) = physics_step_detail::add(fp.st(0), real(0x182976, 0x46a0c8));
        fp.st(0) = physics_step_detail::mul(fp.st(0), real(0x18297c, 0x46a160));
        spill(0x182982, parameters + 4);
    }
    x[0] = scalar(0x182985, definition + 20);
    x[0] = sub(x[0], scalar(0x18298a, definition + 16));
    x[0] = mul(x[0], scalar(0x18298f, parameters + 4));
    x[0] = add(x[0], scalar(0x182994, definition + 16));
    parameters = read(0x182999, output + 260);
    x[0] = mul(x[0], x[1]);
    store(0x1829a3, output + 164, bits(x[0]));
    equal(half(0x1829ab, parameters), 3, 2);
    store(0x1829af, stack + 136, bits(x[0]));
    bool sprite = false;
    if (flags.zf) {
        count = read(0x1829ba, stack + 136);
        parameters = flags.logic(0, 4);
        s.set(2, half(0x1829c3, output + 252), 2, 0);
        a = output + 220;
        push(0x1829d0, a);
        push(0x1829d1, count);
        push(0x1829d2, 0);
        a = output + 236;
        seed = definition;
        push(0x1829dc, parameters);
        call(0x1829dd, 0x1829e2);
        sprite = test(Byte(a), 1);
    }
    if (sprite) {
        a = signed_half(0x1829e6, output + 252);
        count = read(0x1829ed, output + 260);
        a = flags.product(a, 60);
        parameters = read(0x1829f6, count + 64);
        count = signed_half(0x1829f9, output + 254);
        a = flags.plus(a, parameters, 4);
        store(0x182a02, output + 264, a);
        parameters = read(0x182a08, a + 56);
        count = flags.shift(count, 5, 4);
        a = count + parameters;
        store(0x182a11, output + 268, a);
        s.set(0, half(0x182a17, a), 2, 0);
        store(0x182a1a, output + 256, Half(a), 2);
    } else {
        test(byte(0x182a26, definition + 1) & 1, 1);
        x[0] = x[5];
        if (!flags.zf) {
            a = signed_half(0x182a2f, output + 256);
            count = read(0x182a36, output + 260);
            a = flags.product(a, 116);
            a = flags.plus(a, read(0x182a3f, count + 72), 4);
            parameters = signed_half(0x182a42, a + 6);
            a = signed_half(0x182a46, a + 4);
            x[0] = convert(x[0], parameters);
            x[1] = convert(x[1], a);
            x[0] = div(x[0], x[1]);
        }
        count = read(0x182a56, output + 164);
        x[1] = x[4];
        x[1] = sub(x[1], scalar(0x182a5f, output + 164));
        store(0x182a67, output + 220, bits(x[1]));
        x[1] = scalar(0x182a6f, output + 164);
        x[1] = mul(x[1], x[0]);
        x[2] = sub(x[4], x[1]);
        x[1] = scalar(0x182a82, output + 164);
        x[1] = mul(x[1], x[0]);
        store(0x182a8e, output + 228, bits(x[2]));
        store(0x182a96, output + 224, count);
        store(0x182a9c, output + 232, bits(x[1]));
        store(0x182aa4, output + 244, bits(x[4]));
        store(0x182aac, output + 236, bits(x[4]));
        store(0x182ab4, output + 248, bits(x[5]));
        store(0x182abc, output + 240, bits(x[5]));
    }
    low(0, byte(0x182ac4, stack + 132));
    if (test(Byte(a), 1)) return true;
    row = signed_half(0x182acf, output + 256);
    parameters = read(0x182ad6, output + 260);
    row = flags.product(row, 116);
    seed = read(0x182adf, parameters + 72);
    a = read(0x182ae2, seed + row + 112);
    count = read(0x182ae6, 0x4f2d58);
    row = flags.plus(row, seed, 4);
    flags.minus(a, count, 4);
    if (greater()) {
        a = read(0x182af2, row + 80);
        if (test(a)) return true;
    }
    a = read(0x182af9, row + 80);
    parameters = 2;
    x[1] = x[4];
    call(0x182b17, 0x182b1c);
    if (test(a)) return true;
    x[1] = _mm_setzero_ps();
    push(0x182b23, 2);
    push(0x182b25, row);
    call(0x182b26, 0x182b2b);
    return test(a);
}

template<class State> void Frame<State>::placement(Trig cosine, Trig sine) {
    auto &[position, transform, field, definition, stack, output, temp, index] = gp;
    auto &x = s.xmm;
    stack = flags.minus(stack, 96, 4);
    position = read(0x181da3, stack + 100);
    field = read(0x181da7, 0x4f0414);
    position = flags.shift(flags.logic(position & 0xffff, 4), 4, 4);
    push(0x181db5, definition);
    definition = read(0x181db6, field + position + 8);
    position = read(0x181dba, stack + 108);
    position = flags.plus(position, 8, 4);
    push(0x181dc1, output);
    output = read(0x181dc2, stack + 136);
    push(0x181dc9, temp);
    field = position;
    temp = read(0x181dcc, field);
    store(0x181dce, stack + 32, temp);
    temp = read(0x181dd2, field + 4);
    field = read(0x181dd5, field + 8);
    push(0x181dd8, index);
    index = flags.logic(0, 4);
    equal(transform, index);
    store(0x181ddd, stack + 32, position);
    store(0x181de1, stack + 40, temp);
    store(0x181de5, stack + 44, field);
    store(0x181de9, stack + 144, 1, 1);
    if (!flags.zf) {
        x[3] = scalar(0x181df7, transform);
        flags.scalar_compare(x[3], scalar(0x181dfb, 0x46a0d0), true);
        x[0] = scalar(0x181e02, position);
        x[1] = scalar(0x181e06, position + 4);
        x[2] = scalar(0x181e0b, position + 8);
        if (capture_comparison()) {
            x[0] = mul(x[0], x[3]);
            x[1] = mul(x[1], x[3]);
            x[2] = mul(x[2], x[3]);
        }
        x[6] = scalar(0x181e22, transform + 28);
        x[3] = scalar(0x181e27, transform + 16);
        x[5] = scalar(0x181e2c, transform + 32);
        x[4] = scalar(0x181e31, transform + 36);
        x[3] = mul(x[3], x[1]);
        x[6] = mul(x[6], x[2]);
        x[6] = add(x[6], x[3]);
        x[3] = scalar(0x181e42, transform + 4);
        x[3] = mul(x[3], x[0]);
        x[6] = add(x[6], x[3]);
        x[3] = scalar(0x181e4f, transform + 20);
        x[6] = add(x[6], scalar(0x181e54, transform + 40));
        x[5] = mul(x[5], x[2]);
        x[4] = mul(x[4], x[2]);
        x[2] = scalar(0x181e61, transform + 24);
        x[3] = mul(x[3], x[1]);
        x[5] = add(x[5], x[3]);
        x[3] = scalar(0x181e6e, transform + 8);
        x[2] = mul(x[2], x[1]);
        x[1] = scalar(0x181e77, transform + 12);
        x[4] = add(x[4], x[2]);
        x[3] = mul(x[3], x[0]);
        x[1] = mul(x[1], x[0]);
        x[5] = add(x[5], x[3]);
        x[5] = add(x[5], scalar(0x181e8c, transform + 44));
        x[4] = add(x[4], x[1]);
        x[4] = add(x[4], scalar(0x181e95, transform + 48));
        store(0x181e9a, stack + 36, bits(x[6]));
        store(0x181ea0, stack + 40, bits(x[5]));
        store(0x181ea6, stack + 44, bits(x[4]));
    } else {
        x[4] = scalar(0x181eae, stack + 44);
        x[5] = scalar(0x181eb4, stack + 40);
        x[6] = scalar(0x181eba, stack + 36);
    }
    flags.minus(half(0x181ec0, definition + 6), Half(index), 2);
    x[7] = _mm_setzero_ps();
    bool allowed = true;
    if (!flags.cf && !flags.zf && equal(read(0x181ecd, stack + 140), index))
        allowed = history();
    if (allowed) {
        orientation(cosine, sine);
        write_basis();
        allowed = texture();
    }
    if (!allowed) {
        index = pop(0x182b2f);
        temp = pop(0x182b30);
        output = pop(0x182b31);
        low(0, flags.logic(0, 1));
        definition = pop(0x182b34);
        stack = flags.plus(stack, 96, 4);
        return finish(0x182b38, 36);
    }
    push(0x182b3b, output);
    position = output + 220;
    push(0x182b42, position);
    definition = output + 168;
    call(0x182b49, 0x182b4e);
    x[0] = scalar(0x182b4e, output + 196);
    low(0, byte(0x182b56, stack + 144));
    store(0x182b5d, output + 144, bits(x[0]));
    store(0x182b65, output + 140, bits(x[0]));
    x[0] = scalar(0x182b6d, output + 200);
    index = pop(0x182b75);
    store(0x182b76, output + 152, bits(x[0]));
    store(0x182b7e, output + 148, bits(x[0]));
    x[0] = scalar(0x182b86, output + 204);
    temp = pop(0x182b8e);
    store(0x182b8f, output + 160, bits(x[0]));
    store(0x182b97, output + 156, bits(x[0]));
    output = pop(0x182b9f);
    definition = pop(0x182ba0);
    stack = flags.plus(stack, 96, 4);
    finish(0x182ba4, 36);
}
} // namespace halo2::native_frame_decals

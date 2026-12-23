#pragma once

#include "rendering/effects/native_tu15_frame_decals_boundary.hpp"

namespace halo2::native_frame_decals {

// 183C10. One allocation contains all 64-byte quad pages. An allocation
// that fails to get a record or a writable range is released immediately.
// Do not conflate the unsigned handle sentinel with a null mapped address.
template<class State> void Frame<State>::publish_geometry() {
    auto &[a, arg, temp, record, stack, transform, basis, definition] = gp;
    auto &x = s.xmm;
    a = 0x4040;
    call(0x183c15, 0x183c1a);
    a = read(0x183c1a, stack + 0x4054);
    push(0x183c21, record);
    s.set(3, half(0x183c22, a + 0x5802), 2, 0);
    test(Half(record), 2);
    push(0x183c2c, transform);
    transform = read(0x183c2d, stack + 0x404c);
    push(0x183c34, basis);
    basis = arg;
    const auto failed = [&](Word site) {
        basis = pop(site);
        transform = pop(site + 1);
        a = flags.logic(none, 4);
        record = pop(site + 5);
        stack = flags.plus(stack, 0x4040, 4);
        finish(site + 12, 24);
    };
    if (!greater()) return failed(0x18467c);
    flags.minus(half(0x183c3d, a + 0x5000), 0, 2);
    if (!greater()) return failed(0x18467c);
    arg = read(0x183c4b, stack + 0x4058);
    if (equal(half(0x183c52, arg + 32), none, 2)) return failed(0x18467c);

    temp = read(0x183c5d, stack + 0x4054);
    x[0] = _mm_setzero_ps();
    arg = read(0x183c67, 0x4f0414);
    x[1] = scalar(0x183c6d, basis + 144);
    x[1] = sub(x[1], scalar(0x183c75, basis + 140));
    temp = flags.shift(flags.logic(temp & 0xffff, 4), 4, 4);
    push(0x183c86, definition);
    definition = read(0x183c87, temp + arg + 8);
    store(0x183c8b, stack + 36, 0);
    store(0x183c91, stack + 40, 0);
    store(0x183c97, stack + 44, 0);
    x[0] = scalar(0x183c9d, 0x46a0cc);
    flags.scalar_compare(x[0], x[1], false);
    store(0x183ca8, stack + 72, definition);
    store(0x183cac, stack + 20, 0);
    if (!flags.cf) {
        x[1] = scalar(0x183cba, basis + 152);
        x[1] = sub(x[1], scalar(0x183cc2, basis + 148));
        flags.scalar_compare(x[0], x[1], false);
    }
    if (!flags.cf) {
        x[1] = scalar(0x183cd3, basis + 160);
        x[1] = sub(x[1], scalar(0x183cdb, basis + 156));
        flags.scalar_compare(x[0], x[1], false);
    }
    if (!flags.cf) {
        for (Word i = 0; i < 3; ++i) {
            const Word site = 0x183cec + 22 * i;
            x[0] = scalar(site, basis + 144 + 8 * i);
            x[0] = add(x[0], scalar(site + 8, basis + 140 + 8 * i));
            if (i == 2) a = stack + 36;
            store(i == 2 ? 0x183d2c : site + 16, stack + 36 + i * 4, bits(x[0]));
        }
        call(0x183d32, 0x183d37);
        x[0] = scalar(0x183d37, 0x46a4d4);
        x[1] = scalar(0x183d3f, stack + 36);
        a = read(0x183d45, stack + 0x4064);
        x[1] = mul(x[1], x[0]);
        store(0x183d50, stack + 36, bits(x[1]));
        x[1] = scalar(0x183d56, stack + 40);
        x[1] = mul(x[1], x[0]);
        store(0x183d60, stack + 40, bits(x[1]));
        x[1] = scalar(0x183d66, stack + 44);
        x[1] = mul(x[1], x[0]);
        store(0x183d70, stack + 44, bits(x[1]));
    }

    test(Half(record), 2);
    if (greater()) {
        arg = a + 0x5002;
        record = Half(record);
        do {
            a = signed_half(0x183d84, arg);
            a = flags.increment(a, 4, true);
            temp = physics_step_detail::si(a) < 0 ? none : 0;
            a = flags.minus(a, temp, 4);
            temp = read(0x183d8b, stack + 20);
            a = flags.right(a, 1, 4, true);
            temp = flags.plus(temp, a, 4);
            arg = flags.plus(arg, 2, 4);
            record = flags.increment(record, 4, true);
            store(0x183d97, stack + 20, temp);
        } while (!flags.zf);
    }
    a = signed_half(0x183d9d, stack + 20);
    temp = read(0x183da2, 0x515f28);
    push(0x183da8, 1);
    a = flags.shift(a, 6, 4);
    push(0x183dad, a);
    push(0x183dae, temp);
    call(0x183daf, 0x183db4);
    record = a;
    equal(record, none);
    store(0x183db9, stack + 32, record);
    if (!flags.zf) {
        a = read(0x183dc3, stack + 0x4060);
        temp = read(0x183dca, stack + 0x405c);
        push(0x183dd1, a);
        arg = flags.logic(0, 4);
        s.set(1, half(0x183dd4, definition + 4), 2, 0);
        a = flags.logic(0, 4);
        s.set(0, half(0x183dda, temp + 32), 2, 0);
        push(0x183dde, arg);
        arg = record;
        push(0x183de1, a);
        a = none;
        call(0x183de7, 0x183dec);
        equal(a, none);
        store(0x183def, stack + 76, a);
        if (!flags.zf) {
            arg = read(0x183df9, 0x4f7220);
            temp = read(0x183dff, arg + 68);
            record = a;
            a = read(0x183e04, stack + 32);
            record = flags.plus(flags.shift(flags.logic(record & 0xffff, 4), 6, 4), temp, 4);
            store(0x183e13, stack + 68, record);
            call(0x183e17, 0x183e1c);
            test(a);
            store(0x183e1e, stack + 28, a);
            if (!flags.zf) {
                prepare_vertices();
                write_record();
                write_pages();
                a = read(0x184622, stack + 72);
                low(1, byte(0x184626, a));
                temp = read(0x184628, stack + 0x4068);
                low(1, flags.logic(arg & 1, 1));
                store(0x184632, temp, Byte(arg), 1);
                basis = read(0x184634, a + 12);
                a = read(0x184637, stack + 76);
                arg = read(0x18463b, stack + 48);
                temp = read(0x18463f, stack + 0x405c);
                push(0x184646, a);
                push(0x184647, arg);
                push(0x184648, temp);
                call(0x184649, 0x18464e);
                definition = pop(0x18464e);
                a = basis;
                basis = pop(0x184651);
                transform = pop(0x184652);
                record = pop(0x184653);
                stack = flags.plus(stack, 0x4040, 4);
                return finish(0x18465a, 24);
            }
            record = read(0x18465d, stack + 32);
        }
        definition = read(0x184661, 0x515f28);
        call(0x184667, 0x18466c);
    }
    definition = pop(0x18466c);
    failed(0x18466d);
}

// 183E28. Compute lit coordinates, pack them with the actual source
// service, and stage positions with their maximum squared displacement.
// Deliberately repeat unclamped loads as TU1.5 does on both comparisons.
template<class State> void Frame<State>::prepare_vertices() {
    auto &[a, arg, temp, offset, stack, transform, basis, source] = gp;
    auto &x = s.xmm;
    s.set(0, half(0x183e28, source + 4), 2, 0);
    test(Half(a), 2);
    x[5] = _mm_setzero_ps();
    x[7] = scalar(0x183e32, 0x46a0d0);
    store(0x183e3a, stack + 48, bits(x[5]));
    store(0x183e40, stack + 24, bits(x[7]));
    if (flags.zf || equal(Half(a), 1, 2)) {
        temp = read(0x183e4e, stack + 0x405c);
        push(0x183e55, temp);
        a = stack + 60;
        call(0x183e5a, 0x183e5f);
        test(Byte(a), 1);
        x[7] = scalar(0x183e61, 0x46a0d0);
        x[5] = _mm_setzero_ps();
        if (!flags.zf) {
            x[0] = scalar(0x183e6e, stack + 60);
            x[0] = mul(x[0], scalar(0x183e74, 0x46a1c8));
            x[1] = scalar(0x183e7c, stack + 64);
            x[1] = mul(x[1], scalar(0x183e82, 0x46a1cc));
            x[0] = add(x[0], x[1]);
            x[1] = scalar(0x183e8e, stack + 56);
            x[1] = mul(x[1], scalar(0x183e94, 0x46a1c4));
            x[0] = add(x[0], x[1]);
            store(0x183ea0, stack + 24, bits(x[0]));
        }
    }
    a = read(0x183ea6, stack + 0x4064);
    flags.minus(half(0x183ead, a + 0x5000), 0, 2);
    store(0x183eb5, stack + 16, 0);
    if (!greater()) return;
    x[0] = scalar(0x183ec3, stack + 24);
    store(0x183ec9, stack + 64, bits(x[0]));
    const auto coordinate = [&](Word site, Word minimum, Word input) {
        x[0] = scalar(site, basis + minimum + 4);
        x[0] = sub(x[0], scalar(site + 8, basis + minimum));
        x[0] = mul(x[0], scalar(site + 16, source + input));
        x[0] = add(x[0], scalar(site + 21, basis + minimum));
    };
    do {
        offset = signed_half(0x183ed0, stack + 16);
        temp = read(0x183ed5, stack + 0x4064);
        x[0] = scalar(0x183edc, basis + 240);
        x[0] = sub(x[0], scalar(0x183ee4, basis + 236));
        arg = offset * 5;
        x[0] = mul(x[0], scalar(0x183eef, temp + 12 + arg * 4));
        x[0] = add(x[0], scalar(0x183ef5, basis + 236));
        above(x[5], x[0]);
        source = temp + arg * 4;
        if (!flags.cf && !flags.zf) store(0x183f05, stack + 56, bits(x[5]));
        else {
            coordinate(0x183f0d, 236, 12);
            if (above(x[0], x[7])) store(0x183f2f, stack + 56, bits(x[7]));
            else {
                coordinate(0x183f37, 236, 12);
                store(0x183f54, stack + 56, bits(x[0]));
            }
        }
        coordinate(0x183f5a, 244, 16);
        if (above(x[5], x[0])) store(0x183f7c, stack + 60, bits(x[5]));
        else {
            coordinate(0x183f84, 244, 16);
            if (above(x[0], x[7])) store(0x183fa6, stack + 60, bits(x[7]));
            else {
                coordinate(0x183fae, 244, 16);
                store(0x183fcb, stack + 60, bits(x[0]));
            }
        }
        temp = stack + 56;
        offset = flags.shift(offset, 4, 4);
        call(0x183fd8, 0x183fdd);
        x[1] = scalar(0x183fdd, source + 4);
        x[1] = add(x[1], scalar(0x183fe2, stack + 40));
        x[0] = scalar(0x183fe8, source);
        x[0] = add(x[0], scalar(0x183fec, stack + 36));
        x[2] = scalar(0x183ff2, source + 8);
        x[2] = add(x[2], scalar(0x183ff7, stack + 44));
        store(0x183ffd, stack + 92 + offset, a);
        a = read(0x184001, stack + 0x405c);
        store(0x184008, stack + 84 + offset, bits(x[1]));
        x[1] = sub(x[1], scalar(0x18400e, a + 12));
        store(0x184013, stack + 88 + offset, bits(x[2]));
        x[2] = sub(x[2], scalar(0x184019, a + 16));
        x[3] = x[1];
        store(0x184021, stack + 80 + offset, bits(x[0]));
        x[0] = sub(x[0], scalar(0x184027, a + 8));
        a = read(0x18402c, stack + 16);
        test(Half(a), 2);
        x[3] = mul(x[3], x[1]);
        x[2] = mul(x[2], x[2]);
        x[2] = add(x[2], x[3]);
        x[1] = mul(x[0], x[0]);
        x[2] = add(x[2], x[1]);
        if (flags.zf || above(x[2], scalar(0x18404c, stack + 48)))
            store(0x184053, stack + 48, bits(x[2]));
        arg = read(0x184059, stack + 0x4064);
        a = flags.increment(a, 4, false);
        flags.minus(Half(a), half(0x184061, arg + 0x5000), 2);
        store(0x184068, stack + 16, a);
    } while (less());
    offset = read(0x184072, stack + 68);
    source = read(0x184076, stack + 72);
}

// 18407A. Lifetime, fade and color consume separate advances of the
// TU1.5 random stream, unless the supplied placement already contains them.
template<class State> void Frame<State>::write_record() {
    auto &[a, seed, parameters, record, stack, transform, basis, definition] = gp;
    auto &x = s.xmm;
    parameters = read(0x18407a, stack + 0x405c);
    parameters = flags.plus(parameters, 8, 4);
    seed = read(0x184084, parameters);
    a = record + 12;
    store(0x184089, a, seed);
    seed = read(0x18408b, parameters + 4);
    store(0x18408e, a + 4, seed);
    parameters = read(0x184091, parameters + 8);
    store(0x184094, a + 8, parameters);
    a = read(0x184097, 0x51df54);
    seed = read(0x18409c, a + 8);
    store(0x18409f, record + 24, seed);
    low(2, byte(0x1840a2, basis + 256));
    seed = read(0x1840a8, 0x4f3cd8);
    store(0x1840ae, record + 41, Byte(parameters), 1);
    parameters = read(0x1840b1, stack + 0x4068);
    const auto random = [&](Word site, Word offset) {
        a = read(site, seed + 4);
        a = flags.plus(flags.product(a, 0x19660d), 0x3c6ef35f, 4);
        store(site + 14, seed + 4, a);
        a = flags.right(a, 16, 4, false);
        test(a);
        store(site + 22, stack + 52, a);
        s.fp.push(physics_step_detail::si(read(site + 26, stack + 52)));
        if (less()) s.fp.st(0) = physics_step_detail::add(s.fp.st(0), real(site + 32, 0x46a0c8));
        s.fp.st(0) = physics_step_detail::mul(s.fp.st(0), real(site + 38, 0x46a160));
        spill(site + 44, parameters + offset);
    };
    if (equal(byte(0x1840b8, parameters), 0, 1)) {
        random(0x1840bd, 12);
        random(0x1840ec, 16);
    }
    x[0] = scalar(0x18411b, definition + 56);
    x[0] = sub(x[0], scalar(0x184120, definition + 52));
    x[0] = mul(x[0], scalar(0x184125, parameters + 12));
    x[0] = add(x[0], scalar(0x18412a, definition + 52));
    s.set(0, half(0x18412f, stack + 20), 2, 0);
    store(0x184134, record + 28, bits(x[0]));
    x[0] = scalar(0x184139, definition + 64);
    x[0] = sub(x[0], scalar(0x18413e, definition + 60));
    x[0] = mul(x[0], scalar(0x184143, parameters + 16));
    x[0] = add(x[0], scalar(0x184148, definition + 60));
    store(0x18414d, record + 42, Half(a), 2);
    a = read(0x184151, stack + 0x4058);
    store(0x184158, record + 32, bits(x[0]));
    store(0x18415d, record + 44, a);
    if (equal(byte(0x184160, parameters), 0, 1)) random(0x184165, 8);
    x[5] = scalar(0x184194, parameters + 8);
    a = flags.logic(0, 4);
    low(0, byte(0x18419b, definition));
    basis = definition + 40;
    seed = definition + 28;
    definition = stack + 56;
    a = flags.logic(flags.right(a, 1, 4, false) & 3, 4);
    call(0x1841ac, 0x1841b1);
    seed = definition;
    push(0x1841b3, seed);
    call(0x1841b4, 0x1841b9);
    parameters = read(0x1841b9, stack + 0x4068);
    store(0x1841c0, record + 36, a);
    a = flags.logic(0, 4);
    stack = flags.plus(stack, 4, 4);
    store(0x1841c8, record + 39, 0xff, 1);
}
// Transform each vertex in place, preserving the precise source access
// order. Vertex zero rereads the output pointer. TU1.5 reloads the scale
// per lane, so aliases between the page and transform remain observable.
template<class State> void Frame<State>::transform_page() {
    auto &[a, cursor, base, record, stack, matrix, third, count] = gp;
    auto &x = s.xmm;
    constexpr Word scales[]{0x1842ca, 0x18438e, 0x18444e, 0x18450e};
    constexpr Word matrices[]{0x184309, 0x1843c9, 0x184489, 0x18454a};
    for (Word i = 0; i < 4; ++i) {
        x[3] = scalar(scales[i], matrix);
        if (!i) base = read(0x1842cf, stack + 28);
        const Word position = i == 0 ? base : i == 2 ? third : cursor - 24 + 16 * i;
        const Word site = matrices[i];
        x[0] = scalar(site - (i == 3 ? 55 : 54), position);
        x[1] = scalar(site - (i == 1 ? 49 : 50), cursor - 20 + 16 * i);
        x[2] = scalar(site - (i == 1 ? 44 : 45), cursor - 16 + 16 * i);
        if (different(x[3], x[7])) {
            x[3] = mul(x[3], x[0]);
            x[0] = x[3];
            x[3] = scalar(site - 24, matrix);
            x[3] = mul(x[3], x[1]);
            x[1] = x[3];
            x[3] = scalar(site - 12, matrix);
            x[3] = mul(x[3], x[2]);
            x[2] = x[3];
        }
        x[3] = scalar(site, matrix + 28);
        x[3] = mul(x[3], x[2]);
        x[4] = x[1];
        x[4] = mul(x[4], scalar(site + 12, matrix + 16));
        x[3] = add(x[3], x[4]);
        x[4] = scalar(site + 21, matrix + 4);
        x[4] = mul(x[4], x[0]);
        x[3] = add(x[3], x[4]);
        x[3] = add(x[3], scalar(site + 34, matrix + 40));
        store(site + 39, position, bits(x[3]));
        const Word second = site + (i & 1 ? 44 : 43);
        x[3] = scalar(second, matrix + 8);
        x[4] = scalar(second + 5, matrix + 32);
        x[3] = mul(x[3], x[0]);
        x[4] = mul(x[4], x[2]);
        x[3] = add(x[3], x[4]);
        x[4] = scalar(second + 22, matrix + 20);
        x[4] = mul(x[4], x[1]);
        x[3] = add(x[3], x[4]);
        x[3] = add(x[3], scalar(second + 35, matrix + 44));
        store(second + 40, cursor - 20 + i * 16, bits(x[3]));
        x[3] = scalar(second + 45, matrix + 12);
        x[3] = mul(x[3], x[0]);
        x[0] = scalar(second + 54, matrix + 36);
        x[0] = mul(x[0], x[2]);
        x[3] = add(x[3], x[0]);
        x[0] = scalar(second + 67, matrix + 24);
        x[0] = mul(x[0], x[1]);
        x[3] = add(x[3], x[0]);
        x[3] = add(x[3], scalar(second + 80, matrix + 48));
        store(second + 85, cursor - 16 + i * 16, bits(x[3]));
    }
}

// 1841CC. Emit a triangle fan two triangles at a time. Odd final
// triangles repeat the fan root in the fourth slot of the last page.
template<class State> void Frame<State>::write_pages() {
    auto &[a, cursor, index, data, stack, transform, dest, count] = gp;
    flags.minus(half(0x1841cc, index + 0x5802), Half(a), 2);
    store(0x1841d3, stack + 16, a);
    store(0x1841d7, stack + 32, a);
    if (!greater()) return;
    do {
        cursor = extend(a);
        cursor = signed_half(0x1841e4, index + 0x5002 + cursor * 2);
        dest = extend(cursor);
        flags.minus(dest, 2, 4);
        store(0x1841f2, stack + 20, cursor);
        store(0x1841f6, stack + 24, 1);
        if (greater()) {
            a = signed_half(0x184204, stack + 16);
            cursor = read(0x184209, stack + 28);
            a = flags.shift(a, 4, 4);
            index = stack + 80 + a;
            store(0x184214, stack + 68, index);
            index = 1;
            cursor = flags.plus(cursor, 24, 4);
            do {
                a = read(0x184220, stack + 68);
                count = read(0x184224, a);
                dest = read(0x184226, stack + 28);
                store(0x18422a, dest, count);
                count = read(0x18422c, a + 4);
                store(0x18422f, dest + 4, count);
                count = read(0x184232, a + 8);
                a = read(0x184235, a + 12);
                store(0x184238, dest + 8, count);
                store(0x18423b, dest + 12, a);

                a = signed_half(0x18423e, stack + 16);
                a = flags.plus(a, index, 4);
                store(0x184245, stack + 52, a);
                a = flags.shift(a, 4, 4);
                count = stack + 80 + a;
                data = read(0x184250, count);
                dest = cursor - 8;
                store(0x184255, dest, data);
                data = read(0x184257, count + 4);
                store(0x18425a, dest + 4, data);
                data = read(0x18425d, count + 8);
                count = read(0x184260, count + 12);
                store(0x184263, dest + 8, data);
                store(0x184266, dest + 12, count);

                a = stack + 96 + a;
                data = read(0x18426d, a);
                dest = cursor + 8;
                count = dest;
                store(0x184274, count, data);
                data = read(0x184276, a + 4);
                store(0x184279, count + 4, data);
                data = read(0x18427c, a + 8);
                a = read(0x18427f, a + 12);
                store(0x184282, count + 8, data);
                store(0x184285, count + 12, a);

                count = signed_half(0x184288, stack + 20);
                index = flags.plus(index, 2, 4);
                flags.minus(index, count, 4);
                if (less()) {
                    a = read(0x18429b, stack + 52);
                    a = flags.plus(a, 2, 4);
                } else a = signed_half(0x184294, stack + 16);
                a = flags.shift(a, 4, 4);
                test(transform);
                a = stack + 80 + a;
                data = read(0x1842ab, a);
                index = cursor + 24;
                store(0x1842b0, index, data);
                data = read(0x1842b2, a + 4);
                store(0x1842b5, index + 4, data);
                data = read(0x1842b8, a + 8);
                a = read(0x1842bb, a + 12);
                store(0x1842be, index + 8, data);
                store(0x1842c1, index + 12, a);
                if (!flags.zf) transform_page();
                index = read(0x1845d0, stack + 28);
                a = read(0x1845d4, stack + 24);
                index = flags.plus(index, 64, 4);
                a = flags.plus(a, 2, 4);
                store(0x1845de, stack + 28, index);
                index = extend(a);
                store(0x1845e5, stack + 24, a);
                a = index + 1;
                cursor = flags.plus(cursor, 64, 4);
                flags.minus(a, count, 4);
            } while (less());
            a = read(0x1845f7, stack + 32);
            index = read(0x1845fb, stack + 0x4064);
            cursor = read(0x184602, stack + 20);
        }
        count = read(0x184606, stack + 16);
        count = flags.plus(count, cursor, 4);
        a = flags.increment(a, 4, false);
        flags.minus(Half(a), half(0x18460d, index + 0x5802), 2);
        store(0x184614, stack + 16, count);
        store(0x184618, stack + 32, a);
    } while (less());
}
} // namespace halo2::native_frame_decals

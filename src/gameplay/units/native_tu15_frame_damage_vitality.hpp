#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// DB200. Body damage, normalized reserve and recovery delay.
template<class State> void Delivery<State>::body_damage() {
    auto& [value, field, data, model, stack, body, row, result] = gp;
    reserve(12);
    value = read(0xdb203, result + 4);
    data = slot(0xdb206, 16);
    field = read(0xdb20a, objects);
    push(0xdb210, model);
    model = slot(0xdb211, 0x18);
    save(0xdb215, 12, value);
    push(0xdb219, body);
    value = index(data);
    push(0xdb221, row);
    row = value * 3;
    value = read(0xdb225, field + object_rows);
    field = slot(0xdb228, 0x24);
    row = flags.shift(row, 2, 4);
    body = read(0xdb22f, value + object_body + row);
    push(0xdb233, field);
    field = result;
    value = data;
    call(0xdb238);
    greater(x[0], real(0xdb23d, 0x46a0e8));
    spill(0xdb244, 12, x[0]);
    const auto instant = [&]() {
        if (flags.zf || !test(value)) return false;
        value = signed_short(half(0xdb2a0, value + 6));
        test(value);
        if (less()) return false;
        equal(value, read(0xdb2a8, model + 0xbc));
        if (!less()) return false;
        data = read(0xdb2b0, model + 0xc0);
        value = flags.product(value, 0x38);
        set_byte(1, byte(0xdb2b9, value + data + 4));
        test(Byte(field), 1);
        if (!flags.sf) return false;
        value = slot(0xdb2c1, 0x20);
        if (!test(byte(0xdb2c5, value + 4) & 2, 1)) return false;
        field = read(0xdb2cb, game_options);
        if (equal(read(0xdb2d1, field + 8), 1)) {
            set_byte(0, byte(0xdb2d7, body + 0xaa));
            if (!test(Byte(value), 1)) {
                data = read(0xdb2e1, objects);
                value = read(0xdb2e7, data + object_rows);
                field = read(0xdb2ea, value + object_body + row);
                if (!equal(read(0xdb2ee, field + 0x13c), none)) return false;
            }
        }
        return true;
    };
    if (above()) {
        data = model;
        set_byte(0, equal(half(0xdb252, data + 2), 1, 2));
        store(0xdb25a, sp + 16, Byte(value), 1);
        field = slot(0xdb25e, 16);
        value = slot(0xdb262, 0x1c);
        push(0xdb266, field);
        call(0xdb267);
        x[2] = _mm_setzero_ps();
        if (greater(x[0], x[2])) {
            x[1] = real(0xdb274, one);
            x[1] = _mm_div_ss(x[1], x[0]);
            spill(0xdb280, 16, x[1]);
        } else spill(0xdb288, 16, x[2]);
        model = slot(0xdb28e, 0x14);
        test(model);
        value = read(0xdb294, result);
        if (instant()) {
            value = slot(0xdb2f7, 0x24);
            set_byte(2, byte(0xdb2fb, value + 0x84));
            set_byte(2, flags.logic(data & 0x3f, 1));
            set_byte(2, flags.logic(Byte(data) | 0x40, 1));
            store(0xdb307, value + 0x84, Byte(data), 1);
            write(0xdb30d, body + 0xec, x[2]);
            set_bits(0xdb315, result + 0x30, 0x1c0);
        } else value = slot(0xdb31e, 0x24);
        field = slot(0xdb322, 0x10);
        data = slot(0xdb326, 0xc);
        push(0xdb32a, result);
        push(0xdb32b, field);
        push(0xdb32c, data);
        data = read(0xdb32d, result);
        value = plus(value, 8);
        push(0xdb332, value);
        value = slot(0xdb333, 0x2c);
        push(0xdb337, value);
        field = model;
        call(0xdb33a);
        x[1] = local(0xdb33f, 0x10);
        spill(0xdb345, 12, x[0]);
        x[1] = product(x[1], x[0]);
        x[0] = real(0xdb34f, body + 0xec);
        x[0] = _mm_sub_ss(x[0], x[1]);
        write(0xdb35b, body + 0xec, x[0]);
        equal(byte(0xdb363, model), 0, 1);
        bool floor = flags.sf;
        if (!floor) {
            field = flags.logic(0, 4);
            set_half(1, half(0xdb36a, body + 0x10a));
            field = flags.right(field, 14, 4, false);
            floor = test(field & 1, 1);
        }
        if (floor) {
            x[2] = real(0xdb379, zero);
            if (greater(x[2], x[0])) write(0xdb386, body + 0xec, x[2]);
        }
        data = read(0xdb38e, objects);
        value = read(0xdb394, data + object_rows);
        value = read(0xdb397, value + object_body + row);
        value = read(0xdb39b, value + 0xd4);
        if (!equal(value, none)) {
            push(0xdb3a6, 0x40);
            push(0xdb3a8, value);
            call(0xdb3a9);
        }
        write(0xdb3ae, result + 0x28, x[1]);
    }
    field = read(0xdb3b3, objects);
    data = read(0xdb3b9, field + object_rows);
    row = read(0xdb3bc, data + object_body + row);
    set_byte(1, byte(0xdb3c0, row + 0xaa));
    x[0] = real(0xdb3c6, row + 0xec);
    value = flags.shift(1, Byte(field), 4);
    spill(0xdb3d5, 0x14, x[0]);
    x[0] = real(0xdb3db, row + 0xe4);
    spill(0xdb3e3, 0x20, x[0]);
    if (test(value & 3, 1)) {
        row = signed_short(half(0xdb3ed, row + 0x138));
        field = row;
        value = 1;
        call(0xdb3fb);
        x[0] = product(x[0], local(0xdb400, 0x20));
        spill(0xdb406, 0x20, x[0]);
    }
    x[0] = product(x[0], local(0xdb40c, 0x14));
    x[1] = _mm_setzero_ps();
    greater(x[1], x[0]);
    if (!flags.cf) {
        row = slot(0xdb41a, 0x1c);
        push(0xdb41e, 0);
        push(0xdb420, 0);
        push(0xdb422, row);
        call(0xdb423);
        if (test(Byte(value), 1)) set_byte_bits(0xdb42c, body + 0x10b, 16);
        else {
            set_byte(1, byte(0xdb435, body + 0x10a));
            set_byte(1, flags.right(Byte(field), 2, 1, false));
            if (!test(field & 1, 1)) {
                data = read(0xdb443, result + 0x30);
                value = slot(0xdb446, 0x24);
                data = flags.right(data, 10, 4, false);
                data = flags.logic(data & 0xffffff01, 4);
                push(0xdb453, data);
                push(0xdb454, 1);
                value = plus(value, 8);
                push(0xdb459, value);
                push(0xdb45a, row);
                call(0xdb45b);
                set_bits(0xdb460, result + 0x30, 1);
            }
        }
    }
    value = read(0xdb464, result + 4);
    x[1] = local(0xdb467, 12);
    if (greater(x[1], real(0xdb46d, value + 0x2c))) {
        set_byte(1, byte(0xdb473, body + 0xaa));
        x[0] = real(0xdb479, value + 0x30);
        data = flags.shift(1, Byte(field), 4);
        if (test(data & 3, 1)) {
            value = read(0xdb48a, body + 0x12c);
            if (!equal(value, none)) {
                field = read(0xdb495, 0x5020c8);
                data = read(0xdb49b, field + object_rows);
                value = flags.product(index(value), 0x888);
                field = read(0xdb4a9, value + data + 0x54);
                call(0xdb4ad);
                if (test(value)) x[0] = real(0xdb4b6, value + 0x40);
            }
        }
        value = read(0xdb4bb, clock);
        field = signed_short(half(0xdb4c0, value + 2));
        x[2] = _mm_cvtsi32_ss(x[2], fp::si(field));
        x[2] = product(x[2], x[0]);
        spill(0xdb4cc, 0x20, x[2]);
        s.fp.push(extended(0xdb4d2, sp + 0x20));
        integer(0xdb4d6, 0x14);
        set_half(2, half(0xdb4da, sp + 0x14));
        store(0xdb4df, body + 0x106, Half(data), 2);
    }
    field = slot(0xdb4e6, 0x24);
    if (test(byte(0xdb4ea, field + 4) & 1, 1)) {
        set_byte(0, byte(0xdb4f0, body + 0xaa));
        if (!test(Byte(value), 1)) {
            value = read(0xdb4fa, body);
            data = read(0xdb4fd, definitions);
            value = tag(value);
            value = read(0xdb50b, value + data + 8);
            value = read(0xdb50f, value + 0x260);
            if (!equal(value, none)) {
                set_byte(2, byte(0xdb51a, body + 0x10a));
                set_byte(2, flags.right(Byte(data), 2, 1, false));
                if ((!test(data & 1, 1) && greater(x[1], real(0xdb528, 0x46a110))) ||
                    test(byte(0xdb531, result + 0x30) & 0x41, 1)) {
                    data = slot(0xdb537, 0x1c);
                    x[0] = _mm_setzero_ps();
                    push(0xdb53e, 0);
                    push(0xdb540, 0);
                    push(0xdb542, 0);
                    model = field + 8;
                    push(0xdb547, value);
                    call(0xdb548);
                }
            }
        }
    }
    x[0] = real(0xdb54d, result + 0x1c);
    x[0] = _mm_sub_ss(x[0], local(0xdb552, 12));
    row = pop(0xdb558);
    body = pop(0xdb559);
    write(0xdb55a, result + 0x1c, x[0]);
    model = pop(0xdb55f);
    release(12);
    finish(0xdb563, 12);
}

// DB660. The incoming amount and the portion eligible for shield damage
// live in distinct stack words, including when the shield is already empty.
template<class State> void Delivery<State>::shield_damage() {
    auto& [value, field, data, unit, stack, row, body, result] = gp;
    reserve(16);
    x[0] = _mm_setzero_ps();
    push(0xdb666, unit);
    unit = slot(0xdb667, 0x18);
    push(0xdb66b, row);
    value = index(unit);
    push(0xdb673, body);
    row = value * 3;
    value = read(0xdb677, objects);
    field = read(0xdb67c, value + object_rows);
    push(0xdb67f, result);
    result = slot(0xdb680, 0x30);
    x[2] = real(0xdb684, result + 0x1c);
    row = flags.shift(row, 2, 4);
    greater(x[2], x[0]);
    body = read(0xdb68f, field + object_body + row);
    spill(0xdb693, 0x10, x[2]);
    spill(0xdb699, 0x14, x[2]);
    if (!above()) spill(0xdb6a1, 0x14, x[0]);
    x[1] = real(0xdb6a7, body + 0xf0);
    if (!greater(x[1], x[0])) x[1] = x[0];
    different(x[1], x[0]);
    write(0xdb6c0, body + 0xf0, x[1]);
    if (!flags.pf) spill(0xdb6ca, 0x14, x[0]);
    set_half(0, half(0xdb6d0, body + 0x10a));
    set_byte(2, Byte(value));
    set_byte(2, flags.right(Byte(data), 4, 1, false));

    const auto apply = [&]() {
        value = slot(0xdb6f7, 0x28);
        equal(half(0xdb6fb, value + 2), 1, 2);
        value = unit;
        set_byte(1, flags.zf);
        store(0xdb705, sp + 0x18, Byte(field), 1);
        data = slot(0xdb709, 0x18);
        push(0xdb70d, data);
        call(0xdb70e);
        x[4] = _mm_setzero_ps();
        x[5] = real(0xdb716, one);
        x[6] = x[0];
        greater(x[6], x[4]);
        spill(0xdb724, 0x1c, x[6]);
        if (above()) {
            x[1] = _mm_div_ss(x[5], x[6]);
            spill(0xdb733, 0x18, x[1]);
        } else {
            spill(0xdb73b, 0x18, x[4]);
            x[1] = x[4];
        }
        value = read(0xdb744, result + 4);
        field = flags.logic(0, 4);
        set_half(1, half(0xdb749, value + 0xcc));
        push(0xdb750, field);
        call(0xdb751);
        result = slot(0xdb756, 0x2c);
        set_byte(1, byte(0xdb75a, result + 0x68));
        test(Byte(field), 1);
        x[0] = x[5];
        if (flags.zf) {
            x[2] = local(0xdb764, 0x10);
            x[2] = _mm_sub_ss(x[2], local(0xdb76a, 0x14));
            spill(0xdb770, 0x10, x[2]);
        }
        x[2] = local(0xdb776, 0x14);
        if (greater(x[2], x[4]) && test(value)) {
            data = read(0xdb785, value + 0x14);
            value = read(0xdb788, value + 0x10);
            push(0xdb78b, data);
            push(0xdb78c, value);
            value = slot(0xdb78d, 0x30);
            data = read(0xdb791, value + 0x44);
            field = read(0xdb794, value + 0x40);
            call(0xdb797);
            x[5] = real(0xdb79c, one);
            x[4] = _mm_setzero_ps();
            x[6] = local(0xdb7a7, 0x1c);
            x[1] = local(0xdb7ad, 0x18);
        }
        field = slot(0xdb7b3, 0x30);
        x[2] = x[0];
        x[2] = product(x[2], local(0xdb7ba, 0x14));
        x[1] = product(x[1], x[2]);
        x[3] = x[1];
        write(0xdb7c7, field + 0x20, x[3]);
        x[1] = real(0xdb7cc, body + 0xf0);
        x[1] = _mm_sub_ss(x[1], x[3]);
        greater(x[1], x[4]);
        spill(0xdb7db, 0x14, x[2]);
        write(0xdb7e1, body + 0xf0, x[1]);
        if (above()) {
            data = slot(0xdb7eb, 0x28);
            if (equal(half(0xdb7ef, data), 3, 2)) {
                set_byte(0, byte(0xdb7f5, result + 0x68));
                if (test(Byte(value), 1)) write(0xdb7fc, body + 0xf0, x[4]);
            }
        }
        greater(x[4], real(0xdb804, body + 0xf0));
        if (!flags.cf) {
            if (greater(x[4], real(0xdb80d, body + 0xf0))) {
                x[1] = x[4];
                x[1] = _mm_sub_ss(x[1], real(0xdb819, body + 0xf0));
                x[1] = product(x[1], x[6]);
                if (greater(x[1], x[4]) && greater(x[0], real(0xdb82a, zero))) {
                    x[5] = _mm_div_ss(x[5], x[0]);
                    x[5] = product(x[5], x[1]);
                    x[5] = sum(x[5], local(0xdb83b, 0x10));
                    spill(0xdb841, 0x10, x[5]);
                }
                write(0xdb847, body + 0xf0, x[4]);
            }
            set_byte(0, byte(0xdb84f, body + 0x10a));
            set_byte(0, flags.right(Byte(value), 3, 1, false));
            if (!test(value & 1, 1)) {
                result = unit;
                call(0xdb85e);
                value = slot(0xdb863, 0x30);
                field = read(0xdb867, value + 0x30);
                x[2] = local(0xdb86a, 0x14);
                x[4] = _mm_setzero_ps();
                result = slot(0xdb873, 0x2c);
                field = flags.logic(field | 8, 4);
                store(0xdb87a, value + 0x30, field);
            }
        }
        set_byte(1, byte(0xdb87d, body + 0x10a));
        set_byte(1, flags.right(Byte(field), 1, 1, false));
        if (!test(field & 1, 1)) {
            data = slot(0xdb88a, 0x30);
            value = read(0xdb88e, data + 4);
            x[0] = real(0xdb891, value + 0xa0);
            if (greater(x[0], real(0xdb899, body + 0xf0))) {
                value = read(0xdb8a2, value + 0xa8);
                data = slot(0xdb8a8, 0x24);
                push(0xdb8ac, 0);
                push(0xdb8ae, 0);
                push(0xdb8b0, 0);
                unit = result + 8;
                push(0xdb8b5, value);
                x[0] = x[4];
                call(0xdb8b9);
                set_byte_bits(0xdb8be, body + 0x10a, 2);
                x[2] = local(0xdb8c5, 0x14);
                x[4] = _mm_setzero_ps();
            }
        }
    };
    const auto timer = [&]() {
        field = slot(0xdb8ce, 0x30);
        field = read(0xdb8d2, field + 4);
        if (!greater(x[2], real(0xdb8d5, field + 0x94))) {
            x[0] = real(0xdb8de, body + 0xf0);
            bool positive = false;
            if (!different(x[0], x[4])) {
                x[0] = local(0xdb8ef, 0x10);
                positive = greater(x[0], real(0xdb8f5, zero));
            }
            if (!positive) {
                data = slot(0xdb8fe, 0x28);
                if (!equal(half(0xdb902, data), 3, 2)) return;
                set_byte(0, byte(0xdb90c, result + 0x68));
                if (!test(Byte(value), 1)) return;
            }
        }
        x[0] = real(0xdb917, field + 0x98);
        set_byte(1, byte(0xdb91f, body + 0xaa));
        value = flags.shift(1, Byte(field), 4);
        if (test(value & 3, 1)) {
            value = read(0xdb930, body + 0x12c);
            if (!equal(value, none)) {
                field = read(0xdb93b, 0x5020c8);
                data = read(0xdb941, field + object_rows);
                value = flags.product(index(value), 0x888);
                field = read(0xdb94f, value + data + 0x54);
                call(0xdb953);
                if (test(value)) x[0] = real(0xdb95c, value + 0x48);
            }
        }
        if (equal(half(0xdb961, body + 0x104), 0x7fff, 2)) return;
        value = read(0xdb96c, clock);
        field = signed_short(half(0xdb971, value + 2));
        x[1] = _mm_cvtsi32_ss(x[1], fp::si(field));
        x[1] = product(x[1], x[0]);
        spill(0xdb97d, 0x28, x[1]);
        s.fp.push(extended(0xdb983, sp + 0x28));
        integer(0xdb987, 0x2c);
        set_half(2, half(0xdb98b, sp + 0x2c));
        store(0xdb990, body + 0x104, Half(data), 2);
    };
    if (test(data & 1, 1)) {
        spill(0xdb6e1, 0x10, x[0]);
        x[2] = local(0xdb99b, 0x10);
    } else {
        set_byte(0, flags.right(Byte(value), 7, 1, false));
        if (!test(value & 1, 1)) {
            apply();
            timer();
            result = slot(0xdb997, 0x30);
            x[2] = local(0xdb99b, 0x10);
        }
    }
    value = read(0xdb9a1, objects);
    field = read(0xdb9a6, value + object_rows);
    value = read(0xdb9a9, field + object_body + row);
    value = read(0xdb9ad, value + 0xd4);
    if (!equal(value, none)) {
        push(0xdb9b8, 128);
        push(0xdb9bd, value);
        call(0xdb9be);
    }
    write(0xdb9c3, result + 0x1c, x[2]);
    result = pop(0xdb9c8);
    body = pop(0xdb9c9);
    row = pop(0xdb9ca);
    unit = pop(0xdb9cb);
    release(16);
    finish(0xdb9cf, 16);
}
} // namespace halo2::native_frame_damage

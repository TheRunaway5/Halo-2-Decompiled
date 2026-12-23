#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// DD760. Copy the live report in the caller's direction. Distance and
// response weights are evaluated separately for each attached object.
template<class State> void Delivery<State>::attached_damage() {
    auto& [value, field, data, handle, stack, input, cursor_row, body] = gp;
    reserve(0xac);
    data = read(0xdd766, objects);
    push(0xdd76c, handle);
    push(0xdd76d, input);
    input = slot(0xdd76e, 0xb8);
    value = tag(read(0xdd775, input));
    push(0xdd780, cursor_row);
    cursor_row = read(0xdd781, definitions);
    field = read(0xdd787, cursor_row + value + 8);
    save(0xdd78b, 12, field);
    field = slot(0xdd78f, 0xc0);
    value = index(field);
    handle = value * 3;
    value = read(0xdd7a0, data + object_rows);
    push(0xdd7a3, body);
    handle = flags.shift(handle, 2, 4);
    body = read(0xdd7a7, value + object_body + handle);
    save(0xdd7ab, 0x18, body);
    call(0xdd7af);
    field = tag(read(0xdd7b4, body));
    data = read(0xdd7bf, field + cursor_row + 8);
    save(0xdd7c3, 0x14, value);
    value = slot(0xdd7c7, 0xc4);
    field = 34;
    cursor_row = input;
    body = sp + 0x34;
    transfer<true>(0xdd7d9);
    field = read(0xdd7db, objects);
    save(0xdd7e1, 0x1c, data);
    data = read(0xdd7e5, field + object_rows);
    save(0xdd7e8, 0x24, value);
    value = flags.logic(none, 4);
    save(0xdd7ef, 0x28, value);
    store(0xdd7f3, sp + 0x2c, Half(value), 2);
    value = read(0xdd7f8, data + object_body + handle);
    data = slot(0xdd7fc, 0x38);
    field = read(0xdd800, value + 0x10);
    data = flags.logic(data | 0x200, 4);
    cursor_row = sp + 0x24;
    save(0xdd80d, 0x30, field);
    save(0xdd811, 0x38, data);
    call(0xdd815);
    const auto visit = [&]() {
        handle = slot(0xdd822, 0x28);
        value = index(handle);
        data = value * 3;
        value = read(0xdd830, objects);
        field = read(0xdd835, value + object_rows);
        body = read(0xdd838, field + object_body + data * 4);
        equal(half(0xdd83c, body + 0x1fc), none, 2);
        x[2] = real(0xdd844, body + 0x34);
        x[2] = _mm_sub_ss(x[2], real(0xdd849, input + 0x34));
        x[1] = real(0xdd84e, body + 0x30);
        x[1] = _mm_sub_ss(x[1], real(0xdd853, input + 0x30));
        x[0] = real(0xdd858, body + 0x38);
        x[0] = _mm_sub_ss(x[0], real(0xdd85d, input + 0x38));
        x[3] = product(x[2], x[2]);
        x[0] = product(x[0], x[0]);
        x[2] = x[1];
        x[0] = sum(x[0], x[3]);
        x[2] = product(x[2], x[1]);
        x[0] = sum(x[0], x[2]);
        spill(0xdd87c, 0x20, x[0]);
        if (flags.zf || equal(handle, read(0xdd888, input + 0x18))) return;
        data = slot(0xdd891, 0x10);
        value = read(0xdd895, data + 0x14);
        if (test(value & 1, 1) && equal(handle, read(0xdd89c, input + 0xc))) return;
        if (test(value & 8, 1)) {
            set_half(6, half(0xdd8a9, input + 0x10));
            set_half(1, half(0xdd8ad, body + 0x138));
            call(0xdd8b4);
            if (!test(Byte(value), 1)) return;
            x[0] = local(0xdd8c1, 0x20);
        }
        value = signed_short(half(0xdd8c7, body + 0x1fc));
        field = slot(0xdd8ce, 0x1c);
        value = flags.product(value, 0xb0);
        data = read(0xdd8d8, field + 0x1cc);
        field = slot(0xdd8de, 0x14);
        cursor_row = read(0xdd8e2, field + 0xd8);
        value = plus(value, data);
        data = flags.logic(0, 4);
        if (!test(cursor_row) || less()) return;
        value = read(0xdd8f0, value + 4);
        field = read(0xdd8f3, field + 0xdc);
        while (!equal(read(0xdd900, field), value)) {
            data = increase(data);
            field = plus(field, 0x14);
            equal(data, cursor_row);
            if (!less()) return;
        }
        x[1] = real(0xdd90e, field + 8);
        x[2] = product(x[1], x[1]);
        if (greater(x[2], x[0])) {
            data = slot(0xdd91f, 0x10);
            x[0] = real(0xdd923, field + 12);
            x[0] = product(x[0], real(0xdd928, data + 0x48));
        } else {
            value = slot(0xdd92f, 0x10);
            x[0] = real(0xdd933, field + 16);
            x[0] = product(x[0], real(0xdd938, value + 0x4c));
        }
        x[1] = real(0xdd93d, input + 0x5c);
        push(0xdd942, 0);
        push(0xdd944, none);
        push(0xdd946, none);
        push(0xdd948, none);
        push(0xdd94a, handle);
        field = sp + 0x48;
        x[1] = product(x[1], x[0]);
        push(0xdd953, field);
        spill(0xdd954, 0xa8, x[1]);
        call(0xdd95d);
    };
    while (test(value)) {
        visit();
        cursor_row = sp + 0x24;
        call(0xdd966);
    }
    data = slot(0xdd973, 0x18);
    data = read(0xdd977, data + 0x10);
    while (!equal(data, none)) {
        field = read(0xdd980, objects);
        field = read(0xdd986, field + object_rows);
        value = index(data) * 3;
        cursor_row = read(0xdd993, field + object_body + value * 4);
        set_byte(1, byte(0xdd997, cursor_row + 0xaa));
        value = flags.shift(1, Byte(field), 4);
        if (test(value & 2, 1) && !equal(data, none)) {
            value = read(0xdd9ad, cursor_row);
            field = read(0xdd9af, definitions);
            value = tag(value);
            value = read(0xdd9bd, field + value + 8);
            value = read(0xdd9c1, value + 0x38);
            if (!equal(value, none)) {
                value = tag(value);
                value = read(0xdd9d1, field + value + 8);
                field = read(0xdd9d5, value + 0x60);
                if (test(field) && !less()) {
                    field = read(0xdd9dc, value + 0x64);
                    if (test(field)) {
                        push(0xdd9e3, data);
                        field = sp + 0x38;
                        push(0xdd9e8, field);
                        call(0xdd9e9);
                    }
                }
            }
        }
        data = read(0xdd9ee, cursor_row + 12);
    }
    body = pop(0xdd9f6);
    cursor_row = pop(0xdd9f7);
    input = pop(0xdd9f8);
    handle = pop(0xdd9f9);
    release(0xac);
    finish(0xdda00, 8);
}

// DE780. A seated unit can obtain a damage multiplier from its parent's
// seat label. The live D80A0 service returns the definition and XMM0 used
// by the early exits. Only the first matching label replaces that value.
template<class State> void Delivery<State>::seat_scale() {
    auto& [effect, seat, fields, damage, stack, unit, parent, tags] = gp;
    fields = read(0xde780, fields);
    x[0] = real(0xde782, one);
    push(0xde78a, damage);
    push(0xde78b, unit);
    push(0xde78c, parent);
    fields = tag(fields);
    push(0xde796, tags);
    tags = read(0xde797, definitions);
    damage = read(0xde79d, tags + fields + 8);
    fields = read(0xde7a1, objects);
    fields = read(0xde7a7, fields + object_rows);
    effect = index(effect) * 3;
    unit = read(0xde7b2, fields + effect * 4 + object_body);
    effect = index(seat) * 3;
    parent = read(0xde7c0, fields + effect * 4 + object_body);
    call(0xde7c4);
    const auto eligible = [&](Word pc, Word address) {
        set_byte(1, byte(pc, address + 0xaa));
        fields = flags.shift(1, seat & 255, 4);
        return test(fields & 3, 1);
    };
    const auto finish_lookup = [&](Word pc) {
        tags = pop(pc);
        parent = pop(pc + 1);
        unit = pop(pc + 2);
        damage = pop(pc + 3);
        finish(pc + 4);
    };
    if (!test(effect) || !eligible(0xde7d1, unit) || !eligible(0xde7e3, parent))
        return finish_lookup(0xde85b);
    seat = read(0xde7f5, damage + 0x14);
    if (test((seat >> 8) & 0x20, 1)) return finish_lookup(0xde85b);
    seat = signed_short(half(0xde7fd, unit + 0x1fc));
    if (equal(seat, none)) return finish_lookup(0xde85b);
    fields = read(0xde809, parent);
    seat = flags.product(seat, 0xb0);
    fields = tag(fields);
    fields = read(0xde81a, tags + fields + 8);
    unit = read(0xde81e, fields + 0x1cc);
    fields = read(0xde824, effect + 0xd8);
    seat = plus(seat, unit);
    parent = flags.logic(0, 4);
    if (!test(fields) || less()) return finish_lookup(0xde85b);
    seat = read(0xde832, seat + 4);
    effect = read(0xde835, effect + 0xdc);
    do {
        if (equal(read(0xde840, effect), seat)) {
            x[0] = real(0xde851, effect + 4);
            x[0] = product(x[0], real(0xde856, damage + 0x44));
            return finish_lookup(0xde85b);
        }
        parent = increase(parent);
        effect = plus(effect, 0x14);
        equal(parent, fields);
    } while (less());
    finish_lookup(0xde84c);
}

template<class State> void Delivery<State>::material_scale() {
    auto& [value, field, data, definition, stack, saved, count, material] = gp;
    push(0xdb570, field);
    data = read(0xdb571, objects);
    data = read(0xdb577, data + object_rows);
    x[0] = real(0xdb57a, field + 0x1c);
    x[1] = _mm_setzero_ps();
    value = index(value) * 3;
    value = read(0xdb58a, data + object_body + value * 4);
    set_byte(2, byte(0xdb58e, value + 0x10a));
    set_byte(2, flags.right(Byte(data), 7, 1, false));
    test(data & 1, 1);
    spill(0xdb59a, 0, x[0]);
    if (!flags.zf) {
        spill(0xdb5a1, 0, x[1]);
        x[0] = x[1];
    }
    value = read(0xdb5a9, field + 4);
    if (test(byte(0xdb5ac, value) & 0x20, 1) && !test(byte(0xdb5b1, definition + 4) & 0x20, 1)) {
        spill(0xdb5b7, 0, x[1]);
        x[0] = x[1];
    }
    field = slot(0xdb5bf, 8);
    set_half(0, half(0xdb5c3, field + 0x7c));
    if (!equal(Half(value), datum_index, 2)) {
        test(Half(value), 2);
        if (!less()) {
            data = read(0xdb5da, globals);
            field = signed_short(value);
            push(0xdb5e3, count);
            count = read(0xdb5e4, data + 0x150);
            equal(field, count);
            if (less()) {
                data = read(0xdb5ee, data + 0x154);
                const Word id = field;
                field = plus(flags.product(id, 0xb4), data);
                save(0xdb5fc, 12, field);
                if (!flags.zf) {
                    push(0xdb602, material);
                    // The source repeats the same validated lookup for
                    // both endpoints before its first material read.
                    material = field;
                    value = plus(flags.product(id, 0xb4), data);
                    field = value;
                    data = read(0xdb63f, material + 0x14);
                    value = read(0xdb642, field + 0x10);
                    field = read(0xdb645, definition + 0x40);
                    push(0xdb648, data);
                    data = read(0xdb649, definition + 0x44);
                    push(0xdb64c, value);
                    call(0xdb64d);
                    x[0] = product(x[0], local(0xdb652, 8));
                    material = pop(0xdb658);
                }
            }
            count = pop(0xdb659);
        }
    }
    field = pop(0xdb65a);
    finish(0xdb65b, 4);
}

template<class State> void Delivery<State>::disable_shield() {
    auto& [value, field, data, marker, stack, temp, body, unit] = gp;
    field = read(0xd8fc0, objects);
    data = read(0xd8fc6, field + object_rows);
    value = index(unit) * 3;
    push(0xd8fd3, body);
    body = read(0xd8fd4, data + object_body + value * 4);
    set_byte(0, byte(0xd8fd8, body + 0x10a));
    set_byte(0, flags.right(Byte(value), 3, 1, false));
    if (!test(value & 1, 1)) {
        field = unit;
        call(0xd8fe7);
        if (test(value)) {
            x[1] = real(0xd8ff0, body + 0xe8);
            x[0] = _mm_setzero_ps();
            if (greater(x[1], x[0])) {
                field = read(0xd9000, value + 0xb0);
                push(0xd9006, marker);
                marker = read(0xd9007, 0x473980);
                push(0xd900d, 0);
                push(0xd900f, 0);
                push(0xd9011, 0);
                push(0xd9013, field);
                data = unit;
                call(0xd9016);
                marker = pop(0xd901b);
            }
        }
        x[0] = _mm_setzero_ps();
        push(0xd901f, none);
        push(0xd9021, 2);
        push(0xd9023, none);
        write(0xd9025, body + 0xf4, x[0]);
        set_byte_bits(0xd902d, body + 0x10a, 8);
        push(0xd9034, unit);
        call(0xd9035);
    }
    body = pop(0xd903a);
    finish(0xd903b);
}
} // namespace halo2::native_frame_damage

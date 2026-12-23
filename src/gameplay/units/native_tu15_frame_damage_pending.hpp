#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// DD3B0 selects unfired responses whose threshold is exactly zero. A
// pending delay is resolved first, then replaced with the new tick count.
template<class State> void Delivery<State>::finish_section() {
    auto& [value, field, data, current, stack, state, section, response] = gp;
    reserve(0x14);
    value = slot(0xdd3b3, 0x1c);
    field = read(0xdd3b7, objects);
    data = read(0xdd3bd, field + object_rows);
    field = slot(0xdd3c0, 0x18);
    push(0xdd3c4, current);
    current = read(0xdd3c5, field + 0xc0);
    value = index(value);
    push(0xdd3d0, state);
    value *= 3;
    value = read(0xdd3d4, data + object_body + value * 4);
    field = signed_short(half(0xdd3d8, value + 0x122));
    push(0xdd3df, section);
    section = slot(0xdd3e0, 0x30);
    data = plus(flags.product(section, 0x38), current);
    field = plus(field, value);
    value = read(0xdd3ed, data + 0xc);
    current = flags.logic(0, 4);
    equal(value, current);
    save(0xdd3f4, 12, data);
    state = field + section * 8;
    const auto eligible = [&]() {
        field = current;
        value = flags.shift(1, Byte(field), 4);
        field = half(0xdd40f, state);
        if (test(field & value)) return false;
        value = slot(0xdd41b, 0x14);
        response = read(0xdd41f, data + 0x10);
        x[1] = real(0xdd422, response + value + 8);
        x[0] = _mm_setzero_ps();
        response = plus(response, value);
        if (different(x[1], x[0])) return false;
        x[1] = real(0xdd43a, response + 0x44);
        if (different(x[1], x[0])) {
            field = read(0xdd448, random_state);
            value = read(0xdd44e, field);
            value = plus(flags.product(value, 1664525), 1013904223);
            store(0xdd45b, field, value);
            value = flags.right(value, 16, 4, false);
            test(value);
            save(0xdd462, 0x20, value);
            s.fp.push(static_cast<long double>(fp::si(slot(0xdd466, 0x20))));
            if (less()) s.fp.st(0) = fp::add(s.fp.st(0), extended(0xdd46c, unsigned_bias));
            s.fp.st(0) = fp::mul(s.fp.st(0), extended(0xdd472, random_scale));
            s.fp.push(extended(0xdd478, response + 0x44));
            at(0xdd47b);
            s.compare_and_pop(s.fp.st(1));
            at(0xdd47d);
            s.fp.pop();
            if (above()) return false;
        }
        x[1] = real(0xdd485, one);
        if (greater(x[1], real(0xdd48d, response + 0x4c)) &&
            test(read(0xdd493, response + 4) & 0x200000)) return false;
        x[2] = real(0xdd4a0, response + 0x4c);
        if (greater(x[2], x[1]) && !test(read(0xdd4aa, response + 4) & 0x200000)) return false;
        field = slot(0xdd4b7, 0x38);
        value = flags.logic(read(0xdd4bb, field + 0x30) & 0x400, 4);
        if (!flags.zf && test(byte(0xdd4c5, response + 7) & 1, 1)) return false;
        return test(value) || !test(read(0xdd4d3, response + 4) & 0x800000);
    };
    const auto fire = [&]() {
        x[1] = real(0xdd4e0, response + 0x2c);
        if (greater(x[1], x[0])) {
            value = flags.logic(0, 4);
            set_half(0, half(0xdd4f0, state + 4));
            if (test(value & 0xfff8)) {
                value = flags.logic(value & 7, 4);
                if (!equal(value, current)) {
                    data = slot(0xdd502, 0x30);
                    push(0xdd506, field);
                    field = slot(0xdd507, 0x30);
                    push(0xdd50b, section);
                    push(0xdd50c, data);
                    data = slot(0xdd50d, 0x34);
                    push(0xdd511, field);
                    push(0xdd512, data);
                    call(0xdd513);
                    data = slot(0xdd518, 0x10);
                }
            }
            field = read(0xdd51c, clock);
            value = flags.logic(0, 4);
            set_byte(0, byte(0xdd524, state + 4));
            set_byte(0, flags.logic(Byte(value) ^ Byte(current), 1));
            value = flags.logic(value & 7, 4);
            store(0xdd52c, state + 4, flags.logic(half(0xdd52c, state + 4) ^ Half(value), 2), 2);
            value = signed_short(half(0xdd530, field + 2));
            x[0] = _mm_cvtsi32_ss(x[0], fp::si(value));
            x[0] = product(x[0], real(0xdd538, response + 0x2c));
            spill(0xdd53d, 0x18, x[0]);
            s.fp.push(extended(0xdd543, sp + 0x18));
            integer(0xdd547, 0x1c);
            value = slot(0xdd54b, 0x1c);
            field = flags.logic(0, 4);
            set_byte(1, byte(0xdd551, state + 4));
            value = flags.shift(value, 3, 4);
            field = flags.logic(field & 7, 4);
            field = flags.logic(field | value, 4);
            store(0xdd55c, state + 4, Half(field), 2);
            field = read(0xdd560, response + 0x34);
            if (equal(field, none)) return;
            data = slot(0xdd568, 0x30);
            value = read(0xdd56c, response + 4);
            push(0xdd56f, data);
            data = slot(0xdd570, 0x30);
            value = flags.right(value, 20, 4, false);
            push(0xdd577, field);
            field = read(0xdd578, response + 0x38);
            set_byte(0, flags.logic(value & 1, 1));
            call(0xdd57d);
            push(0xdd582, 1);
            push(0xdd584, current);
            push(0xdd585, section);
            section = slot(0xdd586, 0x38);
            call(0xdd58a);
            section = slot(0xdd58f, 0x34);
        } else {
            data = slot(0xdd595, 0x2c);
            value = slot(0xdd599, 0x28);
            push(0xdd59d, field);
            field = slot(0xdd59e, 0x34);
            push(0xdd5a2, section);
            push(0xdd5a3, field);
            push(0xdd5a4, data);
            push(0xdd5a5, value);
            value = current;
            call(0xdd5a8);
        }
        data = slot(0xdd5ad, 0x10);
    };
    if (!flags.zf && !less()) {
        save(0xdd401, 0x10, current);
        push(0xdd405, response);
        do {
            if (eligible()) fire();
            field = slot(0xdd5b1, 0x14);
            value = read(0xdd5b5, data + 0xc);
            current = increase(current);
            field = plus(field, 0x50);
            equal(current, value);
            save(0xdd5be, 0x14, field);
        } while (less());
        response = pop(0xdd5c8);
    }
    section = pop(0xdd5c9);
    store(0xdd5ca, state + 2, 255, 1);
    state = pop(0xdd5ce);
    current = pop(0xdd5cf);
    release(0x14);
    finish(0xdd5d3, 20);
}

template<class State> void Delivery<State>::scale_section() {
    auto& value = gp[0];
    auto& model = gp[1];
    auto& data = gp[2];
    auto& section = gp[6];
    test(data);
    x[0] = local(0xdd5e2, 12);
    value = signed_short(half(0xdd5e8, model + 8));
    x[1] = x[0];
    x[1] = product(x[1], local(0xdd5ef, 16));
    if (!flags.zf) value = signed_short(half(0xdd5f7, data + 6));
    test(value);
    if (!less()) {
        equal(value, read(0xdd5ff, model + 0xbc));
        if (less()) {
            data = read(0xdd607, model + 0xc0);
            push(0xdd60d, section);
            section = flags.product(value, 0x38);
            x[2] = real(0xdd613, section + data + 8);
            section = plus(section, data);
            if (greater(x[2], real(0xdd61b, 0x46a0e8))) {
                data = slot(0xdd624, 0x18);
                push(0xdd628, data);
                data = slot(0xdd629, 12);
                push(0xdd62d, model);
                x[1] = _mm_div_ss(x[1], x[2]);
                spill(0xdd632, 0, x[1]);
                push(0xdd637, value);
                value = slot(0xdd638, 0x18);
                push(0xdd63c, value);
                push(0xdd63d, data);
                push(0xdd63e, model);
                call(0xdd63f);
                x[0] = local(0xdd644, 16);
            }
            test(byte(0xdd64a, section + 4) & 1, 1);
            section = pop(0xdd64e);
            if (!flags.zf) x[0] = _mm_setzero_ps();
        }
    }
    finish(0xdd654, 20);
}

template<class State> void Delivery<State>::response_effect() {
    auto& [value, field, data, record, stack, parameter, marker, unit] = gp;
    reserve(0xd0);
    test(Byte(value), 1);
    push(0xdc2b8, parameter);
    parameter = slot(0xdc2b9, 0xdc);
    push(0xdc2c0, marker);
    push(0xdc2c1, unit);
    marker = field;
    unit = data;
    Word restore;
    if (flags.zf) {
        value = slot(0xdc2c8, 0xe0);
        x[0] = real(0xdc2cf, one);
        push(0xdc2d7, 0);
        push(0xdc2d9, 0);
        push(0xdc2db, 0x3f800000);
        push(0xdc2e0, none);
        push(0xdc2e2, value);
        value = unit;
        data = parameter;
        call(0xdc2e7);
        restore = 0xdc2ec;
    } else {
        if (!test(marker)) marker = 0x400054f;
        push(0xdc301, record);
        push(0xdc302, 1);
        push(0xdc304, marker);
        push(0xdc305, unit);
        set_byte(1, flags.logic(0, 1));
        record = sp + 0x7c;
        call(0xdc30c);
        push(0xdc311, 0);
        field = sp + 0x14;
        value = unit;
        call(0xdc319);
        value = sp + 0x1c;
        field = sp + 0xd0;
        call(0xdc329);
        field = slot(0xdc32e, 0xd0);
        data = slot(0xdc335, 0xd4);
        value = slot(0xdc33c, 0xd8);
        push(0xdc343, 1);
        push(0xdc345, 0);
        push(0xdc347, 0);
        save(0xdc349, 0x60, field);
        field = slot(0xdc34d, 0xb8);
        push(0xdc354, 0x3f800000);
        push(0xdc359, 0x3f800000);
        save(0xdc35e, 0x6c, data);
        data = slot(0xdc362, 0xc4);
        save(0xdc369, 0x74, field);
        field = slot(0xdc36d, 0xf8);
        push(0xdc374, marker);
        save(0xdc375, 0x74, value);
        value = slot(0xdc379, 0xcc);
        save(0xdc380, 0x84, marker);
        save(0xdc387, 0x7c, data);
        push(0xdc38b, field);
        field = sp + 0x38;
        data = 3;
        unit = sp + 0x2c;
        marker = parameter;
        save(0xdc39b, 0x84, value);
        call(0xdc3a2);
        record = pop(0xdc3a7);
        restore = 0xdc3a8;
    }
    unit = pop(restore);
    marker = pop(restore + 1);
    parameter = pop(restore + 2);
    release(0xd0);
    finish(restore + 9, 8);
}
} // namespace halo2::native_frame_damage

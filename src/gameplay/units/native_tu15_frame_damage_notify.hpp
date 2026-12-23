#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// B2590. TU1.5 accepts only mode five here. Keep the source SUB chain
// because both the service inputs and its early returns expose that residue.
template<class State> void Delivery<State>::report_response() {
    auto& mode = gp[0];
    auto& payload = gp[1];
    auto& field = gp[2];
    mode = read(0xb2590, game_options);
    mode = signed_byte(byte(0xb2595, mode + 0xc));
    reserve(16);
    equal(mode, 4);
    if (!less() && (equal(mode, 5) || less())) {
        mode = flags.minus(mode, 2, 4);
        if (!flags.zf) mode = flags.minus(mode, 2, 4);
        if (!flags.zf) {
            payload = gp[6];
            call(0xb25b2);
            if (!equal(mode, none)) {
                field = slot(0xb25bc, 0x14);
                mode = slot(0xb25c0, 0x18);
                payload = flags.logic(0, 4);
                save(0xb25c6, 8, payload);
                save(0xb25ca, 4, field);
                field = read(0xb25ce, 0x4db610);
                push(0xb25d4, field);
                save(0xb25d5, 0x10, payload);
                payload = slot(0xb25d9, 0x20);
                save(0xb25dd, 0xc, mode);
                mode = sp + 8;
                push(0xb25e5, mode);
                push(0xb25e6, 12);
                save(0xb25e8, 0x18, payload);
                payload = sp + 12;
                push(0xb25f0, payload);
                push(0xb25f1, 1);
                push(0xb25f3, 1);
                mode = flags.logic(none, 4);
                save(0xb25f8, 0x18, gp[6]);
                call(0xb25fc);
            }
        }
    }
    release(16);
    finish(0xb2604, 12);
}

template<class State> void Delivery<State>::spatial_record() {
    auto& [value, field, handle, saved, stack, caller, body, result] = gp;
    field = index(handle);
    value = field * 3;
    field = read(0xba91b, objects);
    field = read(0xba921, field + object_rows);
    push(0xba924, body);
    body = read(0xba925, field + object_body + value * 4);
    field = read(0xba929, body + 4);
    field = flags.right(field, 9, 4, false);
    value = flags.logic(0, 4);
    if (test(field & 1, 1)) {
        value = handle;
        call(0xba938);
    }
    set_half(2, signed_byte(byte(0xba93d, body + 0xaa)));
    store(0xba945, result + 2, Half(value), 2);
    store(0xba949, result, Half(handle), 2);
    value = body + 0x40;
    vector(0xba94f, value, field, handle, result + 4);
    field = read(0xba962, body + 0x4c);
    store(0xba965, result + 0x10, field);
    body = pop(0xba968);
    finish(0xba969);
}

template<class State> void Delivery<State>::notify_spatial() {
    auto& [value, field, rows, payload, stack, body, handle, result] = gp;
    field = read(0xbaba0, objects);
    rows = read(0xbaba6, field + object_rows);
    value = index(handle) * 3;
    set_byte(1, byte(0xbabb3, rows + 2 + value * 4));
    value = rows + value * 4;
    reserve(0x14);
    test(field & 0x40, 1);
    push(0xbabc0, body);
    body = read(0xbabc1, value + object_body);
    if (!flags.zf) {
        value = read(0xbabc6, body + 4);
        value = flags.right(value, 9, 4, false);
        if (test(value & 1, 1)) {
            push(0xbabd0, payload);
            push(0xbabd1, result);
            result = sp + 12;
            rows = handle;
            call(0xbabd8);
            value = read(0xbabdd, body + 0x60);
            push(0xbabe0, 20);
            payload = result;
            push(0xbabe4, handle);
            result = 0x4eabb0;
            call(0xbabea);
            result = pop(0xbabef);
            payload = pop(0xbabf0);
        }
    }
    body = pop(0xbabf1);
    release(0x14);
    finish(0xbabf5);
}

template<class State> void Delivery<State>::notify_chain() {
    auto& [value, rows, field, payload, stack, length, current, table] = gp;
    push(0x1d30a0, length);
    length = slot(0x1d30a1, 12);
    push(0x1d30a5, current);
    current = value;
    while (!equal(current, none)) {
        value = read(0x1d30b0, table + 8);
        rows = read(0x1d30b3, value + object_rows);
        field = read(0x1d30b6, table + 4);
        current = index(current);
        current = flags.product(current, read(0x1d30bf, value + 0x24));
        value = signed_short(half(0x1d30c3, current + rows + 4));
        current = plus(current, rows);
        rows = read(0x1d30ca, table);
        push(0x1d30cc, payload);
        value = rows + value * 4;
        rows = slot(0x1d30d0, 0x10);
        push(0x1d30d4, length);
        call(0x1d30d5);
        current = read(0x1d30da, current + 8);
    }
    current = pop(0x1d30e2);
    length = pop(0x1d30e3);
    finish(0x1d30e4, 8);
}

template<class State> void Delivery<State>::query_animation() {
    auto& value = gp[0];
    auto& body = gp[1];
    auto& argument = gp[2];
    reserve(0x24);
    body = read(0x111a23, objects);
    argument = read(0x111a29, body + object_rows);
    value = index(value) * 3;
    body = read(0x111a34, argument + object_body + value * 4);
    argument = slot(0x111a38, 0x2c);
    value = sp;
    push(0x111a3f, value);
    value = slot(0x111a40, 0x2c);
    push(0x111a44, 0);
    push(0x111a46, argument);
    push(0x111a47, 0x7000101);
    push(0x111a4c, 0x7000101);
    push(0x111a51, value);
    value = signed_short(half(0x111a52, body + 0x12a));
    value = plus(value, body);
    body = sp + 0x1c;
    argument = sp + 0x2c;
    store(0x111a63, sp + 0x18, datum_index, 2);
    store(0x111a6a, sp + 0x1a, datum_index, 2);
    call(0x111a71);
    set_byte(0, !equal(half(0x111a76, sp + 2), none, 2));
    release(0x24);
    finish(0x111a82, 8);
}
} // namespace halo2::native_frame_damage

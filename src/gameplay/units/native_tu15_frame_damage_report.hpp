#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// DB9E0 assembles the report using both source and accumulated result
// fields. Preserve repeated reads of the mutable flag words.
template<class State> void Delivery<State>::prepare_report() {
    auto& [value, field, flag, report, stack, lane, input, result] = gp;
    push(0xdb9e0, field);
    field = index(slot(0xdb9e1, 8));
    push(0xdb9eb, report);
    report = value;
    value = field * 3;
    field = read(0xdb9f1, objects);
    flag = read(0xdb9f7, field + object_rows);
    value = read(0xdb9fa, flag + object_body + value * 4);
    save(0xdb9fe, 4, value);
    field = flags.logic(0, 4);
    store(0xdba04, report + 4, field);
    flag = read(0xdba07, input);
    store(0xdba09, report + 8, flag);
    value = read(0xdba0c, result + 0x28);
    store(0xdba0f, report + 0x44, value);
    flag = read(0xdba12, result + 0x20);
    store(0xdba15, report + 0x48, flag);
    push(0xdba18, lane);
    value = input + 0x30;
    vector(0xdba1c, value, flag, lane, report + 0x24);
    flag = input + 8;
    vector(0xdba32, flag, value, lane, report + 0xc);
    x[0] = real(0xdba45, input + 0x5c);
    x[0] = product(x[0], real(0xdba4a, input + 0x54));
    write(0xdba4f, report + 0x34, x[0]);
    value = read(0xdba54, input + 0x58);
    store(0xdba57, report + 0x38, value);
    flag = signed_short(half(0xdba5a, result + 8));
    store(0xdba5e, report + 0x3c, flag);
    set_half(0, half(0xdba61, result + 0x10));
    store(0xdba65, report + 0x40, Half(value), 2);
    flag = read(0xdba69, input + 0x60);
    store(0xdba6c, report + 0x4c, flag);
    store(0xdba6f, report + 0x50, field);
    set_byte(0, byte(0xdba72, input + 4));
    flag = 1;
    if (test(value & flag, 1)) {
        value = input + 0x48;
        vector(0xdba81, value, field, lane, report + 0x18);
    } else {
        field = input + 0x3c;
        vector(0xdba99, field, value, lane, report + 0x18);
    }
    set_byte(0, byte(0xdbaac, input + 0x84));
    store(0xdbab2, report, Byte(value), 1);
    if (test(byte(0xdbab4, result + 0x30) & flag, 1)) store(0xdbab9, report + 4, flag);
    set_byte(1, byte(0xdbabc, result + 0x30));
    value = 4;
    if (test(value & field, 1)) set_bits(0xdbac8, report + 4, 0x400);
    if (test(byte(0xdbacf, result + 0x30) & 8, 1)) set_bits(0xdbad5, report + 4, 2);
    field = 0x80;
    if (test(byte(0xdbade, input + 4) & field, 1)) set_bits(0xdbae3, report + 4, 0x800);
    if (test(byte(0xdbaea, input + 4) & flag, 1)) set_bits(0xdbaef, report + 4, value);
    value = 0x10;
    if (test(byte(0xdbaf7, result + 0x30) & value, 1)) set_bits(0xdbafc, report + 4, value);
    if (test(byte(0xdbaff, input + 4) & value, 1)) set_bits(0xdbb04, report + 4, 0x20);
    value = 0x40;
    if (test(byte(0xdbb0d, result + 0x30) & value, 1)) set_bits(0xdbb12, report + 4, value);
    if (test(byte(0xdbb15, result + 0x30) & field, 1)) set_bits(0xdbb1a, report + 4, field);
    field = read(0xdbb1d, input + 4);
    test((field >> 8) & 0x20, 1);
    value = 0x200;
    if (!flags.zf) set_bits(0xdbb2a, report + 4, value);
    if (test(read(0xdbb2d, result + 0x30) & value)) set_bits(0xdbb32, report + 4, 0x100);
    x[0] = real(0xdbb39, result + 0x18);
    if (greater(x[0], real(0xdbb3e, 0x46a0e8))) set_bits(0xdbb47, report + 4, 8);
    field = slot(0xdbb4b, 8);
    set_byte(1, byte(0xdbb4f, field + 0xaa));
    flag = flags.shift(flag, Byte(field), 4);
    Word restore = 0xdbb84;
    if (test(flag & 3, 1)) {
        flag = read(0xdbb5c, result + 0x30);
        value = slot(0xdbb5f, 0x10);
        push(0xdbb63, report);
        push(0xdbb64, input);
        push(0xdbb65, flag);
        push(0xdbb66, value);
        call(0xdbb67);
        restore = 0xdbb6c;
    } else if (test((flag >> 8) & 0x10, 1)) {
        field = read(0xdbb77, result + 0x30);
        value = slot(0xdbb7a, 0x10);
        push(0xdbb7e, field);
        call(0xdbb7f);
    }
    lane = pop(restore);
    report = pop(restore + 1);
    field = pop(restore + 2);
    finish(restore + 3, 4);
}

// DA030 validates a salted handle using the runtime datum stride, then
// walks the parent links through the fixed-size object headers.
template<class State> void Delivery<State>::owner_chain() {
    auto& [value, index_word, row, saved, stack, invalid, handle, pool] = gp;
    push(0xda030, invalid);
    push(0xda031, handle);
    handle = value;
    invalid = flags.logic(none, 4);
    if (!equal(handle, none)) {
        push(0xda040, pool);
        pool = read(0xda041, objects);
        const auto valid = [&]() {
            value = read(0xda047, pool + 0x38);
            index_word = index(handle);
            equal(index_word, value);
            if (!less()) return false;
            row = read(0xda056, pool + 0x24);
            row = flags.product(row, index_word);
            row = plus(row, read(0xda05c, pool + object_rows));
            set_half(1, half(0xda05f, row));
            if (!test(Half(index_word), 2)) return false;
            value = handle;
            index_word = signed_short(index_word);
            value = flags.right(value, 16, 4, true);
            if (!equal(index_word, value)) return false;
            set_byte(1, byte(0xda073, row + 3));
            value = flags.shift(1, Byte(index_word), 4);
            if (!test(value & 3, 1)) return false;
            value = read(0xda081, row + object_body);
            return test(value);
        };
        do {
            if (valid()) {
                push(0xda0a8, 3);
                value = handle;
                call(0xda0ac);
                index_word = flags.logic(none, 4);
                if (test(value)) index_word = read(0xda0b8, value + 0x13c);
                pool = pop(0xda0be);
                handle = pop(0xda0bf);
                value = index_word;
                invalid = pop(0xda0c2);
                finish(0xda0c3);
                return;
            }
            row = read(0xda088, pool + object_rows);
            index_word = index(handle) * 3;
            value = read(0xda096, row + object_body + index_word * 4);
            handle = read(0xda09a, value + 0x14);
        } while (!equal(handle, none));
        pool = pop(0xda0a2);
        handle = pop(0xda0a3);
        value = invalid;
        invalid = pop(0xda0a6);
        finish(0xda0a7);
        return;
    }
    handle = pop(0xda0c4);
    value = invalid;
    invalid = pop(0xda0c7);
    finish(0xda0c8);
}

template<class State> void Delivery<State>::owner() {
    push(0x1509b0, 3);
    call(0x1509b2);
    gp[1] = flags.logic(none, 4);
    if (test(gp[0])) {
        gp[0] = read(0x1509be, gp[0] + 0x13c);
        finish(0x1509c4);
    } else {
        gp[0] = gp[1];
        finish(0x1509c7);
    }
}
} // namespace halo2::native_frame_damage

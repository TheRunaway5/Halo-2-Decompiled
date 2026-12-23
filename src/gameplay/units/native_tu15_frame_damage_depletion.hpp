#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// D8D50. The body owns the "already depleted" bit. Publish it before
// notifying spatial listeners. A listener can change both the object
// table and the section list, so fetch their rows again after the call.
template<class State> void Delivery<State>::deplete() {
    auto& [value, field, data, row, stack, reason, object, model] = gp;
    reserve(0x50);
    push(0xd8d53, row);
    push(0xd8d54, reason);
    reason = read(0xd8d55, objects);
    push(0xd8d5b, object);
    object = slot(0xd8d5c, 0x60);
    value = index(object);
    row = value * 3;
    value = read(0xd8d6a, reason + object_rows);
    row = flags.shift(row, 2, 4);
    value = read(0xd8d70, value + row + object_body);
    set_byte(1, byte(0xd8d74, value + 0x10a));
    set_byte(1, flags.right(Byte(field), 2, 1, false));
    test(field & 1, 1);
    save(0xd8d80, 12, value);
    if (flags.zf) {
        set_byte_bits(0xd8d8a, value + 0x10a, 4);
        push(0xd8d91, model);
        call(0xd8d92);
        value = flags.logic(0, 4);
        field = 13;
        model = sp + 0x2c;
        transfer(0xd8da2);
        set_byte(0, byte(0xd8da4, sp + 0x70));
        test(Byte(value), 1);
        value = slot(0xd8daa, 0x5c);
        value = flags.logic(flags.zf ? value & ~0x400u : value | 0x400u, 4);
        data = read(0xd8dbc, reason + object_rows);
        row = read(0xd8dbf, row + data + object_body);
        save(0xd8dc3, 0x5c, value);
        value = read(0xd8dc7, row + 0xd4);
        if (!equal(value, none)) {
            push(0xd8dd2, 1);
            push(0xd8dd4, value);
            call(0xd8dd5);
        }
        value = read(0xd8dda, game_options);
        equal(byte(0xd8ddf, value + 12), 4, 1);
        reason = slot(0xd8de3, 0x68);
        if (!flags.zf) {
            field = slot(0xd8de9, 0x64);
            call(0xd8ded);
            model = value;
            if (test(model)) {
                value = read(0xd8df8, model + 0xbc);
                row = flags.logic(0, 4);
                if (test(value) && !less()) {
                    object = flags.logic(0, 4);
                    do {
                        field = read(0xd8e10, model + 0xc0);
                        if (test(byte(0xd8e16, field + object + 4) & 2, 1)) {
                            value = slot(0xd8e1d, 0x64);
                            data = sp + 0x2c;
                            push(0xd8e25, data);
                            push(0xd8e26, row);
                            push(0xd8e27, reason);
                            push(0xd8e28, value);
                            push(0xd8e29, model);
                            call(0xd8e2a);
                        }
                        value = read(0xd8e2f, model + 0xbc);
                        row = increase(row);
                        object = plus(object, 0x38);
                        equal(row, value);
                    } while (less());
                }
            }
        }
        field = read(0xd8e3d, game_options);
        if (!equal(byte(0xd8e43, field + 12), 4, 1)) {
            value = slot(0xd8e49, 16);
            if (equal(byte(0xd8e4d, value + 0xaa), 1, 1)) {
                model = read(0xd8e56, value + 16);
                if (!equal(model, none)) do {
                    value = index(model);
                    data = value * 3;
                    value = read(0xd8e6a, objects);
                    field = read(0xd8e6f, value + object_rows);
                    row = read(0xd8e72, field + data * 4 + object_body);
                    set_byte(0, byte(0xd8e76, row + 0xaa));
                    if (!test(Byte(value), 1) && !equal(half(0xd8e80, row + 0x1fc), none, 2)) {
                        push(0xd8e8a, 0);
                        push(0xd8e8c, 0);
                        push(0xd8e8e, 0);
                        object = reason;
                        call(0xd8e92);
                    }
                    model = read(0xd8e97, row + 12);
                } while (!equal(model, none));
            }
        }
        model = slot(0xd8e9f, 0x64);
        call(0xd8ea3);
        data = read(0xd8ea8, game_options);
        equal(byte(0xd8eae, data + 12), 4, 1);
        model = pop(0xd8eb2);
        const auto is_vehicle = [&] {
            if (flags.zf) return false;
            value = slot(0xd8eb9, 12);
            value = read(0xd8ebd, value + 0x14);
            if (equal(value, none)) return false;
            set_byte(1, byte(0xd8ec9, sp + 0x68));
            if (!test(Byte(field), 1)) return false;
            data = read(0xd8ed5, objects);
            data = read(0xd8edb, data + object_rows);
            field = index(value);
            field *= 3;
            object = read(0xd8ee9, data + field * 4 + object_body);
            field = flags.logic(0, 4);
            set_half(1, half(0xd8eef, object + 0x10a));
            field = flags.right(field, 12, 4, false);
            if (!test(field & 1, 1)) return false;
            set_byte(1, byte(0xd8efe, object + 0xaa));
            data = flags.shift(1, Byte(field), 4);
            return test(data & 2, 1);
        };
        if (is_vehicle()) {
            row = sp + 16;
            store(0xd8f14, sp + 0x6c, 1, 1);
            call(0xd8f19);
            data = row;
            call(0xd8f20);
            bool clear = true;
            if (test(Byte(value), 1)) {
                do {
                    if (!equal(half(0xd8f30, sp + 0x24), none, 2)) {
                        value = slot(0xd8f38, 0x60);
                        if (!equal(slot(0xd8f3c, 0x20), value))
                            store(0xd8f42, sp + 0x6c, 0, 1);
                    }
                    data = sp + 16;
                    call(0xd8f4b);
                } while (test(Byte(value), 1));
                set_byte(0, byte(0xd8f54, sp + 0x6c));
                clear = test(Byte(value), 1);
            }
            if (clear) {
                field = slot(0xd8f5c, 12);
                set_byte_bits(0xd8f60, object + 0x10b, 0x20);
                value = read(0xd8f67, field + 0x14);
                call(0xd8f6a);
            }
        }
        value = slot(0xd8f6f, 0x54);
        test(Half(value), 2);
        field = slot(0xd8f76, 0x56);
        if (!flags.zf || test(Half(field), 2)) {
            data = slot(0xd8f81, 0x60);
            push(0xd8f85, field);
            push(0xd8f86, value);
            push(0xd8f87, data);
            call(0xd8f88);
        }
        if (test(byte(0xd8f8d, sp + 0x58) & 4, 1)) {
            value = read(0xd8f94, game_options);
            if (!equal(byte(0xd8f99, value + 12), 4, 1)) {
                field = slot(0xd8f9f, 0x60);
                push(0xd8fa3, field);
                call(0xd8fa4);
            }
        }
    }
    object = pop(0xd8fa9);
    reason = pop(0xd8faa);
    row = pop(0xd8fab);
    release(0x50);
    finish(0xd8faf, 16);
}

// DD660. Occupied seats can belong to a nested child or to a sibling.
// The two recursive calls keep their distinct continuation and argument
// addresses, including the byte-sized result reused in argument one.
template<class State> void Delivery<State>::occupied() {
    auto& [value, row, data, iterator, stack, saved, body, invalid] = gp;
    reserve(0x18);
    value = slot(0xdd663, 0x1c);
    data = read(0xdd667, objects);
    data = read(0xdd66d, data + object_rows);
    row = index(value);
    row = data + row * object_stride;
    push(0xdd67e, body);
    body = read(0xdd67f, row + object_body);
    set_byte(1, byte(0xdd682, row + 3));
    data = flags.shift(1, Byte(row), 4);
    push(0xdd68c, invalid);
    invalid = flags.logic(none, 4);
    store(0xdd690, sp + 0x24, 0, 1);
    if (test(data & 2, 1)) {
        push(0xdd69a, iterator);
        iterator = sp + 12;
        call(0xdd69f);
        data = iterator;
        call(0xdd6a6);
        test(Byte(value), 1);
        iterator = pop(0xdd6ad);
        while (!flags.zf) {
            if (!equal(half(0xdd6b0, sp + 0x1c), Half(invalid), 2)) {
                set_byte(0, byte(0xdd6b7, sp + 0x28));
                bool found = !test(Byte(value), 1);
                if (!found) {
                    value = slot(0xdd6bf, 0x18);
                    push(0xdd6c3, 3);
                    call(0xdd6c5);
                    found = test(value) && !equal(read(0xdd6ce, value + 0x13c), invalid);
                }
                if (found) {
                    store(0xdd6e5, sp + 0x24, 1, 1);
                    break;
                }
            }
            data = sp + 8;
            call(0xdd6da);
            test(Byte(value), 1);
        }
    }
    value = read(0xdd6ea, body + 16);
    if (!equal(value, invalid)) {
        set_byte(1, byte(0xdd6f1, sp + 0x24));
        if (!test(Byte(row), 1)) {
            row = slot(0xdd6f9, 0x28);
            push(0xdd6fd, 1);
            push(0xdd6ff, row);
            push(0xdd700, value);
            call(0xdd701);
            test(Byte(value), 1);
            store(0xdd708, sp + 0x24, 0, 1);
        }
        if (!flags.zf) store(0xdd70f, sp + 0x24, 1, 1);
    }
    value = read(0xdd714, body + 12);
    equal(value, invalid);
    invalid = pop(0xdd719);
    body = pop(0xdd71a);
    if (!flags.zf) {
        set_byte(1, byte(0xdd71d, sp + 0x24));
        if (test(Byte(row), 1)) {
            set_byte(1, byte(0xdd725, sp + 0x1c));
            if (!test(Byte(row), 1)) {
                data = slot(0xdd72d, 0x20);
                push(0xdd731, 1);
                push(0xdd733, data);
                push(0xdd734, value);
                call(0xdd735);
                if (!test(Byte(value), 1)) {
                    release(0x18);
                    finish(0xdd741, 12);
                    return;
                }
            }
            set_byte(0, 1);
            release(0x18);
            finish(0xdd749, 12);
            return;
        }
    }
    set_byte(0, byte(0xdd74c, sp + 0x1c));
    release(0x18);
    finish(0xdd753, 12);
}
} // namespace halo2::native_frame_damage

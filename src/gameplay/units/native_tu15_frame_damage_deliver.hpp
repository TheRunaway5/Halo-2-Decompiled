#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// DBB90. Commit recent health and shield amounts, then dispatch the
// directional impulse and notify the report consumers. Even a skipped
// impulse may leave updated attribution and direction fields.
template<class State> void Delivery<State>::deliver_report() {
    auto& [value, field, data, kind, stack, body, source, report] = gp;
    reserve(0x3c);
    value = slot(0xdbb93, 0x40);
    x[2] = real(0xdbb97, report + 0x44);
    x[0] = real(0xdbb9c, one);
    value = index(value);
    push(0xdbba9, kind);
    kind = read(0xdbbaa, objects);
    field = read(0xdbbb0, kind + object_rows);
    value *= 3;
    push(0xdbbb6, body);
    body = read(0xdbbb7, field + object_body + value * 4);
    data = read(0xdbbbb, body);
    value = read(0xdbbbe, definitions);
    data = tag(data);
    field = read(0xdbbcc, value + data + 8);
    data = tag(read(0xdbbd0, report + 8));
    value = read(0xdbbdc, value + data + 8);
    save(0xdbbe0, 12, value);
    test(byte(0xdbbe4, report + 4) & 1, 1);
    push(0xdbbe8, source);
    save(0xdbbe9, 0x14, field);
    const auto update_body = [&]() {
        if (!flags.zf && !greater(x[2], x[0])) x[2] = x[0];
        else if (!greater(x[2], real(0xdbbf9, zero))) return;
        x[1] = x[2];
        x[1] = sum(x[1], real(0xdbc05, body + 0x100));
        if (greater(x[1], x[0])) x[1] = x[0];
        write(0xdbc15, body + 0x100, x[1]);
        x[1] = real(0xdbc1d, body + 0xf8);
        x[1] = sum(x[1], x[2]);
        if (greater(x[1], x[0])) x[1] = x[0];
        write(0xdbc31, body + 0xf8, x[1]);
        store(0xdbc39, body + 0x109, 0, 1);
    };
    update_body();
    const auto update_attacker = [&]() {
        if (!test(byte(0xdbc40, report + 4) & 1, 1)) return;
        value = read(0xdbc4a, report + 0x10);
        if (equal(value, none)) return;
        push(0xdbc56, 3);
        call(0xdbc58);
        source = value;
        if (!test(source)) return;
        value = read(0xdbc67, report + 0x10);
        data = read(0xdbc6a, kind + object_rows);
        field = index(value) * 3;
        field = read(0xdbc78, data + object_body + field * 4);
        set_half(1, signed_byte(byte(0xdbc7c, field + 0x212)));
        call(0xdbc84);
        if (equal(value, none)) return;
        set_byte(1, byte(0xdbc8e, report));
        set_byte(1, flags.logic(field & 0x3f, 1));
        if (equal(Byte(field), 0x14, 1)) {
            data = slot(0xdbc98, 0x4c);
            push(0xdbc9c, data);
            call(0xdbc9d);
            x[0] = real(0xdbca2, one);
            return;
        }
        if (equal(read(0xdbcac, source + 0x13c), none)) return;
        value = read(0xdbcb5, game_options);
        if (!equal(read(0xdbcba, value + 8), 1)) return;
        set_byte(0, byte(0xdbcc0, 0x5020bc));
        if (!test(Byte(value), 1) || !equal(Byte(field), 3, 1)) return;
        x[1] = real(0xdbcce, source + 0xf0);
        x[2] = real(0xdbcd6, 0x46a0e4);
        x[1] = sum(x[1], x[0]);
        greater(x[1], x[2]);
        write(0xdbce5, source + 0xf0, x[1]);
        if (above()) write(0xdbcef, source + 0xf0, x[2]);
    };
    update_attacker();
    const auto update_shield = [&]() {
        x[2] = real(0xdbcf7, report + 0x48);
        field = flags.logic(0, 4);
        set_half(1, half(0xdbcfe, body + 0x10a));
        field = flags.right(field, 11, 4, false);
        if (test(field & 1, 1)) return;
        if (test(byte(0xdbd0d, report + 4) & 2, 1) && !greater(x[2], x[0])) x[2] = x[0];
        else if (!greater(x[2], real(0xdbd1d, zero))) return;
        x[1] = x[2];
        x[1] = sum(x[1], real(0xdbd29, body + 0xfc));
        if (greater(x[1], x[0])) x[1] = x[0];
        write(0xdbd39, body + 0xfc, x[1]);
        x[1] = real(0xdbd41, body + 0xf4);
        x[1] = sum(x[1], x[2]);
        if (!greater(x[1], x[0])) x[0] = x[1];
        write(0xdbd55, body + 0xf4, x[0]);
        store(0xdbd5d, body + 0x108, 0, 1);
    };
    update_shield();

    const auto dispatch_impulse = [&]() {
        test(kind & 0x1883);
        x[0] = local(0xdbef7, 0x10);
        for (Word i = 0; i < 3; ++i) {
            const auto pc = 0xdbefd + i * 0x10;
            x[1] = local(pc, 0x18 + i * 4);
            x[1] = product(x[1], x[0]);
            spill(pc + 10, 0x24 + i * 4, x[1]);
        }
        if (!flags.zf && !greater(x[0], real(0xdbf2f, 0x456918))) return;
        equal(source, 12);
        if (above()) return;
        value = byte(0xdbf45, 0xdc09c + source);
        switch (branch(read(0xdbf4c, 0xdc084 + value * 4), s.image)) {
        case 0xdb003:
            test(byte(0xdbf53, report + 4) & 4, 1);
            data = report + 0x24;
            push(0xdbf5a, 0);
            if (!flags.zf) {
                value = slot(0xdbf5e, 0x50);
                field = sp + 0x34;
                push(0xdbf66, field);
                push(0xdbf67, data);
                push(0xdbf68, none);
                push(0xdbf6a, value);
                call(0xdbf6b);
            } else {
                value = signed_short(half(0xdbf72, report + 0x40));
                field = sp + 0x40;
                push(0xdbf7a, field);
                field = slot(0xdbf7b, 0x54);
                push(0xdbf7f, data);
                push(0xdbf80, value);
                push(0xdbf81, field);
                call(0xdbf82);
            }
            break;
        case 0xdb039:
            kind = slot(0xdbf89, 0x4c);
            source = sp + 0x24;
            call(0xdbf91);
            break;
        case 0xdb048:
            data = slot(0xdbf98, 0x14);
            push(0xdbf9c, data);
            value = sp + 0x28;
            push(0xdbfa1, value);
            value = slot(0xdbfa2, 0x54);
            call(0xdbfa6);
            break;
        case 0xdb05d:
            data = slot(0xdbfad, 0x4c);
            field = sp + 0x24;
            push(0xdbfb5, field);
            push(0xdbfb6, data);
            call(0xdbfb7);
            break;
        case 0xdb06e:
            value = slot(0xdbfbe, 0x4c);
            push(0xdbfc2, value);
            source = sp + 0x28;
            call(0xdbfc7);
            break;
        case 0xdb07c: break;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    };

    const auto impulse = [&]() {
        field = slot(0xdbd64, 0x14);
        x[0] = real(0xdbd68, field + 0x14);
        x[1] = real(0xdbd6d, 0x46a180);
        if (!greater(x[0], x[1])) return;
        value = read(0xdbd7e, report + 4);
        if (!test((value >> 8) & 1, 1)) return;
        test((value >> 8) & 2, 1);
        data = report + 0x18;
        source = read(0xdbd90, data);
        save(0xdbd92, 0x18, source);
        source = read(0xdbd96, data + 4);
        data = read(0xdbd99, data + 8);
        save(0xdbd9c, 0x20, data);
        data = slot(0xdbda0, 0x10);
        x[0] = real(0xdbda4, data + 0x40);
        x[0] = product(x[0], real(0xdbda9, field + 0x14));
        save(0xdbdae, 0x1c, source);
        spill(0xdbdb2, 0x10, x[0]);
        if (!flags.zf || !greater(x[0], x[1])) return;
        source = signed_byte(byte(0xdbdc7, body + 0xaa));
        field = source;
        kind = flags.shift(1, Byte(field), 4);
        if (!test(kind & 0x20, 1)) {
            value = read(0xdbddc, report + 0xc);
            store(0xdbddf, body + 0xc4, value);
            field = read(0xdbde5, report + 0x10);
            store(0xdbde8, body + 0xc8, field);
            set_half(0, half(0xdbdee, report + 0x14));
            store(0xdbdf2, body + 0xc2, Half(value), 2);
        }
        if (test(kind & 3, 1)) {
            field = read(0xdbdfe, body + 0x134);
            field = flags.right(field, 19, 4, false);
            set_byte(1, flags.logic(~field & 1, 1));
            store(0xdbe0c, sp + 0xf, Byte(field), 1);
            if (flags.zf) return;
        }
        x[1] = real(0xdbe16, report + 0x34);
        if (greater(x[1], real(0xdbe1b, 0x46a0cc))) {
            test(byte(0xdbe24, data + 0x14) & 0x20, 1);
            store(0xdbe28, sp + 0x14, 1, 1);
            if (flags.zf) store(0xdbe2f, sp + 0x14, 0, 1);
        } else store(0xdbe2f, sp + 0x14, 0, 1);
        x[1] = local(0xdbe34, 0x18);
        data = read(0xdbe3a, game_options);
        equal(read(0xdbe40, data + 8), 1);
        x[1] = product(x[1], x[0]);
        spill(0xdbe48, 0x3c, x[1]);
        x[1] = local(0xdbe4e, 0x1c);
        x[1] = product(x[1], x[0]);
        spill(0xdbe58, 0x40, x[1]);
        x[1] = local(0xdbe5e, 0x20);
        x[2] = product(x[1], x[0]);
        spill(0xdbe6b, 0x44, x[2]);
        if (flags.zf) {
            set_byte(0, byte(0xdbe73, 0x5020be));
            if (test(Byte(value), 1)) {
                x[0] = product(x[0], real(0xdbe7c, 0x46a0e4));
                spill(0xdbe84, 0x10, x[0]);
            }
        }
        x[1] = sum(x[1], real(0xdbe8a, 0x44a8a0));
        value = sp + 0x18;
        spill(0xdbe96, 0x20, x[1]);
        call(0xdbe9c);
        x[1] = local(0xdbea1, 0x10);
        x[0] = local(0xdbea7, 0x18);
        x[0] = product(x[0], x[1]);
        spill(0xdbeb1, 0x30, x[0]);
        x[0] = local(0xdbeb7, 0x1c);
        x[0] = product(x[0], x[1]);
        spill(0xdbec1, 0x34, x[0]);
        x[0] = local(0xdbec7, 0x20);
        x[2] = x[0];
        x[0] = sum(x[0], real(0xdbed0, 0x456918));
        x[2] = product(x[2], x[1]);
        value = sp + 0x18;
        spill(0xdbee0, 0x38, x[2]);
        spill(0xdbee6, 0x20, x[0]);
        call(0xdbeec);
        dispatch_impulse();
    };
    impulse();
    const auto feedback = [&]() {
        field = read(0xdbfcc, game_options);
        if (equal(byte(0xdbfd2, field + 0xc), 4, 1)) return;
        value = read(0xdbfd8, report + 4);
        if (test((value >> 8) & 8, 1)) return;
        set_byte(1, byte(0xdbfe0, body + 0xaa));
        data = flags.shift(1, Byte(field), 4);
        if (!test(data & 3, 1) || !test(value & 1, 1)) return;
        call(0xdbff6);
        if (test(value)) {
            data = read(0xdbfff, report + 0xc);
            value = flags.logic(0, 4);
            set_byte(0, byte(0xdc004, report));
            field = flags.logic(0, 4);
            set_half(1, half(0xdc008, report + 0x14));
            push(0xdc00c, value);
            value = slot(0xdc00d, 0x50);
            push(0xdc011, field);
            push(0xdc012, data);
            push(0xdc013, value);
            call(0xdc014);
            push(0xdc019, value);
            call(0xdc01a);
        }
        kind = read(0xdc01f, report + 0xc);
        if (equal(kind, none)) return;
        source = read(0xdc027, 0x4f54f4);
        value = kind;
        call(0xdc02f);
        if (!test(value)) return;
        set_byte(2, byte(0xdc038, report));
        field = slot(0xdc03a, 0x4c);
        value = kind;
        call(0xdc040);
    };
    feedback();
    set_byte(1, byte(0xdc045, body + 0xaa));
    source = slot(0xdc04b, 0x4c);
    data = flags.shift(1, Byte(field), 4);
    if (test(data & 3, 1)) {
        push(0xdc05b, report);
        push(0xdc05c, source);
        call(0xdc05d);
    }
    value = read(0xdc062, report + 4);
    if (test((value >> 8) & 4, 1)) {
        push(0xdc06a, source);
        call(0xdc06b);
    }
    push(0xdc070, source);
    source = report;
    call(0xdc073);
    source = pop(0xdc078);
    body = pop(0xdc079);
    kind = pop(0xdc07a);
    release(0x3c);
    finish(0xdc07e, 4);
}
} // namespace halo2::native_frame_damage

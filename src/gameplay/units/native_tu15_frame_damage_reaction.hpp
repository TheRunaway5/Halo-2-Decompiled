#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// CBB90 evaluates an actor's ordered reaction thresholds or, for units
// without an actor definition, the unit's damage thresholds.
template<class State> void Delivery<State>::reaction_level() {
    auto& [value, field, rows, saved, stack, temp, body, result] = gp;
    field = read(0xcbb90, objects);
    rows = read(0xcbb96, field + object_rows);
    value = index(value) * 3;
    push(0xcbba1, body);
    body = read(0xcbba2, rows + object_body + value * 4);
    store(0xcbba6, result, 0);
    value = read(0xcbbac, body + 0x12c);
    bool actor = false;
    if (!equal(value, none)) {
        field = read(0xcbbb7, 0x5020c8);
        rows = read(0xcbbbd, field + object_rows);
        value = flags.product(index(value), 0x888);
        field = read(0xcbbcb, rows + value + 0x54);
        call(0xcbbcf);
        actor = test(value);
    }
    const auto level = [&]() {
        if (actor) {
            x[1] = local(0xcbbd8, 8);
            if (greater(x[1], real(0xcbbde, value + 0x24))) return 2;
            x[0] = local(0xcbbe4, 12);
            if (greater(x[0], real(0xcbbea, value + 0x28))) return 2;
            return int(greater(x[1], real(0xcbbf0, value + 0x18)) || greater(x[0], real(0xcbbf6, value + 0x1c)));
        }
        value = read(0xcbc06, body);
        field = read(0xcbc08, definitions);
        x[0] = local(0xcbc0e, 12);
        value = tag(value);
        value = read(0xcbc1c, value + field + 8);
        if (greater(x[0], real(0xcbc20, value + 0x10c))) return 2;
        if (greater(x[0], real(0xcbc29, value + 0x104))) return 1;
        x[0] = local(0xcbc32, 8);
        return int(greater(x[0], real(0xcbc38, value + 0x104)));
    }();
    if (level == 2) {
        store(0xcbbfc, result, 2);
        body = pop(0xcbc02);
        finish(0xcbc03, 8);
    } else {
        if (level) store(0xcbc41, result, 1);
        body = pop(0xcbc47);
        finish(0xcbc48, 8);
    }
}

// CBC50 chooses the reaction kind and caps it for the source unit policy.
template<class State> void Delivery<State>::reaction_kind() {
    auto& [value, field, data, fatal, stack, saved, body, result] = gp;
    push(0xcbc50, field);
    data = read(0xcbc51, objects);
    data = read(0xcbc57, data + object_rows);
    field = index(value) * 3;
    push(0xcbc65, body);
    body = read(0xcbc66, data + object_body + field * 4);
    field = read(0xcbc6a, body);
    data = read(0xcbc6c, definitions);
    field = tag(field);
    field = read(0xcbc7b, field + data + 8);
    data = flags.logic(0, 4);
    test(Byte(fatal), 1);
    save(0xcbc83, 4, data);
    const auto select = [&](Word kind, Word pc) {
        value = kind;
        body = pop(pc);
        field = pop(pc + 1);
        finish(pc + 2, 24);
    };
    if (!flags.zf) {
        set_byte(0, byte(0xcbc89, sp + 12));
        if (test(Byte(value), 1)) return select(6, 0xcbc96);
        set_byte(0, byte(0xcbc9b, sp + 16));
        if (test(Byte(value), 1)) return select(5, 0xcbca8);
        x[0] = real(0xcbcad, field + 0x114);
        if (greater(x[0], real(0xcbcb5, 0x46a0e8))) {
            x[0] = real(0xcbcbe, body + 0xf8);
            x[0] = sum(x[0], local(0xcbcc6, 0x20));
            if (greater(x[0], real(0xcbccc, field + 0x114))) return select(7, 0xcbcda);
        }
        return select(3, 0xcbce4);
    }
    set_byte(1, byte(0xcbce9, body + 0x10a));
    set_byte(1, flags.right(Byte(field), 2, 1, false));
    if (test(field & 1, 1)) return select(data, 0xcbd6f);
    data = slot(0xcbcf7, 0x20);
    field = slot(0xcbcfb, 0x1c);
    push(0xcbcff, result);
    push(0xcbd00, data);
    push(0xcbd01, field);
    result = sp + 16;
    call(0xcbd06);
    set_byte(0, byte(0xcbd0b, sp + 0x1c));
    test(Byte(value), 1);
    result = pop(0xcbd11);
    if (!flags.zf) value = 2;
    else {
        set_byte(0, byte(0xcbd1b, sp + 0x14));
        test(Byte(value), 1);
        value = slot(0xcbd21, 4);
        if (!flags.zf && !equal(value, 1) && !less()) value = 1;
    }
    data = read(0xcbd31, body + 0x134);
    data = flags.right(data, 5, 4, false);
    bool cap = test(data & 1, 1);
    if (!cap) {
        field = read(0xcbd3f, game_options);
        if (equal(read(0xcbd45, field + 8), 1)) {
            set_byte(1, byte(0xcbd4b, 0x5020bb));
            cap = test(Byte(field), 1);
        }
        if (!cap) cap = !equal(read(0xcbd55, body + 0x13c), none);
    }
    if (cap && !equal(value, 1) && !less()) return select(1, 0xcbd68);
    select(value, 0xcbd6f);
}

template<class State> void Delivery<State>::prepare_reaction() {
    auto& [value, field, report, unit, stack, body, row, definition] = gp;
    reserve(24);
    value = slot(0xcc353, 0x1c);
    push(0xcc357, unit);
    value = index(value);
    push(0xcc35d, body);
    push(0xcc35e, row);
    row = value * 3;
    value = read(0xcc362, objects);
    field = read(0xcc367, value + object_rows);
    row = flags.shift(row, 2, 4);
    body = read(0xcc36d, field + row + object_body);
    report = read(0xcc371, body);
    value = field + row;
    report = index(report);
    push(0xcc37d, definition);
    definition = read(0xcc37e, definitions);
    report = flags.shift(report, 4, 4);
    field = read(0xcc387, report + definition + 8);
    report = slot(0xcc38b, 0x38);
    save(0xcc38f, 0x24, field);
    set_byte(1, byte(0xcc393, value + 3));
    value = index(read(0xcc396, report + 8));
    set_byte(3, flags.shift(1, Byte(field), 1));
    value = flags.shift(value, 4, 4);
    definition = read(0xcc3a5, value + definition + 8);
    set_byte(0, byte(0xcc3a9, report + 4));
    set_byte(3, flags.logic(unit & 1, 1));
    definition = plus(definition, 16);
    set_byte(0, flags.logic(value & 1, 1));
    store(0xcc3b4, sp + 0x13, Byte(value), 1);
    store(0xcc3b8, sp + 0x1c, 0, 1);
    if (!flags.zf) {
        x[0] = real(0xcc3bf, definition + 0x30);
        greater(x[0], real(0xcc3c4, 0x46a110));
        store(0xcc3cb, sp + 0x20, 1, 1);
        if (flags.cf) store(0xcc3d2, sp + 0x20, 0, 1);
    } else store(0xcc3d2, sp + 0x20, 0, 1);
    if (test(Byte(value), 1)) {
        value = slot(0xcc3db, 0x2c);
        push(0xcc3df, 0xd000042);
        push(0xcc3e4, 0x7000101);
        call(0xcc3e9);
        if (test(Byte(value), 1) && test(Byte(unit), 1)) {
            value = slot(0xcc3f6, 0x2c);
            call(0xcc3fa);
            test(Byte(value), 1);
            store(0xcc401, sp + 0x1c, 1, 1);
        }
        if (flags.zf) store(0xcc408, sp + 0x1c, 0, 1);
        set_byte(0, byte(0xcc40d, sp + 0x13));
        report = slot(0xcc411, 0x38);
    }
    if (equal(half(0xcc415, definition), 3, 2) && test(Byte(unit), 1)) {
        field = read(0xcc41f, body);
        unit = read(0xcc422, definitions);
        field = tag(field);
        field = read(0xcc431, field + unit + 8);
        field = read(0xcc435, field + 0x1f0);
        field = flags.right(field, 10, 4, false);
        if (test(field & 1, 1)) {
            unit = slot(0xcc443, 0x2c);
            call(0xcc447);
            set_byte(0, byte(0xcc44c, sp + 0x13));
            report = slot(0xcc450, 0x38);
        }
    }
    field = slot(0xcc454, 0x34);
    store(0xcc458, report + 0x50, 0);
    test(byte(0xcc45f, field + 4) & 16, 1);
    store(0xcc463, sp + 0x13, 0, 1);
    store(0xcc468, sp + 0x14, 0, 1);
    store(0xcc46d, sp + 0x18, 0, 1);
    if (flags.zf && !test(byte(0xcc474, definition + 4) & 16, 1)) {
        field = read(0xcc47a, body + 0x134);
        field = flags.right(field, 19, 4, false);
        test(field & 1, 1);
    }
    if (!flags.zf) store(0xcc488, sp + 0x13, 1, 1);
    field = read(0xcc48d, objects);
    field = read(0xcc493, field + object_rows);
    row = plus(row, field);
    set_byte(1, byte(0xcc498, row + 3));
    unit = flags.shift(1, Byte(field), 4);
    bool limited = false;
    if (test(unit & 1, 1)) {
        field = read(0xcc4a7, row + object_body);
        limited = equal(byte(0xcc4aa, field + 0x3dc), 2, 1);
    }
    if (limited || test(unit & 2, 1)) store(0xcc4b8, sp + 0x14, 1, 1);
    else {
        field = slot(0xcc4bf, 0x30);
        if (test(field & 2, 1) || test((field >> 8) & 1, 1)) store(0xcc51c, sp + 0x18, 1, 1);
        else {
            if (!equal(read(0xcc4cd, body + 0x13c), none)) store(0xcc4d6, sp + 0x14, 1, 1);
            field = slot(0xcc4db, 0x24);
            field = read(0xcc4df, field + 0xbc);
            field = flags.right(field, 7, 4, false);
            if (test(field & 1, 1) && !test(byte(0xcc4ed, definition + 4) & 4, 1))
                store(0xcc4f3, sp + 0x14, 1, 1);
            field = read(0xcc4f8, body + 0x134);
            field = flags.right(field, 5, 4, false);
            if (test(field & 1, 1)) store(0xcc506, sp + 0x14, 1, 1);
            set_byte(1, byte(0xcc50b, body + 0x1f4));
            if (test(Byte(field), 1)) store(0xcc515, sp + 0x14, 1, 1);
        }
    }
    field = read(0xcc521, definition + 4);
    if (test((field >> 8) & 0x40, 1)) store(0xcc529, sp + 0x18, 1, 1);
    set_byte(1, byte(0xcc52e, sp + 0x13));
    if (!test(Byte(field), 1)) {
        x[0] = real(0xcc536, body + 0xf8);
        x[0] = sum(x[0], real(0xcc53e, report + 0x44));
        field = slot(0xcc543, 0x14);
        reserve(8);
        spill(0xcc54a, 4, x[0]);
        x[0] = real(0xcc550, body + 0xf4);
        x[0] = sum(x[0], real(0xcc558, report + 0x48));
        report = slot(0xcc55d, 0x20);
        spill(0xcc561, 0, x[0]);
        push(0xcc566, report);
        report = slot(0xcc567, 0x28);
        push(0xcc56b, field);
        field = slot(0xcc56c, 0x30);
        push(0xcc570, report);
        set_byte(3, Byte(value));
        value = slot(0xcc573, 0x40);
        push(0xcc577, field);
        call(0xcc578);
        report = slot(0xcc57d, 0x38);
        store(0xcc581, report + 0x50, value);
    }
    definition = pop(0xcc584);
    row = pop(0xcc585);
    body = pop(0xcc586);
    unit = pop(0xcc587);
    release(24);
    finish(0xcc58b, 16);
}
} // namespace halo2::native_frame_damage

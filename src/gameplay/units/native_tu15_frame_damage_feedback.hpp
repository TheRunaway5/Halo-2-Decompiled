#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// CC590. Report the same activity to player feedback, animation,
// camouflage, voice and service observers, in the original call order.
template<class State> void Delivery<State>::unit_feedback() {
    auto& [value, field, definition, unit, stack, report, body, attacker] = gp;
    reserve(0xb8);
    field = read(0xcc596, objects);
    definition = read(0xcc59c, field + object_rows);
    push(0xcc59f, unit);
    unit = slot(0xcc5a0, 0xc0);
    value = index(unit);
    push(0xcc5ae, report);
    report = slot(0xcc5af, 0xc8);
    x[0] = real(0xcc5b6, report + 0x48);
    x[0] = sum(x[0], real(0xcc5bb, report + 0x44));
    value = flags.shift(value * 3, 2, 4);
    push(0xcc5c6, body);
    body = read(0xcc5c7, definition + object_body + value);
    definition = tag(read(0xcc5cb, report + 8));
    push(0xcc5d7, attacker);
    attacker = read(0xcc5d8, definitions);
    definition = read(0xcc5de, definition + attacker + 8);
    save(0xcc5e2, 0x10, definition);
    set_byte(2, byte(0xcc5e6, report + 4));
    set_byte(2, flags.logic(definition & 1, 1));
    store(0xcc5ec, sp + 0x20, Byte(definition), 1);
    set_byte(2, byte(0xcc5f0, report + 4));
    test(Byte(definition), 1);
    save(0xcc5f5, 0x1c, body);
    spill(0xcc5f9, 0x18, x[0]);
    const auto campaign = [&]() {
        if (!flags.sf) return;
        set_bits(0xcc605, body + 0x134, 0x8000000);
        definition = read(0xcc60f, game_options);
        if (!equal(read(0xcc615, definition + 8), 1)) return;
        set_byte(2, byte(0xcc61f, 0x5020b5));
        if (!test(Byte(definition), 1)) return;
        definition = read(0xcc62d, globals);
        unit = read(0xcc633, definition + 0x100);
        if (test(unit)) {
            definition = read(0xcc63d, definition + 0x104);
            definition = plus(definition, 0x2c);
        } else definition = flags.logic(0, 4);
        definition = read(0xcc64a, definition + 0x20);
        field = read(0xcc64d, field + object_rows);
        value = read(0xcc650, field + object_body + value);
        field = read(0xcc654, value + 0xc4);
        definition = tag(definition);
        attacker = read(0xcc663, definition + attacker + 8);
        definition = read(0xcc667, value + 0xc8);
        unit = read(0xcc66d, attacker + 0x110);
        equal(unit, none);
        save(0xcc676, 0x2c, definition);
        set_half(2, half(0xcc67a, value + 0xc2));
        save(0xcc681, 0x28, field);
        store(0xcc685, sp + 0x30, Half(definition), 2);
        if (!flags.zf) {
            value = slot(0xcc690, 0xcc);
            body = sp + 0x34;
            store(0xcc69b, sp + 0xbc, datum_index, 2);
            call(0xcc6a5);
            push(0xcc6aa, unit);
            definition = sp + 0x44;
            call(0xcc6af);
            value = slot(0xcc6b4, 0x28);
            field = slot(0xcc6b8, 0x2c);
            definition = slot(0xcc6bc, 0x30);
            x[0] = real(0xcc6c0, one);
            save(0xcc6c8, 0x48, value);
            save(0xcc6cc, 0x4c, field);
            field = slot(0xcc6d0, 0xcc);
            value = sp + 0x5c;
            store(0xcc6db, sp + 0xc4, 4, 1);
            save(0xcc6e3, 0x50, definition);
            spill(0xcc6e7, 0x94, x[0]);
            call(0xcc6f0);
            value = slot(0xcc6f5, 0x34);
            field = slot(0xcc6f9, 0x38);
            definition = slot(0xcc6fd, 0x3c);
            save(0xcc701, 0x70, value);
            save(0xcc705, 0x64, value);
            push(0xcc709, none);
            value = sp + 0x44;
            push(0xcc70f, value);
            save(0xcc710, 0x7c, field);
            save(0xcc714, 0x80, definition);
            save(0xcc71b, 0x70, field);
            save(0xcc71f, 0x74, definition);
            call(0xcc723);
            body = slot(0xcc728, 0x1c);
        }
        field = read(0xcc72c, attacker + 0x128);
        definition = slot(0xcc732, 0xcc);
        x[0] = _mm_setzero_ps();
        push(0xcc73c, 0);
        push(0xcc73e, 0);
        push(0xcc740, 0);
        push(0xcc742, field);
        unit = sp + 0x38;
        call(0xcc747);
        unit = slot(0xcc74c, 0xcc);
    };
    campaign();
    const auto player_report = [&]() {
        push(0xcc753, 3);
        value = unit;
        call(0xcc757);
        if (!test(value) || equal(read(0xcc760, value + 0x13c), none)) return;
        push(0xcc769, 3);
        value = unit;
        call(0xcc76d);
        field = flags.logic(none, 4);
        if (test(value)) field = read(0xcc779, value + 0x13c);
        definition = read(0xcc77f, 0x4f54f4);
        value = read(0xcc785, definition + object_rows);
        field = flags.product(index(field), 0x21c);
        value = signed_short(half(0xcc794, value + field + 0x28));
        if (equal(value, none)) return;
        field = read(0xcc79e, report + 4);
        definition = read(0xcc7a1, report + 0x38);
        field = flags.right(field, 3, 4, false);
        field = flags.logic(field & 0xffffff01, 4);
        push(0xcc7ad, field);
        field = read(0xcc7ae, report + 0x34);
        push(0xcc7b1, definition);
        push(0xcc7b2, field);
        definition = report + 0x18;
        push(0xcc7b6, definition);
        definition = read(0xcc7b7, report + 8);
        field = report + 0xc;
        push(0xcc7bd, field);
        push(0xcc7be, definition);
        push(0xcc7bf, value);
        call(0xcc7c0);
    };
    player_report();
    x[0] = real(0xcc7c5, body + 0x100);
    x[0] = sum(x[0], real(0xcc7cd, body + 0xfc));
    x[1] = _mm_setzero_ps();
    if (greater(x[0], x[1])) {
        value = slot(0xcc7dd, 0x10);
        set_half(1, half(0xcc7e1, value + 0x12));
        definition = read(0xcc7e5, clock);
        store(0xcc7eb, body + 0x2c8, Half(field), 2);
        value = signed_short(half(0xcc7f2, definition + 2));
        x[2] = _mm_cvtsi32_ss(x[2], fp::si(value));
        x[2] = product(x[2], real(0xcc7fa, 0x449fd4));
        spill(0xcc802, 0x24, x[2]);
        s.fp.push(extended(0xcc808, sp + 0x24));
        integer(0xcc80c, 0x14);
        set_half(1, half(0xcc810, sp + 0x14));
        x[2] = real(0xcc815, body + 0x2cc);
        greater(x[2], x[0]);
        store(0xcc820, body + 0x2ca, Half(field), 2);
        if (above()) x[0] = x[2];
        write(0xcc82c, body + 0x2cc, x[0]);
        value = read(0xcc834, report + 0x10);
        if (!equal(value, none)) store(0xcc83c, body + 0x2d0, value);
    }
    const auto recent_damage = [&](Word pc) {
        x[0] = real(pc, report + 0x44);
        if (greater(x[0], x[1])) return true;
        x[0] = real(pc + 10, report + 0x48);
        return greater(x[0], x[1]);
    };
    if (recent_damage(0xcc842)) {
        definition = slot(0xcc856, 0x10);
        value = read(0xcc85a, definition + 0x30);
        push(0xcc85d, 0);
        push(0xcc85f, value);
        value = unit;
        call(0xcc862);
        x[1] = _mm_setzero_ps();
    }
    value = read(0xcc86a, report + 0x50);
    if (test(value) && !less()) {
        definition = flags.logic(0, 4);
        set_half(2, half(0xcc873, report + 0x3c));
        field = report + 0x18;
        push(0xcc87a, definition);
        push(0xcc87b, value);
        push(0xcc87c, unit);
        call(0xcc87d);
        x[1] = _mm_setzero_ps();
    }

    field = read(0xcc885, report + 0xc);
    equal(field, none);
    value = read(0xcc88b, body + 0x13c);
    if (!flags.zf && !equal(value, none)) {
        x[0] = real(0xcc898, report + 0x48);
        x[0] = sum(x[0], real(0xcc89d, report + 0x44));
        if (greater(x[0], real(0xcc8a2, zero))) {
            definition = read(0xcc8ab, report + 4);
            definition = flags.right(definition, 4, 4, false);
            definition = flags.logic(definition & 0xffffff01, 4);
            push(0xcc8b7, definition);
            call(0xcc8b8);
            x[1] = _mm_setzero_ps();
        }
    }
    value = read(0xcc8c0, report + 0xc);
    if (!equal(value, none) || !equal(read(0xcc8c8, report + 0x10), value)) {
        definition = read(0xcc8cd, report + 0x10);
        field = flags.logic(0, 4);
        set_byte(1, byte(0xcc8d2, report));
        x[0] = local(0xcc8d5, 0x18);
        push(0xcc8db, field);
        field = flags.logic(0, 4);
        set_half(1, half(0xcc8de, report + 0x14));
        push(0xcc8e2, definition);
        definition = slot(0xcc8e3, 0x28);
        push(0xcc8e7, field);
        push(0xcc8e8, value);
        value = slot(0xcc8e9, 0x20);
        field = flags.logic(0, 4);
        set_half(1, half(0xcc8ef, value + 0x12));
        push(0xcc8f3, definition);
        value = unit;
        push(0xcc8f6, field);
        call(0xcc8f7);
        x[1] = _mm_setzero_ps();
    }
    value = read(0xcc8ff, report + 4);
    if (!test(value & 0x20, 1) && (test(value & 1, 1) || recent_damage(0xcc90a))) {
        definition = read(0xcc91e, body + 0xf4);
        field = read(0xcc924, body + 0xf8);
        push(0xcc92a, definition);
        value = flags.right(value, 6, 4, false);
        push(0xcc92e, field);
        field = read(0xcc92f, report + 8);
        value = flags.logic(value & 0xffffff01, 4);
        push(0xcc937, value);
        set_byte(0, byte(0xcc938, sp + 0x2c));
        push(0xcc93c, unit);
        // The bridge publishes the live voice request after the return
        // address has been committed and before entering the voice owner.
        call(0xcc93d);
        x[1] = _mm_setzero_ps();
    }
    if (recent_damage(0xcc945)) {
        push(0xcc959, 0);
        value = unit;
        call(0xcc95d);
        x[1] = _mm_setzero_ps();
    }
    const auto notify = [&]() {
        attacker = read(0xcc965, report + 0x10);
        push(0xcc968, 3);
        value = attacker;
        call(0xcc96c);
        definition = read(0xcc971, body + 0x12c);
        field = flags.logic(none, 4);
        if (equal(definition, field) &&
            (!test(value) || equal(read(0xcc982, value + 0x12c), field))) return;
        definition = slot(0xcc98a, 0x10);
        set_half(1, half(0xcc98e, definition + 0x12));
        set_byte(0, byte(0xcc992, report));
        definition = flags.logic(0, 4);
        set_byte(2, Byte(value));
        definition = flags.logic(definition & 0x3f, 4);
        definition = plus(definition, 0xffffffe3);
        equal(definition, 9);
        if (!above()) {
            definition = byte(0xcc9a4, 0xccbc8 + definition);
            switch (branch(read(0xcc9ab, 0xccbc0 + definition * 4), s.image)) {
            case 0xcb832:
                set_byte(0, flags.logic(value & 0xc0, 1));
                if (equal(Byte(value), 0xc0, 1)) field = 9;
                break;
            case 0xcb83d: break;
            default: throw std::runtime_error("Required original solver dispatch target unavailable");
            }
        }
        set_byte(0, byte(0xcc9bd, sp + 0x20));
        if (test(Byte(value), 1)) {
            value = slot(0xcc9c5, 0x18);
            push(0xcc9c9, value);
            push(0xcc9ca, field);
            push(0xcc9cb, attacker);
            push(0xcc9cc, unit);
            call(0xcc9cd);
        } else {
            set_byte(2, byte(0xcc9d4, body + 0x10a));
            set_byte(2, flags.right(Byte(definition), 2, 1, false));
            if (test(definition & 1, 1)) return;
            definition = slot(0xcc9e2, 0x18);
            push(0xcc9e6, 0);
            value = report + 0x18;
            push(0xcc9eb, value);
            push(0xcc9ec, definition);
            push(0xcc9ed, field);
            definition = attacker;
            value = unit;
            call(0xcc9f2);
        }
        x[1] = _mm_setzero_ps();
    };
    notify();
    const auto interpolate = [&]() {
        field = read(0xcc9fa, game_options);
        set_byte(2, byte(0xcca00, field + 0xc));
        set_byte(0, 4);
        if (!equal(Byte(definition), Byte(value), 1) && !equal(read(0xcca09, body + 0x12c), none) &&
            test(byte(0xcca12, report + 4) & Byte(value), 1)) {
            definition = slot(0xcca17, 0x10);
            x[0] = real(0xcca1b, definition + 0x58);
            if (!greater(x[0], real(0xcca20, report + 0x4c))) return;
            value = definition;
            x[0] = real(0xcca28, value + 0x58);
            x[0] = _mm_sub_ss(x[0], real(0xcca2d, report + 0x4c));
            x[0] = _mm_div_ss(x[0], real(0xcca32, value + 0x58));
            x[1] = real(0xcca37, value + 0x60);
            x[1] = _mm_sub_ss(x[1], real(0xcca3c, value + 0x5c));
            x[0] = product(x[0], x[1]);
            x[0] = sum(x[0], real(0xcca45, value + 0x5c));
            value = slot(0xcca4a, 0xcc);
            attacker = report + 0x18;
            call(0xcca54);
            x[1] = _mm_setzero_ps();
            body = slot(0xcca5c, 0x1c);
            unit = slot(0xcca60, 0xcc);
        }
        definition = slot(0xcca67, 0x10);
    };
    interpolate();

    const auto timer = [&]() {
        if (equal(read(0xcca6b, body + 0x13c), none)) return;
        x[0] = real(0xcca78, definition + 0x34);
        if (!greater(x[0], x[1])) return;
        value = read(0xcca86, game_options);
        if (!equal(read(0xcca8b, value + 8), 2)) return;
        field = read(0xcca95, globals);
        value = read(0xcca9b, field + 0x134);
        x[2] = x[0];
        x[2] = product(x[2], real(0xccaa4, report + 0x34));
        greater(x[1], x[2]);
        x[0] = real(0xccaac, definition + 0x38);
        x[0] = product(x[0], real(0xccab1, report + 0x34));
        if (above()) x[2] = x[1];
        if (!greater(x[1], x[0])) {
            x[1] = real(0xccac0, one);
            greater(x[0], x[1]);
            if (!flags.cf) x[0] = x[1];
        } else x[0] = x[1];
        if (greater(x[0], real(0xccad0, body + 0x2e4))) {
            x[1] = real(0xccad9, body + 0x2e4);
            x[1] = sum(x[1], x[2]);
            greater(x[1], x[0]);
            write(0xccae8, body + 0x2e4, x[1]);
            if (above()) write(0xccaf2, body + 0x2e4, x[0]);
        }
        field = read(0xccafa, clock);
        attacker = signed_short(half(0xccb00, field + 2));
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(attacker));
        x[0] = product(x[0], real(0xccb08, definition + 0x3c));
        spill(0xccb0d, 0x14, x[0]);
        s.fp.push(extended(0xccb13, sp + 0x14));
        integer(0xccb17, 0x1c);
        definition = signed_short(half(0xccb1b, field + 2));
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(definition));
        x[0] = product(x[0], real(0xccb23, value + 0x84));
        spill(0xccb2b, 0x14, x[0]);
        s.fp.push(extended(0xccb31, sp + 0x14));
        integer(0xccb35, 0x24);
        field = signed_short(half(0xccb39, field + 2));
        x[0] = _mm_cvtsi32_ss(x[0], fp::si(field));
        x[0] = product(x[0], real(0xccb41, value + 0x88));
        spill(0xccb49, 0x14, x[0]);
        s.fp.push(extended(0xccb4f, sp + 0x14));
        integer(0xccb53, 0x18);
        value = slot(0xccb57, 0x24);
        equal(half(0xccb5b, body + 0x2e8), Half(value), 2);
        if (less()) store(0xccb64, body + 0x2e8, Half(value), 2);
        set_half(2, half(0xccb6b, sp + 0x1c));
        store(0xccb70, body + 0x2e8, flags.plus(half(0xccb70, body + 0x2e8), Half(definition), 2), 2);
        set_half(0, half(0xccb77, body + 0x2e8));
        field = slot(0xccb7e, 0x18);
        if (!equal(Half(value), Half(field), 2) && !less()) store(0xccb87, body + 0x2e8, Half(field), 2);
    };
    timer();
    set_byte(0, byte(0xccb8e, sp + 0x20));
    if (test(Byte(value), 1)) {
        value = read(0xccb96, report + 4);
        definition = signed_short(half(0xccb99, report + 0x40));
        value = flags.right(value, 10, 4, false);
        value = flags.logic(value & 0xffffff01, 4);
        push(0xccba5, value);
        push(0xccba6, 0);
        field = report + 0x18;
        push(0xccbab, field);
        push(0xccbac, definition);
        push(0xccbad, unit);
        call(0xccbae);
    }
    attacker = pop(0xccbb3);
    body = pop(0xccbb4);
    report = pop(0xccbb5);
    unit = pop(0xccbb6);
    release(0xb8);
    finish(0xccbbd, 8);
}
} // namespace halo2::native_frame_damage

#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// CBD80. Normalize the horizontal direction with the original extended
// precision square root and binary32 spill. Only an unattached biped can
// use the selected response to change its facing.
template<class State> void Delivery<State>::directional_reaction() {
    auto& [value, field, data, body, stack, row, object, reaction] = gp;
    reserve(0x24);
    value = slot(0xcbd83, 0x28);
    x[2] = _mm_setzero_ps();
    value = index(value);
    push(0xcbd8f, body);
    push(0xcbd90, row);
    row = value * 3;
    value = read(0xcbd94, objects);
    data = read(0xcbd99, value + object_rows);
    row = flags.shift(row, 2, 4);
    body = read(0xcbd9f, data + row + object_body);
    value = read(0xcbda3, body);
    data = read(0xcbda5, definitions);
    value = tag(value);
    test(field);
    value = read(0xcbdb5, value + data + 8);
    push(0xcbdb9, object);
    push(0xcbdba, reaction);
    save(0xcbdbb, 0x24, value);
    spill(0xcbdbf, 0x18, x[2]);
    store(0xcbdc5, sp + 0x13, 0, 1);
    store(0xcbdca, sp + 0x12, 0, 1);
    const auto direction = [&] {
        if (flags.zf) return;
        value = read(0xcbdd5, field + 4);
        data = read(0xcbdd8, field);
        save(0xcbdda, 0x20, value);
        s.fp.push(extended(0xcbdde, sp + 0x20));
        s.fp.st(0) = fp::mul(s.fp.st(0), extended(0xcbde2, sp + 0x20));
        save(0xcbde6, 0x1c, data);
        s.fp.push(extended(0xcbdea, sp + 0x1c));
        field = read(0xcbdee, body + 0x70);
        s.fp.st(0) = fp::mul(s.fp.st(0), extended(0xcbdf1, sp + 0x1c));
        data = read(0xcbdf5, body + 0x74);
        save(0xcbdf8, 0x2c, field);
        save(0xcbdfc, 0x30, data);
        add_extended(0xcbe00);
        at(0xcbe02);
        s.fp.st(0) = fp::root(s.fp.st(0));
        save(0xcbe04, 0x14, fp::u(fp::spill(s.fp.st(0))));
        s.fp.st(0) = std::fabs(s.fp.st(0));
        s.fp.push(extended(0xcbe0a, zero));
        at(0xcbe10);
        s.compare_and_pop(s.fp.st(1));
        s.fp.pop();
        if (above()) return;
        x[1] = local(0xcbe1a, 0x14);
        greater(x[1], x[2]);
        x[0] = real(0xcbe23, one);
        x[0] = _mm_div_ss(x[0], x[1]);
        x[3] = x[0];
        x[3] = product(x[3], local(0xcbe32, 0x1c));
        spill(0xcbe38, 0x1c, x[3]);
        x[3] = local(0xcbe3e, 0x20);
        x[3] = product(x[3], x[0]);
        spill(0xcbe48, 0x20, x[3]);
        if (!above()) return;
        value = sp + 0x2c;
        call(0xcbe54);
        if (!greater(x[0], real(0xcbe59, 0x46a0e8))) return;
        object = sp + 0x2c;
        reaction = sp + 0x1c;
        call(0xcbe6a);
        value = slot(0xcbe6f, 0x24);
        field = read(0xcbe73, value + 0xbc);
        field = flags.right(field, 9, 4, false);
        set_byte(1, flags.logic(field & 1, 1));
        spill(0xcbe7f, 0x18, x[0]);
        store(0xcbe85, sp + 0x14, Byte(field), 1);
        if (!flags.zf) return;
        set_byte(0, byte(0xcbe8b, body + 0xaa));
        if (test(Byte(value), 1) || !equal(read(0xcbe95, body + 0x14), none)) return;
        field = slot(0xcbe9b, 0x38);
        value = sp + 0x14;
        call(0xcbea3);
        if (!equal(half(0xcbea8, value), none, 2)) return;
        data = slot(0xcbeae, 0x1c);
        value = slot(0xcbeb2, 0x20);
        save(0xcbeb6, 0x2c, data);
        save(0xcbeba, 0x30, value);
        store(0xcbebe, sp + 0x13, 1, 1);
    };
    direction();
    s.fp.push(extended(0xcbec3, sp + 0x18));
    field = 2;
    s.fp.st(0) = std::fabs(s.fp.st(0));
    save(0xcbece, 0x1c, fp::u(fp::spill(s.fp.st(0))));
    s.fp.push(extended(0xcbed2, 0x46a550));
    at(0xcbed8);
    s.compare_and_pop(s.fp.st(1));
    s.fp.pop();
    if (above()) value = 3;
    else {
        x[0] = local(0xcbee5, 0x1c);
        if (greater(x[0], real(0xcbeeb, 0x46ab2c))) value = flags.logic(0, 4);
        else {
            x[0] = local(0xcbef8, 0x18);
            value = greater(x[0], real(0xcbefe, 0x46a0e8)) ? 1 : field;
        }
    }
    data = read(0xcbf0e, game_options);
    equal(read(0xcbf14, data + 8), field);
    save(0xcbf17, 0x18, value);
    if (flags.zf && equal(half(0xcbf1d, sp + 0x40), Half(field), 2)) {
        if (equal(slot(0xcbf24, 0x3c), 7)) {
            value = 1;
            save(0xcbf30, 0x18, value);
        }
    } else if (equal(half(0xcbf36, sp + 0x40), none, 2)) save(0xcbf3e, 0x40, 0);
    object = slot(0xcbf46, 0x38);
    reaction = slot(0xcbf4a, 0x3c);
    field = sp + 0x40;
    push(0xcbf52, field);
    data = sp + 0x1c;
    push(0xcbf57, data);
    data = slot(0xcbf58, 0x48);
    field = sp + 0x1a;
    push(0xcbf60, field);
    push(0xcbf61, data);
    push(0xcbf62, value);
    push(0xcbf63, object);
    field = reaction;
    call(0xcbf66);
    test(Byte(value), 1);
    store(0xcbf6d, sp + 0x40, Byte(value), 1);

    const auto can_delay = [&] {
        set_byte(0, byte(0xcbffb, sp + 0x12));
        if (!test(Byte(value), 1) || equal(slot(0xcc007, 0x3c), 6)) return false;
        value = slot(0xcc012, 0x1c);
        if (!equal(value, none)) {
            call(0xcc01b);
            if (test(Byte(value), 1)) return false;
        }
        if (!equal(object, none)) {
            value = object;
            call(0xcc02f);
            if (test(Byte(value), 1)) return false;
        }
        return true;
    };
    const auto delay = [&] {
        value = slot(0xcc03c, 0x38);
        call(0xcc040);
        x[1] = _mm_setzero_ps();
        greater(x[0], x[1]);
        if (flags.cf) {
            value = slot(0xcc04d, 0x38);
            reaction = sp + 0x3c;
            call(0xcc055);
            x[0] = local(0xcc05a, 0x3c);
            field = read(0xcc060, random_state);
            x[1] = x[0];
            x[1] = product(x[1], real(0xcc069, 0x46a13c));
            x[0] = product(x[0], real(0xcc071, 0x46a130));
            reserve(8);
            spill(0xcc07c, 4, x[1]);
            spill(0xcc082, 0, x[0]);
            call(0xcc087);
            at(0xcc08c);
            save(0xcc08c, 0x3c, fp::u(fp::spill(s.fp.st(0))));
            s.fp.pop();
            x[0] = local(0xcc090, 0x3c);
            x[1] = _mm_setzero_ps();
            reaction = slot(0xcc099, 0x14);
        }
        field = read(0xcc09d, clock);
        data = signed_short(half(0xcc0a3, field + 2));
        x[2] = _mm_cvtsi32_ss(x[2], std::bit_cast<int>(data));
        x[2] = product(x[2], x[0]);
        spill(0xcc0af, 0x3c, x[2]);
        s.fp.push(extended(0xcc0b5, sp + 0x3c));
        integer(0xcc0b9, 0x1c);
        set_byte(0, byte(0xcc0bd, sp + 0x1c));
        store(0xcc0c1, body + 0x1f5, Byte(value), 1);
        equal(Byte(value), 1, 1);
        value = signed_byte(value);
        if (flags.zf || less()) value = 1;
        store(0xcc0d3, body + 0x1f5, Byte(value), 1);
    };
    const auto update = [&] {
        value = read(0xcbfa9, objects);
        field = read(0xcbfae, value + object_rows);
        field = read(0xcbfb1, field + row + object_body);
        set_half(2, signed_byte(byte(0xcbfb5, field + 0x212)));
        equal(Half(data), none, 2);
        save(0xcbfc1, 0x1c, none);
        if (!flags.zf) {
            data = signed_short(data);
            field = read(0xcbfce, field + 0x218 + data * 4);
            save(0xcbfd5, 0x1c, field);
        }
        data = read(0xcbfd9, value + object_rows);
        row = read(0xcbfdc, data + row + object_body);
        set_half(1, signed_byte(byte(0xcbfe0, row + 0x213)));
        object = flags.logic(none, 4);
        if (!equal(Half(field), none, 2)) {
            value = signed_short(field);
            object = read(0xcbff4, row + 0x218 + value * 4);
        }
        if (can_delay()) delay();
        else {
            x[1] = _mm_setzero_ps();
            store(0xcc0de, body + 0x1f5, 0, 1);
        }
        set_byte(0, equal(half(0xcc0e5, sp + 0x18), 3, 2));
        if (test(Byte(value), 1)) set_byte_bits(0xcc0f2, reaction, 8);
        else store(0xcc0f7, reaction, flags.logic(byte(0xcc0f7, reaction) & 0xf7, 1), 1);
        set_byte(0, byte(0xcc0fa, sp + 0x40));
        if (!test(Byte(value), 1)) {
            value = signed_short(half(0xcc102, body + 0x12a));
            set_byte_bits(0xcc109, body + value + 0x6c, 1);
            set_byte_bits(0xcc10e, reaction, 4);
            value = plus(value, body);
            value = slot(0xcc113, 0x24);
            field = read(0xcc117, value + 0xbc);
            field = flags.right(field, 1, 4, false);
            set_byte(1, flags.logic(field & 1, 1));
            store(0xcc122, sp + 0x40, Byte(field), 1);
            if (!flags.zf) {
                object = slot(0xcc128, 0x38);
                value = object;
                call(0xcc12e);
                if (!test(Byte(value), 1)) {
                    push(0xcc137, object);
                    call(0xcc138);
                    x[1] = _mm_setzero_ps();
                }
                return;
            }
        }
        object = slot(0xcc142, 0x38);
    };
    const auto turn = [&] {
        set_byte(0, byte(0xcc146, sp + 0x13));
        if (!test(Byte(value), 1)) return;
        data = signed_short(half(0xcc14e, sp + 0x18));
        switch (branch(read(0xcc153, 0xcc1c8 + data * 4), s.image)) {
        case 0xcafda:
            value = slot(0xcc15a, 0x2c);
            field = slot(0xcc15e, 0x30);
            save(0xcc162, 0x24, value);
            save(0xcc166, 0x28, field);
            break;
        case 0xcafec:
            x[0] = x[1];
            x[0] = _mm_sub_ss(x[0], local(0xcc16f, 0x2c));
            x[1] = _mm_sub_ss(x[1], local(0xcc175, 0x30));
            spill(0xcc1a3, 0x24, x[0]);
            spill(0xcc1a9, 0x28, x[1]);
            break;
        case 0xcaffd:
            x[1] = _mm_sub_ss(x[1], local(0xcc17d, 0x30));
            x[0] = local(0xcc183, 0x2c);
            spill(0xcc189, 0x24, x[1]);
            spill(0xcc18f, 0x28, x[0]);
            break;
        case 0xcb017:
            x[0] = local(0xcc197, 0x30);
            x[1] = _mm_sub_ss(x[1], local(0xcc19d, 0x2c));
            spill(0xcc1a3, 0x24, x[0]);
            spill(0xcc1a9, 0x28, x[1]);
            break;
        default:
            throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        field = sp + 0x24;
        value = object;
        call(0xcc1b5);
    };
    if (!flags.zf || (equal(reaction, 3), !less())) {
        reaction = signed_short(half(0xcbf7c, body + 0x33e));
        set_byte(0, byte(0xcbf83, sp + 0x12));
        reaction = plus(reaction, body);
        test(Byte(value), 1);
        save(0xcbf8b, 0x14, reaction);
        if (!flags.zf) {
            push(0xcbf91, 0x3e08b439);
            call(0xcbf96);
            set_byte_bits(0xcbf9b, reaction, 1);
        }
        equal(slot(0xcbf9e, 0x3c), 3);
        if (less()) x[1] = _mm_setzero_ps();
        else update();
        turn();
    }
    reaction = pop(0xcc1ba);
    object = pop(0xcc1bb);
    row = pop(0xcc1bc);
    set_byte(0, flags.logic(0, 1));
    body = pop(0xcc1bf);
    release(0x24);
    finish(0xcc1c3, 12);
}
} // namespace halo2::native_frame_damage

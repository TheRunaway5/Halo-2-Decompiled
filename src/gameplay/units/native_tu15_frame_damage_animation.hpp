#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// 112620. Test the authored reaction against the current action. A model
// can supply both the main animation and a separate damage overlay.
template<class State> void Delivery<State>::play_reaction() {
    constexpr Word action = 0x600008c, alternate = 0x600008e, any = 0x7000101;
    auto& [value, kind, data, name, stack, row, animation, body] = gp;
    reserve(0x38);
    value = index(slot(0x112623, 0x3c));
    push(0x11262c, name);
    push(0x11262d, row);
    row = value * 3;
    value = read(0x112631, objects);
    data = read(0x112636, value + object_rows);
    push(0x112639, animation);
    animation = read(0x11263a, definitions);
    row = flags.shift(row, 2, 4);
    push(0x112643, body);
    body = read(0x112644, data + row + object_body);
    value = read(0x112648, body);
    data = signed_short(half(0x11264a, body + 0x33e));
    value = tag(value);
    value = read(0x112659, value + animation + 8);
    animation = signed_short(half(0x11265d, body + 0x12a));
    save(0x112664, 0x20, value);
    value = slot(0x112668, 0x58);
    store(0x11266c, value, 0, 1);
    value = read(0x11266f, 0x44aa00 + kind * 4);
    save(0x112676, 0x18, value);
    value = read(0x11267a, 0x44aa20 + kind * 4);
    save(0x112681, 0x24, value);
    value = read(0x112685, 0x44a9e0 + kind * 4);
    data = plus(data, body);
    animation = plus(animation, body);
    name = flags.logic(none, 4);
    equal(value, none);
    save(0x112696, 0x1c, data);
    store(0x11269a, sp + 0x11, 0, 1);
    store(0x11269f, sp + 0x10, 0, 1);
    if (!flags.zf) name = read(0x1126a6, 0x47c1f0 + value * 4);
    value = slot(0x1126ad, 0x18);
    const auto restrict_action = [&] {
        if (!less()) return false;
        if (equal(read(0x1126cb, animation + 0x7c), action)) {
            equal(read(0x1126d4, animation), none);
            x[0] = _mm_setzero_ps();
            if (!flags.zf && !equal(half(0x1126dc, animation + 6), none, 2)) {
                x[0] = real(0x1126e3, animation + 0x1c);
                x[0] = product(x[0], real(0x1126e8, 0x46a17c));
            }
            kind = slot(0x1126f0, 0x20);
            if (greater(x[0], real(0x1126f4, kind + 0x110))) return false;
        }
        data = slot(0x1126fd, 0x4c);
        push(0x112701, 1);
        push(0x112703, value);
        push(0x112704, data);
        call(0x112705);
        if (!test(Byte(value), 1)) return true;
        kind = slot(0x11270e, 0x4c);
        call(0x112712);
        if (test(value)) return true;
        kind = slot(0x11271b, 0x4c);
        value = sp + 0x12;
        call(0x112723);
        if (!equal(half(0x112728, value), 0, 2)) return true;
        value = read(0x11272e, objects);
        kind = read(0x112733, value + object_rows);
        set_byte(0, byte(0x112736, kind + row + 3));
        if (test(Byte(value), 1)) return false;
        value = slot(0x11273e, 0x4c);
        call(0x112742);
        return test(Byte(value), 1);
    };
    const auto compatible = [&] {
        if (!equal(name, none)) {
            kind = animation;
            value = sp + 0x28;
            call(0x11275b);
            data = slot(0x112760, 0x54);
            value = slot(0x112764, 0x50);
            push(0x112768, 0);
            push(0x11276a, 0);
            push(0x11276c, data);
            push(0x11276d, value);
            push(0x11276e, name);
            kind = sp + 0x3c;
            push(0x112773, kind);
            call(0x112774);
            if (!test(Byte(value), 1)) return false;
        }
        set_byte(0, byte(0x11277d, sp + 0x11));
        return !test(Byte(value), 1);
    };
    const auto select = [&] {
        if (!equal(value, none)) {
            equal(kind, 3);
            save(0x1126bd, 0x14, 0);
            if (restrict_action()) store(0x11274b, sp + 0x11, 1, 1);
            if (compatible()) return true;
            if (equal(name, action)) name = action - 1;
            else if (equal(name, alternate)) name = alternate - 1;
            else return false;
            data = slot(0x1127a5, 0x1c);
            save(0x1127a9, 0x18, none);
        }
        set_byte(1, byte(0x1127b1, data));
        set_byte(1, flags.right(Byte(kind), 7, 1, false));
        test(kind & 1, 1);
        value = data + 0xdc;
        save(0x1127bf, 0x14, value);
        if (flags.zf) return true;
        data = value;
        if (equal(read(0x1127c7, data), none)) return true;
        value = data;
        if (equal(half(0x1127ce, value + 6), none, 2)) return true;
        kind = data;
        data = slot(0x1127d7, 0x20);
        x[0] = real(0x1127db, kind + 0x1c);
        x[0] = product(x[0], real(0x1127e0, 0x46a17c));
        x[1] = real(0x1127e8, data + 0x108);
        greater(x[1], x[0]);
        return flags.cf;
    };
    const auto apply = [&] {
        row = slot(0x1127f9, 0x18);
        if (!equal(row, none)) {
            data = flags.logic(none, 4);
            equal(name, data);
            kind = any;
            value = flags.zf ? 2 : 14;
            if (equal(read(0x112818, body + 0x14), data) ||
                equal(half(0x11281d, body + 0x1fc), Half(data), 2)) {
                data = slot(0x112826, 0x24);
                if (!equal(data, none)) kind = data;
            }
            push(0x112831, 0);
            push(0x112833, 0);
            push(0x112835, row);
            push(0x112836, any);
            push(0x11283b, any);
            push(0x112840, kind);
            kind = slot(0x112841, 0x64);
            push(0x112845, kind);
            call(0x112846);
            store(0x11284b, sp + 0x10, Byte(value), 1);
        }
        if (equal(name, none)) return false;
        value = slot(0x112854, 0x14);
        test(value);
        kind = slot(0x11285a, 0x5c);
        if (!flags.zf) {
            data = slot(0x112860, 0x60);
            push(0x112864, data);
            data = slot(0x112865, 0x58);
            push(0x112869, kind);
            kind = slot(0x11286a, 0x58);
            push(0x11286e, data);
            push(0x11286f, kind);
            push(0x112870, name);
            push(0x112871, value);
            call(0x112872);
            if (!test(Byte(value), 1)) return false;
            kind = slot(0x11287b, 0x1c);
            set_byte_bits(0x11287f, kind, 0x80);
        } else {
            data = slot(0x112884, 0x50);
            value = slot(0x112888, 0x60);
            push(0x11288c, data);
            data = slot(0x11288d, 0x58);
            push(0x112891, name);
            push(0x112892, animation);
            call(0x112893);
        }
        return test(Byte(value), 1);
    };
    if (select() && apply()) {
        kind = slot(0x11289c, 0x58);
        body = pop(0x1128a0);
        animation = pop(0x1128a1);
        set_byte(0, 1);
        row = pop(0x1128a4);
        store(0x1128a5, kind, Byte(value), 1);
        name = pop(0x1128a7);
        release(0x38);
        finish(0x1128ab, 24);
    } else {
        set_byte(0, byte(0x1128ae, sp + 16));
        body = pop(0x1128b2);
        animation = pop(0x1128b3);
        row = pop(0x1128b4);
        name = pop(0x1128b5);
        release(0x38);
        finish(0x1128b9, 24);
    }
}

// 11F650. Clamp the dot product for the original x87 arc-cosine
// service. Keep the intermediate stack store even when overwritten.
template<class State> void Delivery<State>::signed_angle() {
    const auto& first_vector = gp[6];
    const auto& second_vector = gp[7];
    push(0x11f650, gp[1]);
    x[0] = real(0x11f651, second_vector);
    x[1] = real(0x11f655, first_vector + 4);
    x[1] = product(x[1], real(0x11f65a, second_vector + 4));
    x[0] = product(x[0], real(0x11f65f, first_vector));
    x[0] = sum(x[0], x[1]);
    x[1] = real(0x11f667, 0x46a0dc);
    bool save_dot = true;
    if (greater(x[1], x[0])) x[0] = x[1];
    else {
        x[2] = real(0x11f679, one);
        if (greater(x[0], x[2])) x[0] = x[2];
        else if (greater(x[1], x[0])) {
            spill(0x11f690, 0, x[1]);
            save_dot = false;
        } else {
            greater(x[0], x[2]);
            spill(0x11f69a, 0, x[2]);
            save_dot = !above();
        }
    }
    if (save_dot) spill(0x11f6a1, 0, x[0]);
    s.fp.push(extended(0x11f6a6, sp));
    call(0x11f6a9);
    x[1] = real(0x11f6ae, first_vector + 4);
    x[0] = real(0x11f6b3, first_vector);
    x[0] = product(x[0], real(0x11f6b7, second_vector + 4));
    x[1] = product(x[1], real(0x11f6bc, second_vector));
    x[1] = _mm_sub_ss(x[1], x[0]);
    x[0] = _mm_setzero_ps();
    at(0x11f6c7);
    save(0x11f6c7, 0, fp::u(fp::spill(s.fp.st(0))));
    s.fp.pop();
    greater(x[0], x[1]);
    x[0] = _mm_sub_ss(x[0], local(0x11f6cd, 0));
    if (!above()) x[0] = local(0x11f6d4, 0);
    gp[1] = pop(0x11f6d9);
    finish(0x11f6da);
}
} // namespace halo2::native_frame_damage

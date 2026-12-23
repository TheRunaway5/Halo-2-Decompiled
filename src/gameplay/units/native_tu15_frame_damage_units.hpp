#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// D2B60 selects the first non-propagating ancestor. D2BD0 enumerates
// units attached directly or by an enabled intermediate node.
template<class State> void Delivery<State>::begin_units() {
    auto& [value, index_word, parent, iterator, stack, body, rows, handle] = gp;
    push(0xd2b60, index_word);
    push(0xd2b61, body);
    push(0xd2b62, rows);
    push(0xd2b63, handle);
    handle = value;
    value = read(0xd2b66, objects);
    rows = read(0xd2b6b, value + object_rows);
    for (;;) {
        value = index(handle);
        index_word = value * 3;
        body = read(0xd2b78, rows + object_body + index_word * 4);
        parent = read(0xd2b7c, body + 0x14);
        if (equal(parent, none)) break;
        value = read(0xd2b84, body + 4);
        value = flags.right(value, 26, 4, false);
        if (!test(value & 1, 1)) break;
        value = index(parent);
        index_word = value * 3;
        value = read(0xd2b98, rows + object_body + index_word * 4);
        index_word = 1;
        save(0xd2ba1, 12, index_word);
        set_byte(1, byte(0xd2ba5, value + 0xaa));
        value = slot(0xd2bab, 12);
        value = flags.shift(value, Byte(index_word), 4);
        if (!test(value & 3, 1)) break;
        handle = parent;
    }
    store(0xd2bb9, iterator, handle);
    store(0xd2bbb, iterator + 4, handle);
    parent = read(0xd2bbe, body + 0x10);
    handle = pop(0xd2bc1);
    rows = pop(0xd2bc2);
    store(0xd2bc3, iterator + 8, parent);
    body = pop(0xd2bc6);
    index_word = pop(0xd2bc7);
    finish(0xd2bc8);
}

template<class State> void Delivery<State>::next_unit() {
    auto& [value, field, iterator, pool, stack, rows, body, handle] = gp;
    push(0xd2bd0, field);
    value = read(0xd2bd1, iterator);
    equal(value, read(0xd2bd3, iterator + 4));
    push(0xd2bd6, pool);
    pool = read(0xd2bd7, objects);
    push(0xd2bdd, rows);
    push(0xd2bde, body);
    push(0xd2bdf, handle);
    store(0xd2be0, sp + 0x13, 0, 1);
    const auto unit = [&](Word pc) {
        handle = read(pc, iterator + 8);
        field = index(handle);
        value = field * 3;
        field = read(pc + 0xe, pool + object_rows);
        body = read(pc + 0x11, field + object_body + value * 4);
        value = read(pc + 0x15, body + 0xc);
        store(pc + 0x18, iterator + 8, value);
        set_byte(1, byte(pc + 0x1b, body + 0xaa));
        value = flags.shift(1, Byte(field), 4);
        return test(value & 3, 1);
    };
    const auto next_parent = [&](Word pc) {
        do {
            field = index(body) * 3;
            handle = read(pc + 11, rows + object_body + field * 4);
            set_byte(1, byte(pc + 15, handle + 0xaa));
            value = flags.shift(1, Byte(field), 4);
            if (test(value & 3, 1)) {
                field = read(pc + 0x20, handle + 4);
                field = flags.right(field, 26, 4, false);
                if (test(field & 1, 1)) return;
            }
            body = read(pc + 0x2b, handle + 0xc);
        } while (!equal(body, none));
    };
    const auto install_parent = [&](Word pc) {
        store(pc, iterator + 4, body);
        if (!flags.zf) {
            field = read(pc + 5, pool + object_rows);
            body = index(body);
            value = body * 3;
            value = read(pc + 0x11, field + object_body + value * 4);
            field = read(pc + 0x15, value + 0x10);
            store(pc + 0x18, iterator + 8, field);
        }
    };
    if (flags.zf) {
        bool direct = false;
        if (!equal(read(0xd2beb, iterator + 8), none)) {
            do {
                if (unit(0xd2bf1)) {
                    store(0xd2d76, iterator + 0x10, handle);
                    set_half(1, half(0xd2d79, body + 0x1fc));
                    store(0xd2d80, iterator + 0x14, Half(field), 2);
                    value = read(0xd2d84, body + 0x14);
                    store(0xd2d87, sp + 0x13, 1, 1);
                    store(0xd2d8c, iterator + 0xc, value);
                    direct = true;
                    break;
                }
            } while (!equal(read(0xd2c21, iterator + 8), none));
        }
        if (!direct) {
            field = read(0xd2c27, iterator);
            rows = read(0xd2c29, pool + object_rows);
            field = index(field) * 3;
            value = read(0xd2c35, rows + object_body + field * 4);
            body = read(0xd2c39, value + 0x10);
            if (!equal(body, none)) next_parent(0xd2c41);
            equal(body, none);
            install_parent(0xd2c77);
        }
    }
    bool have_result = false;
    value = read(0xd2c92, iterator + 4);
    if (!equal(read(0xd2c95, iterator), value)) {
        handle = flags.logic(none, 4);
        if (!equal(value, handle)) {
            do {
                if (!equal(read(0xd2ca8, iterator + 8), handle)) {
                    do {
                        if (unit(0xd2cb0)) {
                            store(0xd2d94, iterator + 0x10, handle);
                            set_half(1, half(0xd2d97, body + 0x1fc));
                            handle = pop(0xd2d9e);
                            store(0xd2d9f, iterator + 0x14, Half(field), 2);
                            field = read(0xd2da3, body + 0x14);
                            body = pop(0xd2da6);
                            rows = pop(0xd2da7);
                            set_byte(0, 1);
                            store(0xd2daa, iterator + 0xc, field);
                            pool = pop(0xd2dad);
                            field = pop(0xd2dae);
                            finish(0xd2daf);
                            return;
                        }
                        value = read(0xd2ce0, iterator + 8);
                        handle = flags.logic(none, 4);
                    } while (!equal(value, handle));
                }
                set_byte(0, byte(0xd2cea, sp + 0x13));
                if (test(Byte(value), 1)) { have_result = true; break; }
                field = read(0xd2cf2, iterator + 4);
                rows = read(0xd2cf5, pool + object_rows);
                field = index(field) * 3;
                value = read(0xd2d01, rows + object_body + field * 4);
                body = read(0xd2d05, value + 0xc);
                if (!equal(body, handle)) next_parent(0xd2d10);
                handle = flags.logic(none, 4);
                equal(body, handle);
                install_parent(0xd2d48);
            } while (!equal(read(0xd2d63, iterator + 4), handle));
        }
    }
    if (!have_result) set_byte(0, byte(0xd2d6c, sp + 0x13));
    handle = pop(0xd2d70);
    body = pop(0xd2d71);
    rows = pop(0xd2d72);
    pool = pop(0xd2d73);
    field = pop(0xd2d74);
    finish(0xd2d75);
}

template<class State> void Delivery<State>::player_scale() {
    auto& [value, attacker, rows, saved, stack, caller, offset, target] = gp;
    push(0x160900, attacker);
    x[0] = real(0x160901, one);
    push(0x160909, target);
    target = value;
    value = read(0x16090c, 0x4f63b8);
    rows = read(0x160911, value + 0xc14);
    value = read(0x160917, 0x56dfa0 + rows * 4);
    const auto modifier = [&]() {
        equal(value, 3);
        if (above()) return;
        switch (branch(read(0x160961, 0x160a4c + value * 4), s.image)) {
        case 0x15f588: x[0] = real(0x160968, 0x46a13c); break;
        case 0x15f592: x[0] = real(0x160972, 0x46a0cc); break;
        case 0x15f59c: x[0] = real(0x16097c, 0x46a130); break;
        case 0x15f5aa: return;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        spill(0x160984, 8, x[0]);
    };
    const auto scale = [&](Word pc, Word factor) {
        x[0] = local(pc, 8);
        x[0] = product(x[0], real(pc + 6, factor));
        spill(pc + 14, 8, x[0]);
    };
    const auto compare_teams = [&]() {
        if (equal(target, none)) return true;
        push(0x160993, 2);
        push(0x160995, attacker);
        call(0x160996);
        if (test(Byte(value), 1)) scale(0x16099f, 0x449fd4);
        push(0x1609b3, 3);
        push(0x1609b5, target);
        call(0x1609b6);
        if (test(Byte(value), 1)) scale(0x1609bf, 0x46a0cc);
        attacker = read(0x1609d3, 0x4f54f4);
        rows = read(0x1609d9, attacker + object_rows);
        target = index(target);
        value = flags.product(target, 0x21c);
        target = read(0x1609ea, value + rows + 0x194);
        if (test(target) && !less()) scale(0x1609f5, 0x46a178);
        rows = read(0x160a09, game_options);
        rows = read(0x160a0f, rows + 0x184);
        rows = flags.right(rows, 7, 4, false);
        if (test(rows & 1, 1)) return true;
        attacker = read(0x160a1d, attacker + object_rows);
        set_half(0, signed_byte(byte(0x160a20, value + attacker + 0xc0)));
        set_half(1, signed_byte(byte(0x160a29, offset + attacker + 0xc0)));
        push(0x160a32, value);
        push(0x160a33, attacker);
        call(0x160a34);
        test(Byte(value), 1);
        x[0] = _mm_setzero_ps();
        return !flags.zf;
    };
    if (test(value) && !equal(attacker, target)) {
        equal(attacker, none);
        spill(0x160931, 4, x[0]);
        if (!flags.zf) {
            value = read(0x16093d, 0x4f54f4);
            rows = read(0x160942, value + object_rows);
            push(0x160945, offset);
            offset = flags.product(index(attacker), 0x21c);
            value = signed_byte(byte(0x160954, rows + offset + 0xc1));
            modifier();
            if (compare_teams()) x[0] = local(0x160a40, 8);
            offset = pop(0x160a46);
        }
    }
    target = pop(0x160a47);
    attacker = pop(0x160a48);
    finish(0x160a49);
}
} // namespace halo2::native_frame_damage

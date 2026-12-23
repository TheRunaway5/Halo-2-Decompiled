#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// The object datum selects a 12-byte header. B1C30 multiplies the masked
// index by three before the scaled body-pointer load. Keep that register
// value and the AND flags on a failed header read.
template<class State> void Delivery<State>::object_event() {
    auto& event = gp[0];
    auto& argument = gp[1];
    auto& rows = gp[2];
    argument = read(0xb1c30, objects);
    rows = read(0xb1c36, argument + object_rows);
    event = index(event) * (object_stride / 4);
    event = read(0xb1c41, rows + event * 4 + object_body);
    event = read(0xb1c45, event + 0xd4);
    if (!equal(event, none)) {
        argument = slot(0xb1c50, 4);
        push(0xb1c54, argument);
        push(0xb1c55, event);
        call(0xb1c56);
    }
    finish(0xb1c5b, 4);
}

// Only AL and DL change. The byte comparison determines all arithmetic
// flags before the return-address read, including on the equal branch.
template<class State> void Delivery<State>::deferred_session() {
    gp[1] = read(0x13b360, game_options);
    const auto mode = byte(0x13b366, gp[1] + 0xc);
    set_byte(2, mode);
    set_byte(0, equal(mode, 4, 1));
    finish(0x13b372);
}

// TU1.5 25980 returns the scaled high word of the updated generator in ST0.
// Preserve the stack spill and reload, even for callers aliasing the seed.
template<class State> void Delivery<State>::random() {
    auto& value = gp[0];
    auto& seed = gp[1];
    push(0x25980, seed);
    value = read(0x25981, seed);
    value = flags.plus(flags.product(value, 1664525), 1013904223, 4);
    store(0x2598e, seed, value);
    value = flags.right(value, 16, 4, false);
    test(value);
    save(0x25995, 0, value);
    s.fp.push(static_cast<long double>(fp::si(slot(0x25998, 0))));
    if (less()) s.fp.st(0) = fp::add(s.fp.st(0), extended(0x2599d, unsigned_bias));
    s.fp.st(0) = fp::mul(s.fp.st(0), extended(0x259a3, random_scale));
    seed = pop(0x259a9);
    finish(0x259aa);
}

// TU1.5 1F19D0 remaps the requested parameter in campaign only, and
// separately dispatches multiplayer or unmapped override requests.
template<class State> void Delivery<State>::difficulty() {
    auto& mode = gp[0];
    auto& team = gp[1];
    auto& options = gp[2];
    auto& level = gp[6];
    auto& parameter = gp[7];
    options = read(0x1f19d0, game_options);
    push(0x1f19d6, level);
    push(0x1f19d7, parameter);
    parameter = mode;
    mode = read(0x1f19da, options + 8);
    if (equal(mode, 1)) set_half(6, half(0x1f19e2, options + 0x132));
    else level = 1;
    bool use_normal = equal(mode, 2);
    if (!use_normal && equal(mode, 1) && !equal(Half(team), none, 2)) {
        test(Half(team), 2);
        if (!less()) {
            equal(Half(team), 16, 2);
            if (less()) {
                mode = read(0x1f1a1b, 0x5020c4);
                options = signed_short(team);
                mode = flags.plus(mode, 0xc4, 4);
                options = flags.plus(options, 16, 4);
                push(0x1f1a2b, mode);
                call(0x1f1a2c);
                set_byte(0, flags.minus(0, Byte(mode), 1));
                set_byte(0, flags.borrow(Byte(mode), Byte(mode), 1));
                set_byte(0, flags.increment(Byte(mode), 1, false));
                if (flags.zf) {
                    team = signed_short(parameter);
                    set_half(0, half(0x1f1a3c, 0x450210 + team * 2));
                    use_normal = equal(Half(mode), datum_index, 2);
                    if (!use_normal) parameter = mode;
                }
            }
        }
    }
    if (use_normal) {
        level = 1;
        push(0x1f19fa, parameter);
        team = level;
        call(0x1f19fd);
        parameter = pop(0x1f1a02);
        level = pop(0x1f1a03);
        finish(0x1f1a04);
    } else {
        push(0x1f1a4c, parameter);
        team = level;
        call(0x1f1a4f);
        parameter = pop(0x1f1a54);
        level = pop(0x1f1a55);
        finish(0x1f1a56);
    }
}

// TU1.5 D8270 and D82D0 share the same field order and dispatch sites.
template<class State> template<bool Shield> void Delivery<State>::maximum() {
    auto& body = gp[0];
    auto& mode = gp[1];
    auto& rows = gp[2];
    push(first, mode);
    mode = read(first + 1, objects);
    rows = read(first + 7, mode + object_rows);
    set_byte(1, byte(first + 0xa, sp + 8));
    body = index(body);
    test(Byte(mode), 1);
    body *= 3;
    body = read(first + 0x18, rows + object_body + body * 4);
    x[0] = real(first + 0x1c, body + (Shield ? 0xe8 : 0xe4));
    write(first + 0x24, sp, x[0]);
    if (flags.zf) {
        set_byte(1, byte(first + 0x2b, body + 0xaa));
        rows = flags.shift(1, Byte(mode), 4);
        if (test(rows & 3, 1)) {
            body = signed_short(half(first + 0x3d, body + 0x138));
            mode = body;
            body = Shield ? 2 : 1;
            call(first + 0x4b);
            x[0] = product(x[0], real(first + 0x50, sp));
        }
    }
    mode = pop(first + 0x55);
    finish(first + 0x56, 4);
}

// TU1.5 213CD0 keeps the upper half of the response table address in EAX.
template<class State> void Delivery<State>::response_index() {
    auto& result = gp[0];
    auto& table = gp[1];
    auto& response = gp[2];
    auto& count = gp[6];
    table = read(0x213cd0, globals);
    result = flags.logic(none, 4);
    if (test(table)) {
        push(0x213cdd, count);
        count = read(0x213cde, table + 0xc8);
        if (test(count) && !less()) {
            table = read(0x213ce8, table + 0xcc);
            table = read(0x213cee, table + 0x64);
            if (!equal(table, none)) {
                count = read(0x213cf6, definitions);
                table = tag(table);
                table = read(0x213d05, count + table + 8);
                if (test(table)) {
                    test(Half(response), 2);
                    if (!less()) {
                        count = read(0x213d12, table + 0x24);
                        response = signed_short(response);
                        equal(response, count);
                        if (less()) {
                            result = read(0x213d1c, table + 0x28);
                            set_half(0, half(0x213d1f, result + response * 4));
                        }
                    }
                }
            }
        }
        count = pop(0x213d23);
    }
    finish(0x213d24);
}
} // namespace halo2::native_frame_damage

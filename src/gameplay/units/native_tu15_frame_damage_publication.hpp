#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// B2320. Only the event-enabled game mode publishes the 56-byte record.
// Keep the two-stage lower and upper clamps. Their unordered comparisons
// and repeated field reads are visible to observers and to fault handling.
template<class State> void Delivery<State>::publish_event() {
    auto& [value, kind, data, definition, stack, owner_id, report, object] = gp;
    value = read(0xb2320, game_options);
    value = signed_byte(byte(0xb2325, value + 12));
    reserve(0x40);
    equal(value, 4);
    const auto eligible = [&] {
        if (less()) return false;
        if (!equal(value, 5) && !less()) return false;
        value = flags.minus(value, 2, 4);
        if (flags.zf) return false;
        value = flags.minus(value, 2, 4);
        return !flags.zf;
    };
    const auto affected = [&] {
        if (!test(kind) && !test((value >> 8) & 8, 1)) return false;
        value = slot(0xb23c2, 12);
        x[0] = real(0xb23c6, value + 0x40);
        x[0] = product(x[0], real(0xb23cb, object + 0x14));
        if (greater(x[0], real(0xb23d0, zero))) return true;
        if (test(kind)) {
            set_byte(1, byte(0xb23dd, data + 0x10a));
            set_byte(1, flags.right(Byte(kind), 2, 1, false));
            if (!test(kind & 1, 1)) {
                x[1] = real(0xb23eb, report + 0x44);
                x[0] = _mm_setzero_ps();
                if (greater(x[1], x[0])) return true;
                x[1] = real(0xb23f8, report + 0x48);
                if (greater(x[1], x[0])) return true;
            }
        }
        if (equal(owner_id, none)) return false;
        value = read(0xb240b, report + 12);
        return !equal(value, none) && !equal(value, owner_id);
    };
    const auto publish = [&] {
        if (!affected()) return;
        object = slot(0xb241f, 0x50);
        kind = object;
        call(0xb2425);
        if (equal(value, none)) return;
        save(0xb2433, 12, object);
        object = read(0xb2437, report + 16);
        if (!equal(object, none)) {
            push(0xb243f, none);
            value = object;
            call(0xb2443);
            test(value);
            save(0xb244a, 16, object);
        }
        if (flags.zf) save(0xb2450, 16, none);
        set_half(2, half(0xb2458, report + 12));
        value = flags.logic(0, 4);
        kind = 14;
        object = sp + 0x14;
        transfer(0xb2467);
        value = report + 0x18;
        kind = read(0xb246c, value);
        store(0xb246e, sp + 0x1c, Half(data), 2);
        data = read(0xb2473, value + 4);
        value = read(0xb2476, value + 8);
        save(0xb2479, 0x28, value);
        value = sp + 0x20;
        save(0xb2481, 0x14, definition);
        save(0xb2485, 0x20, kind);
        save(0xb2489, 0x24, data);
        call(0xb248d);
        if (greater(x[0], real(0xb2492, zero))) store(0xb249b, sp + 0x1e, 1, 1);
        x[0] = _mm_setzero_ps();
        greater(x[0], real(0xb24a3, report + 0x34));
        x[1] = real(0xb24a7, 0x46a11c);
        if (above()) spill(0xb24b1, 0x2c, x[0]);
        else {
            x[2] = real(0xb24b9, report + 0x34);
            if (greater(x[2], x[1])) spill(0xb24c3, 0x2c, x[1]);
            else {
                x[2] = real(0xb24cb, report + 0x34);
                spill(0xb24d0, 0x2c, x[2]);
            }
        }
        if (greater(x[0], real(0xb24d6, report + 0x38))) spill(0xb24dc, 0x30, x[0]);
        else {
            x[2] = real(0xb24e4, report + 0x38);
            if (!greater(x[2], x[1])) x[1] = x[2];
            spill(0xb24f1, 0x30, x[1]);
        }
        greater(x[0], real(0xb24f7, report + 0x44));
        kind = read(0xb24fb, report + 4);
        data = read(0xb24fe, report + 0x50);
        save(0xb2501, 0x34, kind);
        save(0xb2505, 0x44, data);
        if (above()) spill(0xb250b, 0x3c, x[0]);
        else {
            x[2] = real(0xb2513, report + 0x44);
            x[1] = real(0xb2518, 0x44a498);
            if (!greater(x[2], x[1])) x[1] = x[2];
            spill(0xb2528, 0x3c, x[1]);
        }
        if (!greater(x[0], real(0xb252e, report + 0x48))) {
            x[1] = real(0xb2534, report + 0x48);
            x[0] = real(0xb2539, 0x46a0e4);
            if (!greater(x[1], x[0])) x[0] = x[1];
        }
        set_half(0, half(0xb2549, report + 0x3c));
        set_half(1, half(0xb254d, report + 0x40));
        set_byte(2, byte(0xb2551, report));
        store(0xb2553, sp + 0x40, Half(value), 2);
        value = read(0xb2558, 0x4db5fc);
        push(0xb255d, value);
        store(0xb255e, sp + 0x46, Half(kind), 2);
        kind = sp + 0x18;
        push(0xb2567, kind);
        push(0xb2568, 0x38);
        store(0xb256a, sp + 0x54, Byte(data), 1);
        data = sp + 0x18;
        push(0xb2572, data);
        push(0xb2573, 2);
        push(0xb2575, 0);
        value = flags.logic(none, 4);
        spill(0xb257a, 0x50, x[0]);
        call(0xb2580);
    };
    if (eligible()) {
        value = slot(0xb2350, 0x44);
        data = read(0xb2354, objects);
        value = index(value);
        kind = value * 3;
        value = read(0xb2362, data + object_rows);
        data = read(0xb2365, value + kind * 4 + object_body);
        value += kind * 4;
        kind = read(0xb236c, definitions);
        push(0xb2372, definition);
        definition = read(0xb2373, report + 8);
        push(0xb2376, owner_id);
        push(0xb2377, object);
        object = index(read(0xb2378, data));
        owner_id = index(definition);
        object = flags.shift(object, 4, 4);
        object = read(0xb238b, object + kind + 8);
        owner_id = flags.shift(owner_id, 4, 4);
        kind = read(0xb2392, kind + owner_id + 8);
        save(0xb2396, 12, kind);
        kind = byte(0xb239a, value + 3);
        value = flags.shift(1, Byte(kind), 4);
        owner_id = flags.logic(none, 4);
        kind = flags.logic(value & 3, 4);
        if (!flags.zf) owner_id = read(0xb23af, data + 0x13c);
        publish();
        object = pop(0xb2585);
        owner_id = pop(0xb2586);
        definition = pop(0xb2587);
    }
    release(0x40);
    finish(0xb258b, 4);
}
} // namespace halo2::native_frame_damage

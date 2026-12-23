#pragma once
#include "gameplay/units/native_tu15_frame_damage_boundary.hpp"

namespace halo2::native_frame_damage {

// DE1D0. First accumulate region masks. Splitting a physical model takes
// a snapshot of its motion before changing its regions, then applies the
// saved motion to each detached object and finally to its original owner.
template<class State> void Delivery<State>::detach() {
    constexpr Word physics_models = 0x52be5c, motion_offset = 0xe8;
    auto& [value, region, data, pending, stack, body, object, count] = gp;
    value = 0x13e0;
    call(0xde1d5); // stack probe also allocates the frame
    region = read(0xde1da, objects);
    data = read(0xde1e0, region + object_rows);
    region = read(0xde1e3, definitions);
    push(0xde1e9, pending);
    push(0xde1ea, body);
    push(0xde1eb, object);
    object = slot(0xde1ec, 0x13f0);
    value = flags.shift(index(object) * 3, 2, 4);
    body = read(0xde200, data + value + object_body);
    save(0xde204, 16, value);
    value = tag(read(0xde208, body));
    data = read(0xde213, value + region + 8);
    push(0xde217, count);
    region = object;
    save(0xde21a, 0x18, data);
    call(0xde21e);
    if (test(value)) {
        value = read(0xde227, value + 0xe0);
        region = flags.logic(0, 4);
        if (test(value) && !less()) {
            count = half(0xde233, sp + 0x13f8);
            do {
                data = flags.shift(1, Byte(region), 4);
                if (test(data & count)) {
                    pending = flags.shift(1, Byte(region), 4);
                    set_half_bits(0xde252, body + 0xe0, pending);
                }
                pending = half(0xde259, sp + 0x13fc);
                if (test(data & pending)) {
                    data = flags.shift(1, Byte(region), 4);
                    set_half_bits(0xde26c, body + 0xe2, data);
                }
                region = increase(region);
                equal(region, value);
            } while (less());
        }
    }
    value = object;
    call(0xde27a);
    push(0xde27f, value);
    push(0xde280, object);
    call(0xde281);
    save(0xde286, 0x20, value);
    value = slot(0xde28a, 0x18);

    const auto mark_regions = [&] {
        data = read(0xde2dd, objects);
        value = read(0xde2e3, data + object_rows);
        region = slot(0xde2e6, 0x14);
        value = read(0xde2ea, value + region + object_body);
        pending = signed_short(half(0xde2ee, value + 0x11a));
        region = signed_short(half(0xde2f5, value + 0x118));
        pending = plus(pending, value);
        // Signed /10. Preserve both halves of the reciprocal multiply
        // until the first possible fault, including negative lengths.
        const auto scaled = std::int64_t(0x66666667) * std::bit_cast<std::int32_t>(region);
        value = Word(scaled);
        data = Word(scaled >> 34);
        count = plus(data >> 31, data);
        region = flags.logic(0, 4);
        test(count);
        save(0xde313, 16, 0);
        save(0xde31b, 0x14, count);
        if (flags.zf || less()) return false;
        value = pending + count * 2 + 2;
        do {
            if (!equal(byte(0xde330, pending + region), 0xff, 1)) {
                object = slot(0xde336, 0x20);
                data = flags.shift(1, Byte(region), 4);
                if (!test(object & data)) {
                    object = slot(0xde345, 16);
                    store(0xde349, pending + region, 0xff, 1);
                    object = flags.logic(object | data, 4);
                    store(0xde34f, value - 2, 0xff, 1);
                    store(0xde353, value - 1, 0, 1);
                    store(0xde357, value, 0, 1);
                    store(0xde35a, value + 2, none);
                    save(0xde361, 16, object);
                }
                object = slot(0xde365, 0x13f4);
            }
            region = increase(region);
            value = plus(value, 8);
            equal(region, count);
        } while (less());
        pending = slot(0xde374, 16);
        if (!test(pending) || less()) return false;
        data = slot(0xde380, 0x18);
        return !equal(read(0xde384, data + 0x40), none);
    };
    const auto create_piece = [&] {
        value = flags.logic(none, 4);
        region = flags.logic(0, 4);
        do {
            data = flags.shift(1, Byte(region), 4);
            if (test(pending & data)) {
                value = region;
                break;
            }
            region = increase(region);
            equal(region, count);
        } while (less());
        push(0xde3b9, value);
        push(0xde3ba, object);
        call(0xde3bb);
        count = value;
        value = slot(0xde3c2, 0x18);
        region = read(0xde3c6, value + 0x40);
        push(0xde3c9, 0);
        push(0xde3cb, object);
        count = ~count;
        pending = flags.logic(pending & count, 4);
        push(0xde3d0, region);
        object = sp + 0x30;
        save(0xde3d5, 0x1c, pending);
        call(0xde3d9);
        value = read(0xde3de, body + 0x2c);
        data = read(0xde3e1, body + 0x28);
        pending = slot(0xde3e4, 0x13f4);
        save(0xde3eb, 0xe4, value);
        object = sp + 0x40;
        value = pending;
        save(0xde3f8, 0xe0, data);
        store(0xde3ff, sp + 0xdc, 1, 1);
        call(0xde407);
        value = body + 0x7c;
        region = read(0xde40f, value);
        data = read(0xde411, value + 4);
        value = read(0xde414, value + 8);
        save(0xde417, 0x60, value);
        save(0xde41b, 0x58, region);
        value = body + 0x70;
        region = read(0xde422, value);
        save(0xde424, 0x5c, data);
        data = read(0xde428, value + 4);
        value = read(0xde42b, value + 8);
        save(0xde42e, 0x4c, region);
        region = sp + 0x70;
        save(0xde436, 0x54, value);
        push(0xde43a, region);
        region = sp + 0x68;
        value = pending;
        save(0xde441, 0x54, data);
        call(0xde445);
        set_half(2, half(0xde44a, body + 0xe0));
        set_half(0, half(0xde451, body + 0xe2));
        region = sp + 0x24;
        push(0xde45c, region);
        save(0xde45d, 0xd4, count);
        store(0xde464, sp + 0xd8, Half(data), 2);
        store(0xde46c, sp + 0xda, Half(value), 2);
        call(0xde474);
        if (equal(value, none)) return;
        value = index(value);
        data = value * 3;
        value = read(0xde486, objects);
        region = read(0xde48b, value + object_rows);
        value = read(0xde48e, region + data * 4 + object_body);
        value = read(0xde492, value + 0xb4);
        if (equal(value, none)) return;
        value = index(value);
        count = value * 5;
        value = read(0xde4a5, physics_models);
        region = read(0xde4aa, value + 0x44);
        data = sp + motion_offset;
        count = flags.shift(count, 5, 4);
        push(0xde4b7, data);
        count = plus(count, region);
        call(0xde4ba);
    };
    const auto rebuild = [&] {
        if (equal(read(0xde28e, value + 0x38), none)) return;
        value = read(0xde298, body + 0xb4);
        if (equal(value, none)) return;
        region = read(0xde2a7, physics_models);
        data = read(0xde2ad, region + 0x44);
        value = index(value);
        count = flags.shift(value * 5, 5, 4);
        count = plus(count, data);
        push(0xde2bd, count);
        pending = sp + motion_offset + 4;
        save(0xde2c5, 0x20, count);
        call(0xde2c9);
        if (!equal(half(0xde2ce, sp + 0x13f8), 0, 2)) {
            if (mark_regions()) {
                for (;;) {
                    create_piece();
                    value = slot(0xde4bf, 16);
                    test(value);
                    object = slot(0xde4c5, 0x13f4);
                    if (flags.zf) break;
                    count = slot(0xde390, 0x14);
                    pending = slot(0xde394, 16);
                }
            }
            count = slot(0xde4d2, 0x1c);
        }
        push(0xde4d6, 0);
        push(0xde4d8, object);
        call(0xde4d9);
        region = sp + motion_offset;
        push(0xde4e5, region);
        call(0xde4e6);
    };
    rebuild();
    count = pop(0xde4eb);
    object = pop(0xde4ec);
    body = pop(0xde4ed);
    pending = pop(0xde4ee);
    release(0x13e0);
    finish(0xde4f5, 12);
}
} // namespace halo2::native_frame_damage

#pragma once

namespace halo2::native_frame_world_factory {

// 3212C0. Publish the base header before the final island methods.
// The body bank and constraint bank each start with one inline slot.
template<class State> void Factory<State>::initialize_island() {
    auto &[island, zero, data, saved, stack, frame, world, inline_bank] = gp;
    island = zero;
    data = read(0x3212c2, stack + 4);
    zero = flags.logic(0, 4);
    for (Word i = 0; i < 5; ++i) store(0x3212c8 + 3 * i, island + 8 + 4 * i, zero);
    store(0x3212d7, island + 28, 0x41d92c);
    store(0x3212de, island + 32, data);
    store(0x3212e1, island, 0x41f080);
    store(0x3212e7, island + 28, 0x41f074);
    store(0x3212ee, island + 40, Byte(zero), 1);
    low(2, 1);
    store(0x3212f3, island + 41, Byte(data), 1);
    store(0x3212f6, island + 44, Byte(zero), 1);
    store(0x3212f9, island + 48, Byte(data), 1);
    store(0x3212fc, island + 52, zero);
    store(0x3212ff, island + 56, zero);
    store(0x321302, island + 64, zero);
    store(0x321305, island + 68, 0x80000001);
    data = island + 72;
    store(0x32130f, island + 60, data);
    store(0x321312, island + 76, zero);
    store(0x321315, island + 80, zero);
    data = 0x80000000;
    store(0x32131d, island + 84, data);
    store(0x321320, island + 92, zero);
    store(0x321323, island + 96, 0x80000001);
    push(0x32132a, inline_bank);
    inline_bank = island + 100;
    store(0x32132e, island + 88, inline_bank);
    for (Word i = 0; i < 4; ++i) {
        const Word site = i < 2 ? 0x321331 + i * 9 : 0x321343 + (i - 2) * 18;
        const Word record = island + 104 + i * 12;
        store(site, record, zero);
        store(site + (i < 2 ? 3 : 6), record + 4, zero);
        store(site + (i < 2 ? 6 : 12), record + 8, data);
    }
    store(0x321367, island + 168, none);
    store(0x321371, island + 172, Half(zero), 2);
    store(0x321378, island + 174, Byte(zero), 1);
    inline_bank = pop(0x32137e);
    finish(0x32137f, 4);
}

// 320DE0. The motion property is obtained after recording the new
// island index. The island vtable is captured before the motion call.
template<class State> void Factory<State>::attach_entity() {
    auto &[value, size, data, body, stack, frame, bank, island] = gp;
    push(0x320de0, body);
    body = read(0x320de1, stack + 8);
    push(0x320de5, bank);
    push(0x320de6, island);
    island = size;
    bank = island + 60;
    store(0x320dec, body + 68, island);
    value = read(0x320def, bank + 8);
    size = read(0x320df2, bank + 4);
    value = flags.logic(value & 0x7fffffff, 4);
    if (equal(size, value)) {
        push(0x320dfe, 4);
        push(0x320e00, bank);
        call(0x320e01, 0x320e06);
        stack = flags.plus(stack, 8, 4);
    }
    size = read(0x320e09, bank + 4);
    data = read(0x320e0c, bank);
    store(0x320e0e, data + 4 * size, body);
    store(0x320e11, bank + 4, flags.increment(read(0x320e11, bank + 4), 4, false));
    value = read(0x320e14, island + 64);
    size = read(0x320e17, body + 60);
    value = flags.increment(value, 4, true);
    store(0x320e1b, body + 88, value);
    data = read(0x320e1e, size);
    bank = read(0x320e20, island);
    call(0x320e22, 0x320e25, read(0x320e22, data + 20));
    push(0x320e25, value);
    size = island;
    call(0x320e28, 0x320e2b, read(0x320e28, bank + 16));
    island = pop(0x320e2b);
    bank = pop(0x320e2c);
    body = pop(0x320e2d);
    finish(0x320e2e, 4);
}

// 3221A0 / 322280. Notify in reverse registration order, then compact
// the holes left by removals. Each callback can resize or replace the bank.
template<class State> template<Word entry> void Factory<State>::added() {
    static_assert(entry == 0x3221a0 || entry == 0x322280);
    constexpr Word field = entry == 0x3221a0 ? 72 : 84;
    constexpr Word slot = entry == 0x3221a0 ? 12 : 8;
    auto &[data, item, index, object, stack, frame, world, cursor] = gp;
    push(entry, object);
    push(entry + 1, world);
    world = read(entry + 2, stack + 12);
    push(entry + 6, cursor);
    cursor = read(entry + 7, world + field + 4);
    cursor = flags.increment(cursor, 4, true);
    if (!flags.sf) {
        object = read(entry + 13, stack + 20);
        do {
            data = read(entry + 17, world + field);
            item = read(entry + 20, data + cursor * 4);
            if (test(item)) {
                index = read(entry + 27, item);
                push(entry + 29, object);
                call(entry + 30, entry + 33, read(entry + 30, index + slot));
            }
            cursor = flags.increment(cursor, 4, true);
        } while (!flags.sf);
    }
    index = read(entry + 36, world + field + 4);
    index = flags.increment(index, 4, true);
    while (!flags.sf) {
        data = read(entry + 48, world + field);
        if (equal(read(entry + 51, data + index * 4), 0)) {
            object = read(entry + 57, world + field + 4);
            object = flags.increment(object, 4, true);
            item = object;
            flags.minus(index, item, 4);
            store(entry + 65, world + field + 4, object);
            data = index;
            while (less()) {
                item = read(entry + 80, world + field);
                cursor = read(entry + 83, item + 4 + data * 4);
                item += data * 4;
                store(entry + 90, item, cursor);
                item = read(entry + 92, world + field + 4);
                data = flags.increment(data, 4, false);
                flags.minus(data, item, 4);
            }
        }
        index = flags.increment(index, 4, true);
    }
    cursor = pop(entry + 103);
    world = pop(entry + 104);
    object = pop(entry + 105);
    finish(entry + 106);
}

// 316950. A dynamic body in a world without islands joins the first
// shared island. A world with islands initializes one for each body,
// and attaches the body before publishing that island in the main array.
template<class State> void Factory<State>::assign_island() {
    auto &[value, target, data, island, stack, body, world, array] = gp;
    value = read(0x316950, s.fs_base);
    push(0x316956, none);
    push(0x316958, 0x37f366);
    push(0x31695d, value);
    store(0x31695e, s.fs_base, stack);
    push(0x316965, island);
    push(0x316966, body);
    body = read(0x316967, stack + 24);
    low(0, byte(0x31696b, body + 64));
    test(Byte(value), 1);
    push(0x316970, world);
    world = target;
    push(0x316973, array);
    store(0x316974, body + 8, world);
    if (!flags.zf) target = read(0x316979, world + 44);
    else {
        low(0, byte(0x316981, world + 0x23c));
        if (test(Byte(value), 1)) {
            target = read(0x31698f, 0x48c938);
            value = read(0x316995, target);
            push(0x316997, 0x2d);
            push(0x316999, 0xb0);
            call(0x31699e, 0x3169a1, read(0x31699e, value + 16));
            store(0x3169a1, value + 4, 0xb0, 2);
            store(0x3169a7, stack + 32, value);
            push(0x3169ab, world);
            target = value;
            store(0x3169ae, stack + 28, 0);
            call(0x3169b6, 0x3169bb);
            target = read(0x3169bb, world + 12);
            array = value;
            store(0x3169c0, array + 36, target);
            push(0x3169c3, body);
            target = array;
            store(0x3169c6, stack + 28, none);
            call(0x3169ce, 0x3169d3);
            data = read(0x3169d3, world + 16);
            value = read(0x3169d6, world + 12);
            world = flags.plus(world, 8, 4);
            data = flags.logic(data & 0x7fffffff, 4);
            if (equal(value, data)) {
                push(0x3169e6, 4);
                push(0x3169e8, world);
                call(0x3169e9, 0x3169ee);
                stack = flags.plus(stack, 8, 4);
            }
            value = read(0x3169f1, world + 4);
            target = read(0x3169f4, world);
            store(0x3169f6, target + value * 4, array);
            store(0x3169f9, world + 4, flags.increment(read(0x3169f9, world + 4), 4, false));
            target = read(0x3169fc, stack + 16);
            store(0x316a00, s.fs_base, target);
            array = pop(0x316a07);
            world = pop(0x316a08);
            body = pop(0x316a09);
            island = pop(0x316a0a);
            stack = flags.plus(stack, 12, 4);
            return finish(0x316a0e, 4);
        }
        value = read(0x316a11, world + 12);
        if (!test(value)) {
            target = read(0x316a18, 0x48c938);
            data = read(0x316a1e, target);
            push(0x316a20, 0x2d);
            push(0x316a22, 0xb0);
            call(0x316a27, 0x316a2a, read(0x316a27, data + 16));
            store(0x316a2a, value + 4, 0xb0, 2);
            store(0x316a30, stack + 32, value);
            push(0x316a34, world);
            target = value;
            store(0x316a37, stack + 28, 1);
            call(0x316a3f, 0x316a44);
            island = value;
            value = read(0x316a46, world + 12);
            array = world + 8;
            store(0x316a4c, island + 36, value);
            target = read(0x316a4f, array + 8);
            value = read(0x316a52, array + 4);
            target = flags.logic(target & 0x7fffffff, 4);
            flags.minus(value, target, 4);
            store(0x316a5d, stack + 24, none);
            if (flags.zf) {
                push(0x316a67, 4);
                push(0x316a69, array);
                call(0x316a6a, 0x316a6f);
                stack = flags.plus(stack, 8, 4);
            }
            data = read(0x316a72, array + 4);
            value = read(0x316a75, array);
            store(0x316a77, value + data * 4, island);
            store(0x316a7a, array + 4, flags.increment(read(0x316a7a, array + 4), 4, false));
        }
        target = read(0x316a7d, world + 8);
        target = read(0x316a80, target);
    }
    push(0x316a82, body);
    call(0x316a83, 0x316a88);
    target = read(0x316a88, stack + 16);
    array = pop(0x316a8c);
    world = pop(0x316a8d);
    body = pop(0x316a8e);
    store(0x316a8f, s.fs_base, target);
    island = pop(0x316a96);
    stack = flags.plus(stack, 12, 4);
    finish(0x316a9a, 4);
}

} // namespace halo2::native_frame_world_factory

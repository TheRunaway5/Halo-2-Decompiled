#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {
struct DeathUnit : Boundary<fp::WorldState> {
    void release_unit();
    void detach();
    void release_inventory();
    void notify_action(bool first);
    void clear_actions();

    // Each notification reuses the same stack record and clears all
    // eight words in order before writing its type.
    void reset_action(Word pc, Word zero) {
        for (Word i = 0; i != 7; ++i) save(pc + i * 4, 20 + i * 4, zero);
    }
};

// CCF40. Player, controller and object services can update the unit,
// so all handles after callbacks are refetched at the original sites.
inline void DeathUnit::release_unit() {
    auto& [value, field, data, saved, stack, unit, row, handle] = gp;
    reserve(0x24);
    push(0xccf43, saved);
    push(0xccf44, unit);
    push(0xccf45, row);
    push(0xccf46, handle);
    handle = slot(0xccf47, 56);
    value = index(handle);
    row = value * 3;
    value = read(0xccf55, objects);
    field = read(0xccf5a, value + 0x44);
    row = flags.shift(row, 2, 4);
    unit = read(0xccf60, field + row + 8);
    set_byte(1, byte(0xccf64, unit + 0xaa));
    data = flags.shift(1, Byte(field), 4);
    save(0xccf71, 16, row);
    if (test(data & 1, 1)) {
        value = slot(0xccf7a, 68);
        field = slot(0xccf7e, 60);
        push(0xccf82, value);
        value = slot(0xccf83, 68);
        push(0xccf87, field);
        field = handle;
        call(0xccf8a);
    }
    detach();
    release_inventory();
    set_byte(0, byte(0xcd1d4, unit + 0x1f5));
    bool publish = !test(Byte(value), 1);
    if (!publish) {
        set_byte(0, byte(0xcd1de, sp + 72));
        publish = test(Byte(value), 1);
    }
    if (publish) {
        notify_action(true);
        notify_action(false);
    }
    clear_actions();
    value = handle;
    call(0xcd3c8);
    handle = pop(0xcd3cd);
    row = pop(0xcd3ce);
    unit = pop(0xcd3cf);
    saved = pop(0xcd3d0);
    release(0x24);
    finish(0xcd3d4, 20);
}

inline void DeathUnit::detach() {
    auto& [value, field, data, state, stack, unit, row, handle] = gp;
    value = read(0xccf8f, unit + 0x13c);
    state = flags.logic(none, 4);
    if (!equal(value, state)) {
        value = read(0xccf9c, unit + 0x134);
        x[0] = _mm_setzero_ps();
        value = flags.logic(value & 0xdfffffff, 4);
        store(0xccfaa, unit + 0x134, value);
        store(0xccfb0, unit + 0x264, 0);
        store(0xccfb8, unit + 0x2bc, 0, 1);
        store(0xccfbf, unit + 0x2be, 0, 2);
    }
    data = read(0xccfc8, 0x51df54);
    value = signed_half(half(0xccfce, data + 2));
    value = flags.shift(value * 5, 1, 4);
    push(0xccfd7, value);
    push(0xccfd8, 1);
    value = handle;
    call(0xccfdc);
    field = read(0xccfe1, unit + 0x13c);
    if (!equal(field, state)) {
        data = read(0xccfeb, 0x4f54f4);
        value = flags.product(index(field), 0x21c);
        value = plus(value, read(0xccffe, data + 0x44));
        push(0xcd001, field);
        data = read(0xcd002, value + 0x2c);
        store(0xcd005, value + 0x30, data);
        call(0xcd008);
        call(0xcd00d);
        state = flags.logic(none, 4);
    }
    if (!equal(read(0xcd015, unit + 0x130), state)) {
        data = handle;
        call(0xcd01f);
    }
    value = read(0xcd024, unit + 0x12c);
    if (!equal(value, state)) {
        data = read(0xcd02e, 0x5020c8);
        data = read(0xcd034, data + 0x44);
        field = flags.product(index(value), 0x888);
        set_half(1, half(0xcd045, field + data + 0x30));
        push(0xcd04a, value);
        store(0xcd04b, unit + 0x25a, Half(field), 2);
        call(0xcd052);
        store(0xcd057, unit + 0x12c, state);
    }
    data = read(0xcd05d, 0x51df54);
    value = read(0xcd063, data + 8);
    x[0] = sse::scalar(read(0xcd066, 0x46a0d0));
    store(0xcd06e, unit + 0x2e0, value);
    state = read(0xcd074, unit + 0x134);
    state = flags.logic(state & ~2u, 4);
    value = handle;
    store(0xcd07f, unit + 0x134, state);
    call(0xcd085);
    field = read(0xcd08a, objects);
    store(0xcd090, unit + 0x148, 0);
    data = read(0xcd09a, field + 0x44);
    field = read(0xcd09d, data + row + 8);
    value = signed_half(half(0xcd0a1, field + 0x342));
    value = plus(value, field);
    set_half(0, half(0xcd0aa, value + 12));
    test(Half(value), 2);
    if (positive()) {
        equal(Half(value), 15, 2);
        if (less()) {
            value = handle;
            call(0xcd0bb);
        }
    }
}

inline void DeathUnit::release_inventory() {
    auto& [value, field, item, hand, stack, unit, row, handle] = gp;
    hand = flags.logic(0, 4);
    do {
        if (!equal(byte(0xcd0c2, unit + 0x212 + hand), 0xff, 1)) {
            value = read(0xcd0cc, objects);
            field = read(0xcd0d1, value + 0x44);
            value = read(0xcd0d4, field + row + 8);
            set_half(1, signed_byte(byte(0xcd0d8, value + 0x212 + hand)));
            item = flags.logic(none, 4);
            equal(Half(field), none, 2);
            store(0xcd0e8, sp + 68, 0, 2);
            if (!flags.zf) {
                item = signed_half(field);
                item = read(0xcd0f4, value + 0x218 + item * 4);
            }
            value = slot(0xcd0fb, 68);
            push(0xcd0ff, 0);
            push(0xcd101, value);
            push(0xcd102, item);
            call(0xcd103);
        }
        hand = increment(hand);
        equal(hand, 2);
    } while (less());
    field = read(0xcd10e, objects);
    item = read(0xcd114, field + 0x44);
    value = read(0xcd117, item + row + 8);
    item = read(0xcd11b, value + 0x134);
    value = plus(value, 0x134);
    item = flags.logic(item & 0xffdfffff, 4);
    store(0xcd12c, value, item);
    field = read(0xcd12e, unit + 0x14);
    value = flags.logic(none, 4);
    if (!equal(field, value)) {
        if (!equal(half(0xcd138, unit + 0x1fc), Half(value), 2)) {
            value = flags.logic(0, 4);
            reset_action(0xcd143, value);
            save(0xcd15f, 48, value);
            value = slot(0xcd163, 56);
            handle = sp + 20;
            save(0xcd16b, 20, 0x1e);
            call(0xcd173);
            handle = slot(0xcd178, 56);
        } else {
            value = handle;
            call(0xcd180);
        }
    }
    value = handle;
    call(0xcd187);
    field = read(0xcd18c, objects);
    item = read(0xcd192, field + 0x44);
    handle = read(0xcd195, item + row + 8);
    field = read(0xcd199, handle + 0x238);
    if (!equal(field, none)) {
        value = read(0xcd1a4, 0x4f3218);
        if (!equal(byte(0xcd1a9, value + 12), 4, 1)) {
            hand = slot(0xcd1af, 56);
            value = flags.logic(0, 4);
            row = field;
            call(0xcd1b7);
            row = slot(0xcd1bc, 16);
            store(0xcd1c0, handle + 0x238, none);
        }
    }
    handle = slot(0xcd1ca, 56);
    push(0xcd1ce, handle);
    call(0xcd1cf);
}

// CD1EA and CD28E. Each callback receives the action descriptor by
// address. The second notification must observe changes made by the first.
inline void DeathUnit::notify_action(bool first) {
    auto& [value, field, data, service, stack, unit, row, handle] = gp;
    service = first ? read(0xcd1ea, 0x473d74) : read(0xcd28e, 0x473d4c);
    auto& zero = first ? field : data;
    zero = flags.logic(0, 4);
    reset_action(first ? 0xcd1f2 : 0xcd296, zero);
    value = handle;
    save(first ? 0xcd210 : 0xcd2b4, 48, zero);
    save(first ? 0xcd214 : 0xcd2b8, 20, first ? 0x13 : 9);
    call(first ? 0xcd21c : 0xcd2c0);
    auto& descriptor = first ? data : value;
    descriptor = sp + 20;
    push(first ? 0xcd225 : 0xcd2c9, descriptor);
    push(first ? 0xcd226 : 0xcd2ca, handle);
    const Word site = first ? 0xcd227 : 0xcd2cb;
    call(site, read(site, service), 2);
    equal(handle, none);
    store(first ? 0xcd22c : 0xcd2d0, sp + 72, Byte(value), 1);
    if (flags.zf) return;
    if (first) {
        value = read(0xcd232, objects);
        field = read(0xcd237, value + 0x44);
        value = read(0xcd23a, field + row + 8);
        value = read(0xcd23e, value + 0x13c);
        if (equal(value, none)) return;
        data = read(0xcd249, 0x4f54f4);
        service = read(0xcd24f, data + 0x44);
        value = flags.product(index(value), 0x21c);
        value = plus(value, service);
        set_half(0, half(0xcd25f, value + 0x28));
        if (equal(Half(value), 0xffff, 2)) return;
        field = slot(0xcd269, 72);
        data = slot(0xcd26d, 20);
        value = flags.product(signed_half(value), 0x1b0);
        push(0xcd27a, field);
        field = read(0xcd27b, 0x52be64);
        push(0xcd281, data);
        value += 0x150 + field;
        call(0xcd289);
    } else {
        field = read(0xcd2d6, objects);
        data = read(0xcd2dc, field + 0x44);
        value = read(0xcd2df, data + row + 8);
        value = read(0xcd2e3, value + 0x13c);
        if (equal(value, none)) return;
        field = read(0xcd2ee, 0x4f54f4);
        data = read(0xcd2f4, field + 0x44);
        value = flags.product(index(value), 0x21c);
        value = plus(value, data);
        set_half(0, half(0xcd304, value + 0x28));
        if (equal(Half(value), 0xffff, 2)) return;
        data = slot(0xcd30e, 72);
        field = slot(0xcd312, 20);
        push(0xcd316, data);
        data = signed_half(value);
        value = read(0xcd31a, 0x52be64);
        data = flags.product(data, 0x1b0);
        push(0xcd325, field);
        value += 0x150 + data;
        call(0xcd32d);
    }
}

// CD332. A service may replace the table or the extension offset. Retain
// each independent lookup and the last read-modify-write observation.
inline void DeathUnit::clear_actions() {
    auto& [target, pool, rows, bits, stack, extension, row, handle] = gp;
    pool = read(0xcd332, objects);
    rows = read(0xcd338, pool + 0x44);
    target = read(0xcd33b, rows + row + 8);
    extension = signed_half(half(0xcd33f, target + 0x346));
    extension = plus(extension, target);
    target = read(0xcd348, 0x473d90);
    target = read(0xcd34d, target + 12);
    if (test(target)) {
        push(0xcd354, 0x1a);
        push(0xcd356, handle);
        call(0xcd357, target, 2);
    }
    bits = read(0xcd359, extension + 4);
    pool = read(0xcd35c, objects);
    bits = flags.logic(bits & 0xfbffffff, 4);
    store(0xcd368, extension + 4, bits);
    rows = read(0xcd36b, pool + 0x44);
    target = read(0xcd36e, rows + row + 8);
    extension = signed_half(half(0xcd372, target + 0x346));
    extension = plus(extension, target);
    target = read(0xcd37b, 0x473d94);
    target = read(0xcd380, target + 12);
    if (test(target)) {
        push(0xcd387, 0x1b);
        push(0xcd389, handle);
        call(0xcd38a, target, 2);
    }
    bits = read(0xcd38c, extension + 4);
    pool = read(0xcd38f, objects);
    bits = flags.logic(bits & 0xf7ffffff, 4);
    store(0xcd39b, extension + 4, bits);
    rows = read(0xcd39e, pool + 0x44);
    row = read(0xcd3a1, rows + row + 8);
    bits = signed_half(half(0xcd3a5, row + 0x346));
    target = read(0xcd3ac, 0x473d80);
    target = read(0xcd3b1, target + 12);
    bits = plus(bits, row);
    if (test(target)) {
        push(0xcd3ba, 0x16);
        push(0xcd3bc, handle);
        call(0xcd3bd, target, 2);
    }
    const Word current = read(0xcd3bf, bits + 4);
    store(0xcd3bf, bits + 4, flags.logic(current & 0xffbfffff, 4));
}
} // namespace halo2::native_frame_callbacks

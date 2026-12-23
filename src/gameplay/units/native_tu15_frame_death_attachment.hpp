#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {
struct DeathAttachment : Boundary<fp::WorldState> {
    void create();
    void resolve();
    void world_vectors();
    void local_vectors();
};

// C2437. Preserve the word-at-a-time copies, including sequential aliasing
// when a service provided storage overlapping one of the source vectors.
inline void DeathAttachment::world_vectors() {
    auto& [value, data, dest, position, stack, normal, node, direction] = gp;
    value = position;
    data = read(0xc2439, value);
    dest = node + 0x84;
    store(0xc2441, dest, data);
    data = read(0xc2443, value + 4);
    store(0xc2446, dest + 4, data);
    value = read(0xc2449, value + 8);
    store(0xc244c, dest + 8, value);
    constexpr Word loads[]{0xc244f, 0xc245f, 0xc2471};
    constexpr Word adds[]{0xc2453, 0xc2464, 0xc2476};
    constexpr Word stores[]{0xc2457, 0xc2469, 0xc247b};
    for (Word i = 0; i != 3; ++i) {
        x[0] = sse::scalar(read(loads[i], position + 4 * i));
        x[0] = sse::scalar(sse::add(sse::bits(x[0]), read(adds[i], direction + 4 * i)));
        store(stores[i], node + 0x90 + 4 * i, sse::bits(x[0]));
    }
    dest = read(0xc2483, direction);
    data = node + 0xac;
    store(0xc248b, data, dest);
    value = read(0xc248d, direction + 4);
    store(0xc2490, data + 4, value);
    dest = read(0xc2493, direction + 8);
    store(0xc2496, data + 8, dest);
    data = read(0xc2499, normal);
    value = node + 0xb8;
    store(0xc24a2, value, data);
    dest = read(0xc24a4, normal + 4);
    store(0xc24a7, value + 4, dest);
    data = read(0xc24aa, normal + 8);
    store(0xc24ad, value + 8, data);
    value = flags.logic(none, 4);
    store(0xc24b3, node + 0x58, value);
    store(0xc24b6, node + 0x5c, Half(value), 2);
}

// C24BC. Attached vectors remain in local space. Mark the parent object
// only after its datum and node index have been published.
inline void DeathAttachment::local_vectors() {
    auto& [parent, data, dest, position, stack, normal, node, direction] = gp;
    parent = index(parent);
    dest = parent * 3;
    parent = read(0xc24c4, objects);
    data = read(0xc24c9, parent + 0x44);
    parent = read(0xc24cc, data + dest * 4 + 8);
    const auto copy = [&](Word pc, Word source, Word offset) {
        data = read(pc, source);
        dest = node + offset;
        store(pc + 5, dest, data);
        data = read(pc + 7, source + 4);
        store(pc + 10, dest + 4, data);
        data = read(pc + 13, source + 8);
        store(pc + 16, dest + 8, data);
    };
    copy(0xc24d0, position, 0x60);
    copy(0xc24e3, direction, 0x6c);
    // The EBP-based load is one byte longer than the first two.
    data = read(0xc24f6, normal);
    dest = node + 0x78;
    store(0xc24fc, dest, data);
    data = read(0xc24fe, normal + 4);
    store(0xc2501, dest + 4, data);
    data = read(0xc2504, normal + 8);
    store(0xc2507, dest + 8, data);
    set_half(1, half(0xc250a, sp + 20));
    dest = slot(0xc250f, 16);
    store(0xc2513, node + 0x5c, Half(data), 2);
    store(0xc2517, node + 0x58, dest);
    const Word state = read(0xc251a, parent + 4);
    store(0xc251a, parent + 4, flags.logic(state | 0x40, 4));
}

inline void DeathAttachment::create() {
    auto& [value, data, pool, position, stack, normal, node, direction] = gp;
    pool = read(0xc2380, 0x4ecbdc);
    push(0xc2386, normal);
    normal = slot(0xc2387, 20);
    call(0xc238b);
    equal(value, none);
    save(0xc2393, 20, value);
    if (!flags.zf) {
        data = slot(0xc239d, 8);
        push(0xc23a1, node);
        node = value;
        value = read(0xc23a4, pool + 0x44);
        pool = read(0xc23a7, definitions);
        node = flags.product(index(node), 0x110);
        node = plus(node, value);
        value = tag(data);
        value = read(0xc23c5, value + pool + 8);
        pool = flags.logic(0, 4);
        store(0xc23cb, node + 4, data);
        data = read(0xc23ce, 0x51df54);
        store(0xc23d4, node + 2, Half(pool), 2);
        data = read(0xc23d8, data + 8);
        store(0xc23db, node + 0x14, data);
        data = flags.logic(none, 4);
        store(0xc23e1, node + 0x50, pool);
        store(0xc23e4, node + 0x56, Half(pool), 2);
        pool = 1;
        store(0xc23ed, node + 8, data);
        store(0xc23f0, node + 0x4c, data);
        store(0xc23f3, node + 0x54, Half(data), 2);
        store(0xc23f7, node + 0xd0, sse::bits(x[0]));
        store(0xc23ff, node + 0xcc, sse::bits(x[0]));
        store(0xc2407, node + 2, Half(pool), 2);
        x[0] = sse::scalar(read(0xc240b, value + 0xb0));
        flags.scalar_compare(x[0], sse::scalar(read(0xc2413, 0x46a0e8)), false);
        if (flags.cf || flags.zf) store(0xc2424, node + 2, Half(pool), 2);
        else store(0xc241c, node + 2, 0x11, 2);
        value = slot(0xc2428, 16);
        equal(value, data);
        store(0xc242e, node + 16, data);
        if (flags.zf) world_vectors();
        else local_vectors();
        pool = slot(0xc251e, 24);
        push(0xc2522, pool);
        call(0xc2523);
        value = read(0xc2528, 0x4ecbd8);
        value = flags.increment(value, 4, true);
        store(0xc252e, node + 12, value);
        value = slot(0xc2531, 24);
        store(0xc2535, node + 0x10c, none);
        node = pop(0xc253f);
    }
    normal = pop(0xc2540);
    finish(0xc2541, 16);
}

inline void DeathAttachment::resolve() {
    auto& [value, source, dest, handle, stack, frame, node, local] = gp;
    value = read(0xc4c80, 0x4ecbdc);
    source = read(0xc4c85, value + 0x44);
    reserve(0x7c);
    push(0xc4c8b, node);
    node = flags.product(index(handle), 0x110);
    push(0xc4c9a, local);
    local = sp + 8;
    value = handle;
    node = plus(node, source);
    call(0xc4ca3);
    if (equal(half(0xc4ca8, sp + 8), 0, 2)) {
        source = node + 0x18;
        value = read(0xc4cb3, source);
        dest = node + 0x28;
        store(0xc4cb8, dest, value);
        value = read(0xc4cba, source + 4);
        source = read(0xc4cbd, source + 8);
        store(0xc4cc0, dest + 4, value);
        store(0xc4cc3, dest + 8, source);
        dest = read(0xc4cc6, node + 0x24);
        local = pop(0xc4cc9);
        store(0xc4cca, node + 0x34, dest);
        node = pop(0xc4ccd);
        release(0x7c);
        finish(0xc4cd1);
        return;
    }
    value = sp + 8;
    push(0xc4cd6, value);
    dest = handle;
    call(0xc4cd9);
    if (test(Byte(value), 1)) {
        source = node + 0x34;
        push(0xc4ce5, source);
        node = plus(node, 0x28);
        push(0xc4ce9, node);
        push(0xc4cea, 8);
        dest = sp + 20;
        push(0xc4cf0, dest);
        call(0xc4cf1);
        local = pop(0xc4cf6);
        node = pop(0xc4cf7);
        release(0x7c);
        finish(0xc4cfb);
    } else {
        x[0] = _mm_setzero_ps();
        value = read(0xc4cff, 0x474ce8);
        store(0xc4d04, node + 0x34, 0);
        source = read(0xc4d09, value);
        node = plus(node, 0x28);
        store(0xc4d0e, node, source);
        dest = read(0xc4d10, value + 4);
        store(0xc4d13, node + 4, dest);
        value = read(0xc4d16, value + 8);
        local = pop(0xc4d19);
        store(0xc4d1a, node + 8, value);
        node = pop(0xc4d1d);
        release(0x7c);
        finish(0xc4d21);
    }
}
} // namespace halo2::native_frame_callbacks

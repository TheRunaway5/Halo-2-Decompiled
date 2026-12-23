#pragma once

#include "physics/runtime/native_tu15_frame_world_contacts.hpp"

namespace halo2::native_frame_world_contacts {

// The arena and owned pair array have independent lifetimes. When the
// arena cannot serve its request, use the live allocator's virtual owners.
template<class State> void Contacts<State>::allocate_pairs() {
    auto &[bytes, allocator, available, count, stack, end, buffer, begin] = gp;
    push(0x317a40, none);
    push(0x317a42, 0x37f408);
    bytes = read(0x317a47, s.fs_base);
    push(0x317a4d, bytes);
    store(0x317a4e, s.fs_base, stack);
    push(0x317a55, allocator);
    push(0x317a56, count);
    push(0x317a57, buffer);
    buffer = allocator;
    bytes = flags.logic(0, 4);
    store(0x317a5c, stack + 8, buffer);
    store(0x317a60, buffer, bytes);
    store(0x317a62, buffer + 4, bytes);
    store(0x317a65, buffer + 8, 0x80000000);
    count = read(0x317a6c, stack + 28);
    allocator = read(0x317a70, 0x48c938);
    available = read(0x317a76, allocator + 12);
    store(0x317a79, stack + 20, bytes);
    bytes = flags.shift(count, 4, 4);
    bytes = flags.plus(bytes, 15, 4);
    bytes = flags.logic(bytes & ~15u, 4);
    flags.minus(bytes, available, 4);
    if (!flags.zf && !less()) {
        available = read(0x317a8c, allocator);
        push(0x317a8e, bytes);
        call(0x317a8f, 0x317a92, read(0x317a8f, available + 36));
    } else {
        push(0x317a94, end);
        push(0x317a95, begin);
        begin = read(0x317a96, allocator + 8);
        end = begin + bytes;
        available = flags.minus(available, bytes, 4);
        bytes = begin;
        begin = pop(0x317aa0);
        store(0x317aa1, allocator + 8, end);
        store(0x317aa4, allocator + 12, available);
        end = pop(0x317aa7);
    }
    allocator = count;
    store(0x317aaa, buffer, bytes);
    allocator = flags.logic(allocator | 0x80000000u, 4);
    store(0x317ab2, buffer + 12, bytes);
    store(0x317ab5, buffer + 8, allocator);
    allocator = read(0x317ab8, stack + 12);
    store(0x317abc, buffer + 16, count);
    bytes = buffer;
    buffer = pop(0x317ac1);
    count = pop(0x317ac2);
    store(0x317ac3, s.fs_base, allocator);
    stack = flags.plus(stack, 16, 4);
    finish(0x317acd, 4);
}

template<class State> void Contacts<State>::release_pairs() {
    auto &[bytes, allocator, block, saved, stack, frame, buffer, cursor] = gp;
    push(0x317ad0, none);
    push(0x317ad2, 0x37f408);
    bytes = read(0x317ad7, s.fs_base);
    push(0x317add, bytes);
    store(0x317ade, s.fs_base, stack);
    push(0x317ae5, allocator);
    push(0x317ae6, buffer);
    buffer = allocator;
    push(0x317ae9, cursor);
    store(0x317aea, stack + 8, buffer);
    bytes = read(0x317aee, buffer + 16);
    block = read(0x317af1, buffer + 12);
    allocator = read(0x317af4, 0x48c938);
    bytes = flags.shift(bytes, 4, 4);
    bytes = flags.plus(bytes, 15, 4);
    bytes = flags.logic(bytes & ~15u, 4);
    store(0x317b03, stack + 20, 0);
    bool release = false;
    if (!flags.zf) {
        cursor = read(0x317b0d, allocator + 20);
        release = equal(block, cursor) || !test(cursor);
    }
    if (release) {
        cursor = read(0x317b18, allocator);
        push(0x317b1a, bytes);
        push(0x317b1b, block);
        call(0x317b1c, 0x317b1f, read(0x317b1c, cursor + 40));
    } else {
        cursor = read(0x317b21, allocator + 8);
        block = read(0x317b24, allocator + 12);
        cursor = flags.minus(cursor, bytes, 4);
        block = flags.plus(block, bytes, 4);
        store(0x317b2b, allocator + 8, cursor);
        store(0x317b2e, allocator + 12, block);
    }
    bytes = read(0x317b31, buffer + 8);
    test(bytes);
    store(0x317b36, stack + 20, none);
    if (!flags.sf) {
        allocator = read(0x317b40, 0x48c938);
        block = read(0x317b46, allocator);
        bytes = flags.logic(bytes & 0x7fffffffu, 4);
        push(0x317b4d, 0x12);
        bytes = flags.shift(bytes, 4, 4);
        push(0x317b52, bytes);
        bytes = read(0x317b53, buffer);
        push(0x317b55, bytes);
        call(0x317b56, 0x317b59, read(0x317b56, block + 20));
    }
    allocator = read(0x317b59, stack + 12);
    cursor = pop(0x317b5d);
    buffer = pop(0x317b5e);
    store(0x317b5f, s.fs_base, allocator);
    stack = flags.plus(stack, 16, 4);
    finish(0x317b69);
}

// Deferred island merging grows a vector of entity pairs. Reload the
// backing allocation after the service, and between the component stores.
template<class State> void Contacts<State>::queue_merge() {
    auto &[capacity, target, entity, world, stack, frame, size, queue] = gp;
    push(0x317200, world);
    push(0x317201, size);
    world = target;
    size = read(0x317204, world + 36);
    capacity = read(0x317207, world + 40);
    push(0x31720a, queue);
    queue = world + 32;
    size = flags.increment(size, 4, false);
    capacity = flags.logic(capacity & 0x7fffffffu, 4);
    flags.minus(capacity, size, 4);
    if (less()) {
        capacity = flags.plus(capacity, capacity, 4);
        flags.minus(size, capacity, 4);
        if (!less()) capacity = size;
        push(0x317220, 8);
        push(0x317222, capacity);
        push(0x317223, queue);
        call(0x317224, 0x317229);
        stack = flags.plus(stack, 12, 4);
    }
    entity = read(0x31722c, stack + 16);
    store(0x317230, queue + 4, size);
    capacity = read(0x317233, world + 36);
    target = read(0x317236, queue);
    store(0x317238, target + capacity * 8 - 8, entity);
    target = read(0x31723c, queue);
    capacity = read(0x31723e, world + 36);
    entity = read(0x317241, stack + 20);
    queue = pop(0x317245);
    size = pop(0x317246);
    store(0x317247, target + capacity * 8 - 4, entity);
    world = pop(0x31724b);
    finish(0x31724c, 8);
}

template<class State> void Contacts<State>::queue_pair() {
    auto &[slot, size, rows, saved, stack, frame, queue, first] = gp;
    slot = read(0x320da0, size + 124);
    push(0x320da3, queue);
    queue = size + 116;
    size = read(0x320da7, queue + 4);
    slot = flags.logic(slot & 0x7fffffffu, 4);
    flags.minus(size, slot, 4);
    push(0x320db1, first);
    if (flags.zf) {
        push(0x320db4, 8);
        push(0x320db6, queue);
        call(0x320db7, 0x320dbc);
        stack = flags.plus(stack, 8, 4);
    }
    size = read(0x320dbf, queue + 4);
    slot = read(0x320dc2, stack + 12);
    first = read(0x320dc6, slot);
    rows = read(0x320dc8, queue);
    store(0x320dca, rows + size * 8, first);
    slot = read(0x320dcd, slot + 4);
    store(0x320dd0, rows + size * 8 + 4, slot);
    slot = read(0x320dd4, queue + 4);
    slot = flags.increment(slot, 4, false);
    first = pop(0x320dd8);
    store(0x320dd9, queue + 4, slot);
    queue = pop(0x320ddc);
    finish(0x320ddd, 4);
}

// 321510. The arena is a separate work array. Only after the merge and
// every remaining old record are consumed can the island replace its list.
template<class State> void Contacts<State>::reconcile_island() {
    auto &[value, world, data, removed, stack, added_data, island, added] = gp;
    value = read(0x321510, s.fs_base);
    push(0x321516, none);
    push(0x321518, 0x37fde8);
    push(0x32151d, value);
    store(0x32151e, s.fs_base, stack);
    stack = flags.minus(stack, 20, 4);
    push(0x321528, removed);
    removed = read(0x321529, stack + 52);
    push(0x32152d, island);
    push(0x32152e, added);
    added = read(0x32152f, stack + 52);
    test(added);
    island = world;
    if (!flags.zf || test(removed)) {
        push(0x321541, added_data);
        added_data = read(0x321542, stack + 52);
        push(0x321546, added);
        push(0x321547, added_data);
        call(0x321548, 0x32154d);
        value = read(0x32154d, stack + 68);
        push(0x321551, removed);
        push(0x321552, value);
        call(0x321553, 0x321558);
        value = read(0x321558, island + 108);
        stack = flags.plus(stack, 16, 4);
        value = flags.plus(value, added, 4);
        push(0x321560, value);
        world = stack + 20;
        call(0x321565, 0x32156a);

        value = read(0x32156a, island + 104);
        data = read(0x32156d, stack + 16);
        store(0x321571, island + 156, value);
        world = read(0x321577, island + 108);
        world = flags.shift(world, 4, 4);
        world = flags.plus(world, value, 4);
        value = read(0x32157f, island + 32);
        store(0x321582, island + 160, world);
        store(0x321588, island + 164, data);
        world = read(0x32158e, value + 204);
        store(0x321594, island + 152, world);
        value = read(0x32159a, value + 312);
        world = island + 28;
        store(0x3215a3, value + 36, world);
        value = read(0x3215a6, island + 32);
        world = read(0x3215a9, value + 208);
        test(world);
        store(0x3215b1, stack + 44, 0);
        world = !flags.zf ? flags.plus(world, 8, 4) : flags.logic(0, 4);
        value = read(0x3215c2, value + 312);
        push(0x3215c8, world);
        world = read(0x3215c9, stack + 64);
        push(0x3215cd, removed);
        push(0x3215ce, world);
        push(0x3215cf, added);
        push(0x3215d0, added_data);
        world = value;
        call(0x3215d3, 0x3215d8);
        data = read(0x3215d8, island + 32);
        value = read(0x3215db, data + 312);
        world = value + 256;
        store(0x3215e7, value + 36, world);
        data = read(0x3215ea, island + 156);
        flags.minus(data, read(0x3215f0, island + 160), 4);
        added = 16;
        while (flags.cf) {
            value = read(0x321600, island + 156);
            data = read(0x321606, value);
            world = read(0x321608, island + 164);
            store(0x32160e, world, data);
            data = read(0x321610, value + 4);
            store(0x321613, world + 4, data);
            data = read(0x321616, value + 8);
            store(0x321619, world + 8, data);
            value = read(0x32161c, value + 12);
            store(0x32161f, world + 12, value);
            data = read(0x321622, island + 164);
            world = read(0x321628, island + 156);
            data = flags.plus(data, added, 4);
            world = flags.plus(world, added, 4);
            store(0x321632, island + 164, data);
            store(0x321638, island + 156, world);
            flags.minus(world, read(0x32163e, island + 160), 4);
        }
        publish_pairs();
        added_data = pop(0x3216e2);
    }
    world = read(0x3216e3, stack + 32);
    added = pop(0x3216e7);
    island = pop(0x3216e8);
    removed = pop(0x3216e9);
    store(0x3216ea, s.fs_base, world);
    stack = flags.plus(stack, 32, 4);
    finish(0x3216f4, 16);
}

template<class State> void Contacts<State>::publish_pairs() {
    auto &[count, source, data, target, stack, key, island, stride] = gp;
    data = read(0x321646, stack + 16);
    count = read(0x32164a, island + 164);
    source = read(0x321650, island + 112);
    count = flags.minus(count, data, 4);
    data = source;
    count = flags.right(count, 4, 4, true);
    data = flags.logic(data & 0x7fffffffu, 4);
    flags.minus(data, count, 4);
    store(0x321662, stack + 20, count);
    if (less()) {
        test(source);
        if (!flags.sf) {
            count = read(0x32166c, island + 104);
            source = read(0x32166f, 0x48c938);
            target = read(0x321675, source);
            push(0x321677, 0x12);
            data = flags.shift(data, 4, 4);
            push(0x32167c, data);
            push(0x32167d, count);
            call(0x32167e, 0x321681, read(0x32167e, target + 20));
            count = read(0x321681, stack + 20);
        }
        source = read(0x321685, 0x48c938);
        data = read(0x32168b, source);
        push(0x32168d, 0x12);
        count = flags.shift(count, 4, 4);
        push(0x321692, count);
        call(0x321693, 0x321696, read(0x321693, data + 16));
        store(0x321696, island + 104, count);
        count = read(0x321699, stack + 20);
        store(0x32169d, island + 112, count);
    }
    test(count);
    data = read(0x3216a2, island + 104);
    store(0x3216a5, island + 108, count);
    if (!flags.zf && !less()) {
        source = read(0x3216aa, stack + 16);
        do {
            island = source;
            key = read(0x3216b2, island);
            target = data;
            store(0x3216b6, target, key);
            key = read(0x3216b8, island + 4);
            store(0x3216bb, target + 4, key);
            key = read(0x3216be, island + 8);
            store(0x3216c1, target + 8, key);
            island = read(0x3216c4, island + 12);
            source = flags.plus(source, stride, 4);
            data = flags.plus(data, stride, 4);
            count = flags.increment(count, 4, true);
            store(0x3216cc, target + 12, island);
        } while (!flags.zf);
    }
    source = stack + 16;
    store(0x3216d5, stack + 44, none);
    call(0x3216dd, 0x3216e2);
}
} // namespace halo2::native_frame_world_contacts

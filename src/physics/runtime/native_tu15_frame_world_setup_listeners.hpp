#pragma once

namespace halo2::native_frame_world_setup {

// The three adjacent 12-byte arrays compact in their original order.
// The first gap ends the read-only prefix. Later non-null entries move
// down stably, then capacity is checked against the surviving count.
template<class State> template<Word entry> void Setup<State>::compact() {
    static_assert(entry == 0x3173c0 || entry == 0x317430 || entry == 0x3174a0);
    constexpr bool first = entry == 0x3174a0;
    constexpr Word offset = first ? 124 : entry == 0x3173c0 ? 136 : 148;
    auto &[index, data, item, count, stack, object, lhs, rhs] = gp;
    auto &array = first ? lhs : rhs;
    auto &kept = first ? rhs : lhs;
    push(entry, count);
    if constexpr (first) {
        push(entry + 1, object);
        push(entry + 2, lhs);
        object = data;
    }
    count = read(entry + (first ? 5 : 1), data + offset + 4);
    if constexpr (!first) {
        push(entry + 7, lhs);
        push(entry + 8, rhs);
    }
    array = data + offset;
    index = flags.logic(0, 4);
    test(count);
    if constexpr (first) push(entry + 18, rhs);
    if (greater()) {
        data = read(entry + 21, array);
        do {
            if (equal(read(entry + 23, data), 0)) break;
            index = flags.increment(index, 4, false);
            data = flags.plus(data, 4, 4);
            flags.minus(index, count, 4);
        } while (less());
    }
    kept = index;
    index = flags.increment(index, 4, false);
    flags.minus(index, count, 4);
    while (less()) {
        data = read(entry + 48, array);
        item = read(entry + 50, data + index * 4);
        if (test(item)) {
            store(entry + 57, data + kept * 4, item);
            kept = flags.increment(kept, 4, false);
        }
        index = flags.increment(index, 4, false);
        flags.minus(index, count, 4);
    }
    index = read(entry + 66, array + 8);
    index = flags.logic(index & 0x7fffffff, 4);
    flags.minus(index, kept, 4);
    if (less()) {
        index = flags.plus(index, index, 4);
        flags.minus(kept, index, 4);
        if (!less()) index = kept;
        push(entry + 86, 4);
        push(entry + 88, index);
        push(entry + 89, array);
        call(entry + 90, entry + 95);
        stack = flags.plus(stack, 12, 4);
    }
    if constexpr (first) {
        data = object;
        store(0x317504, array + 4, kept);
        call(0x317507, 0x31750c);
        rhs = pop(0x31750c);
        lhs = pop(0x31750d);
        data = object;
        object = pop(0x317510);
        count = pop(0x317511);
        tail(0x317512);
    } else {
        store(entry + 98, array + 4, kept);
        rhs = pop(entry + 101);
        lhs = pop(entry + 102);
        count = pop(entry + 103);
        finish(entry + 104);
    }
}

template<class State> void Setup<State>::grow(Word site, Word header, Word width) {
    push(site, width);
    push(site + 2, header);
    call(site + 3, site + 8);
    gp[4] = flags.plus(gp[4], 8, 4);
}

// 315B00. A notification can suppress insertion or change the array.
// Existing listeners still receive notification when de-duplicating.
template<class State> void Setup<State>::add_listener() {
    auto &[value, data, count, found, stack, frame, object, item] = gp;
    push(0x315b00, object);
    push(0x315b01, item);
    item = read(0x315b02, stack + 12);
    equal(read(0x315b06, item), 0);
    object = data;
    if (!flags.zf) {
        low(0, byte(0x315b11, stack + 16));
        push(0x315b15, found);
        low(3, flags.logic(0, 1));
        test(Byte(value), 1);
        store(0x315b1a, stack + 16, Byte(found), 1);
        if (!flags.zf) {
            count = read(0x315b20, object + 196);
            value = flags.logic(0, 4);
            test(count);
            if (greater()) {
                data = read(0x315b2c, object + 192);
                do {
                    if (equal(read(0x315b32, data), item)) {
                        low(3, 1);
                        store(0x315b42, stack + 16, 1, 1);
                        break;
                    }
                    value = flags.increment(value, 4, false);
                    data = flags.plus(data, 4, 4);
                    flags.minus(value, count, 4);
                } while (less());
            }
        }
        value = read(0x315b46, stack + 16);
        push(0x315b4a, value);
        push(0x315b4b, item);
        data = object;
        call(0x315b4e, 0x315b53);
        if (!test(value) && !test(Byte(found), 1)) {
            data = read(0x315b5b, object + 200);
            value = read(0x315b61, object + 196);
            object = flags.plus(object, 192, 4);
            data = flags.logic(data & 0x7fffffff, 4);
            if (equal(value, data)) grow(0x315b77, object, 4);
            value = read(0x315b82, object + 4);
            count = read(0x315b85, object);
            data = count + value * 4;
            value = flags.increment(value, 4, false);
            store(0x315b8b, object + 4, value);
            store(0x315b8e, data, item);
        }
        found = pop(0x315b90);
    }
    item = pop(0x315b91);
    object = pop(0x315b92);
    finish(0x315b93, 8);
}

template<class State> void Setup<State>::listeners() {
    auto &[value, target, data, unused, stack, frame, index, object] = gp;
    stack = flags.minus(stack, 12, 4);
    value = read(0x314fe3, stack + 16);
    push(0x314fe7, index);
    push(0x314fe8, object);
    object = target;
    index = read(0x314feb, object + 64);
    index = flags.increment(index, 4, true);
    low(1, byte(0x314fef, stack + 28));
    store(0x314ff3, stack + 12, value);
    store(0x314ff7, stack + 8, object);
    store(0x314ffb, stack + 16, Byte(target), 1);
    while (!flags.sf) {
        data = read(0x315001, object + 60);
        target = read(0x315004, data + index * 4);
        if (test(target)) {
            value = read(0x31500b, target);
            data = stack + 8;
            push(0x315011, data);
            call(0x315012, 0x315015, read(0x315012, value + 4));
        }
        index = flags.increment(index, 4, true);
    }
    object = pop(0x315018);
    index = pop(0x315019);
    stack = flags.plus(stack, 12, 4);
    finish(0x31501d, 8);
}

// Both directions append their pair first. The island is then
// registered only once in the listener's affected-island list.
template<class State> template<bool removal> void Setup<State>::remember_island() {
    auto &[value, count, data, added, stack, receiver, array, removed] = gp;
    const Word island = removal ? removed : added;
    value = flags.logic(0, 4);
    test(count);
    if (greater()) {
        data = read(removal ? 0x317c8b : 0x317bf3, array);
        do {
            if (equal(read(removal ? 0x317c90 : 0x317bf5, data), island)) {
                if (!equal(value, none)) return;
                break;
            }
            value = flags.increment(value, 4, false);
            data = flags.plus(data, 4, 4);
            flags.minus(value, count, 4);
        } while (less());
    }
    if constexpr (removal) {
        value = read(0x317ca3, array + 8);
        count = read(0x317ca6, array + 4);
        value = flags.logic(value & 0x7fffffff, 4);
        if (equal(count, value)) grow(0x317cb2, array, 4);
        count = read(0x317cbd, array + 4);
        data = read(0x317cc0, array);
        store(0x317cc2, data + count * 4, removed);
        store(0x317cc5, array + 4, flags.increment(read(0x317cc5, array + 4), 4, false));
    } else {
        count = read(0x317c08, array + 8);
        value = read(0x317c0b, array + 4);
        count = flags.logic(count & 0x7fffffff, 4);
        if (equal(value, count)) grow(0x317c18, array, 4);
        data = read(0x317c23, array + 4);
        value = read(0x317c26, array);
        store(0x317c28, value + data * 4, added);
        store(0x317c2b, array + 4, flags.increment(read(0x317c2b, array + 4), 4, false));
    }
}

template<class State> void Setup<State>::add_pair() {
    auto &[value, target, data, island, stack, object, array, pair] = gp;
    push(0x317b70, object);
    object = target;
    value = read(0x317b73, object + 4);
    test(value);
    push(0x317b78, pair);
    target = !flags.zf ? value + 16 : flags.logic(0, 4);
    pair = read(0x317b82, stack + 12);
    value = read(0x317b86, pair);
    if (equal(value, target)) value = read(0x317b8c, pair + 4);
    value = test(value) ? flags.plus(value, -16u, 4) : flags.logic(0, 4);
    value = read(0x317b9a, value + 32);
    low(1, byte(0x317b9d, value + 64));
    if (!test(Byte(target), 1)) {
        push(0x317ba8, island);
        island = read(0x317ba9, value + 68);
        value = read(0x317bac, island + 136);
        target = read(0x317bb2, island + 132);
        push(0x317bb8, array);
        array = island + 128;
        value = flags.logic(value & 0x7fffffff, 4);
        if (equal(target, value)) grow(0x317bc8, array, 8);
        value = read(0x317bd3, pair);
        target = read(0x317bd5, array + 4);
        data = read(0x317bd8, array);
        store(0x317bda, data + target * 8, value);
        value = read(0x317bdd, pair + 4);
        store(0x317be0, data + target * 8 + 4, value);
        store(0x317be4, array + 4, flags.increment(read(0x317be4, array + 4), 4, false));
        target = read(0x317be7, object + 12);
        array = object + 8;
        remember_island<false>();
        array = pop(0x317c2e);
        island = pop(0x317c2f);
    }
    pair = pop(0x317c30);
    object = pop(0x317c31);
    finish(0x317c32, 4);
}

template<class State> void Setup<State>::remove_pair() {
    auto &[value, pair, receiver, saved, stack, frame, object, island] = gp;
    push(0x317c40, object);
    object = pair;
    value = read(0x317c43, object + 4);
    receiver = test(value) ? value + 16 : flags.logic(0, 4);
    pair = read(0x317c51, stack + 8);
    value = read(0x317c55, pair);
    if (equal(value, receiver)) value = read(0x317c5b, pair + 4);
    value = test(value) ? flags.plus(value, -16u, 4) : flags.logic(0, 4);
    value = read(0x317c69, value + 32);
    low(2, byte(0x317c6c, value + 64));
    if (!test(Byte(receiver), 1)) {
        push(0x317c73, island);
        island = read(0x317c74, value + 68);
        push(0x317c77, pair);
        pair = island;
        call(0x317c7a, 0x317c7f);
        pair = read(0x317c7f, object + 12);
        object = flags.plus(object, 8, 4);
        remember_island<true>();
        island = pop(0x317cc8);
    }
    object = pop(0x317cc9);
    finish(0x317cca, 4);
}

template<class State> void Setup<State>::removed() {
    auto &[value, count, data, saved, stack, frame, array, handle] = gp;
    value = read(0x317cd0, count + 148);
    push(0x317cd6, array);
    array = count + 140;
    count = read(0x317cdd, array + 4);
    value = flags.logic(value & 0x7fffffff, 4);
    equal(count, value);
    push(0x317ce7, handle);
    if (flags.zf) grow(0x317cea, array, 8);
    count = read(0x317cf5, array + 4);
    value = read(0x317cf8, stack + 12);
    handle = read(0x317cfc, value);
    data = read(0x317cfe, array);
    store(0x317d00, data + count * 8, handle);
    value = read(0x317d03, value + 4);
    store(0x317d06, data + count * 8 + 4, value);
    value = read(0x317d0a, array + 4);
    value = flags.increment(value, 4, false);
    handle = pop(0x317d0e);
    store(0x317d0f, array + 4, value);
    array = pop(0x317d12);
    finish(0x317d13, 4);
}
} // namespace halo2::native_frame_world_setup

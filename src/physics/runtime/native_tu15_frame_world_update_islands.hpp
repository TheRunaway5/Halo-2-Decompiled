#pragma once

#include "physics/runtime/native_tu15_frame_world_update_boundary.hpp"

namespace halo2::native_frame_world_update {

// 282C10. Source-visible scratch slots include the current array, both
// counts and two 128-word sets. Keep every write and re-read in place:
// the live World services can replace components and re-enter this owner.
namespace islands {
inline constexpr Word pending = 0x56dfcc, running = 0x48b873, world = 0x52be48;
inline constexpr Word component_pool = 0x52be5c, object_pool = 0x4ecbd0;
inline constexpr Word active_counter = 0x52be44, game = 0x4f3218;
inline constexpr Word selected = 0x34, deferred = 0x234;
}

template<class State> void Update<State>::dirty_islands() {
    auto &[pass, index, list, dirty, stack, frame, count, saved] = gp;
    low(0, byte(0x282c10, islands::pending));
    stack = flags.minus(stack, 0x424, 4);
    if (test(Byte(pass), 1)) {
        low(0, byte(0x282c23, islands::running));
        if (!test(Byte(pass), 1)) {
            push(0x282c30, dirty);
            push(0x282c31, frame);
            pass = flags.logic(0, 4);
            push(0x282c34, count);
            store(0x282c35, islands::running, 1, 1);
            store(0x282c3c, stack + 36, pass);
            push(0x282c40, saved);
            do {
                if (!test(pass)) {
                    index = flags.plus(read(0x282c45, islands::world), 8, 4);
                    store(0x282c4e, stack + 32, index);
                } else {
                    list = flags.plus(read(0x282c54, islands::world), 20, 4);
                    store(0x282c5d, stack + 32, list);
                }
                list = read(0x282c61, stack + 32);
                count = read(0x282c65, list + 4);
                index = flags.logic(0, 4);
                flags.logic(count, 4);
                if (positive()) {
                    do {
                        pass = read(0x282c72, list);
                        pass = read(0x282c74, pass + index * 4u);
                        low(3, byte(0x282c77, pass + 0xae));
                        flags.logic(Byte(dirty), 1);
                        store(0x282c7f, stack + 36, pass);
                        if (!flags.zf) {
                            collect_island();
                            index = read(0x282f8b, stack + 44);
                            list = read(0x282f8f, stack + 32);
                        }
                        pass = read(0x282f93, list + 4);
                        index = flags.increment(index, 4, false);
                        flags.minus(index, pass, 4);
                    } while (flags.sf != flags.of);
                    pass = read(0x282f9f, stack + 40);
                }
                pass = flags.increment(pass, 4, false);
                flags.minus(pass, 2, 4);
                store(0x282fa7, stack + 40, pass);
            } while (flags.sf != flags.of);
            saved = pop(0x282fb1);
            count = pop(0x282fb2);
            frame = pop(0x282fb3);
            store(0x282fb4, islands::running, 0, 1);
            store(0x282fbb, islands::pending, 0, 1);
            dirty = pop(0x282fc2);
        }
    }
    stack = flags.plus(stack, 0x424, 4);
    finish(0x282fc9);
}

template<class State> void Update<State>::collect_island() {
    auto &[island, cursor, bodies, datum, stack, selected, object, pass] = gp;
    cursor = flags.increment(cursor, 4, true);
    store(0x282c8a, stack + 44, cursor);
    cursor = read(0x282c8e, island + 64);
    store(0x282c91, island + 0xae, 0, 1);
    pass = flags.logic(0, 4);
    store(0x282c9a, stack + 48, cursor);
    // Type 0 and 7 objects are deferred on the first pass. With no other
    // candidates, start a fresh pass in which they too are selectable.
    do {
        cursor = read(0x282ca0, stack + 48);
        selected = flags.logic(0, 4);
        flags.logic(cursor, 4);
        store(0x282ca8, stack + 28, selected);
        store(0x282cac, stack + 24, selected);
        if (positive()) {
            bodies = read(0x282cb6, island + 60);
            island = read(0x282cb9, island + 64);
            store(0x282cbc, stack + 20, bodies);
            store(0x282cc0, stack + 28, island);
            do {
                cursor = read(0x282cc4, stack + 20);
                cursor = read(0x282cc8, cursor);
                low(0, byte(0x282cca, cursor + 64));
                if (!test(Byte(island), 1)) collect_object();
                cursor = read(0x282da1, stack + 20);
                island = read(0x282da5, stack + 28);
                cursor = flags.plus(cursor, 4, 4);
                island = flags.increment(island, 4, true);
                store(0x282dad, stack + 20, cursor);
                store(0x282db1, stack + 28, island);
            } while (!flags.zf);
            flags.logic(selected, 4);
            store(0x282dbd, stack + 28, selected);
            if (positive()) break;
            island = read(0x282dc3, stack + 36);
        }
        pass = flags.increment(pass, 4, false);
        flags.minus(pass, 2, 4);
    } while (flags.sf != flags.of);

    pass = flags.logic(0, 4);
    flags.logic(selected, 4);
    store(0x282dd5, stack + 20, pass);
    if (positive()) {
        do {
            process_object();
            pass = flags.increment(pass, 4, false);
            flags.minus(pass, selected, 4);
            store(0x282f1d, stack + 20, pass);
        } while (flags.sf != flags.of);
    }
    island = read(0x282f27, stack + 24);
    selected = flags.logic(0, 4);
    flags.logic(island, 4);
    if (positive()) {
        do {
            process_deferred();
            island = read(0x282f82, stack + 24);
            selected = flags.increment(selected, 4, false);
            flags.minus(selected, island, 4);
        } while (flags.sf != flags.of);
    }
}

// Resolve the 0x2001 component property and suppress duplicates across
// both work lists. A missing property still follows component row zero.
template<class State> void Update<State>::collect_object() {
    auto &[index, cursor, datum, candidate, stack, selected, list, pass] = gp;
    datum = read(0x282cd5, cursor + 52);
    index = flags.logic(0, 4);
    flags.logic(datum, 4);
    bool found = false;
    if (positive()) {
        cursor = list = read(0x282cde, cursor + 48);
        do {
            if (equal(read(0x282ce3, cursor), 0x2001)) {
                found = true;
                break;
            }
            index = flags.increment(index, 4, false);
            cursor = flags.plus(cursor, 8, 4);
            flags.minus(index, datum, 4);
        } while (flags.sf != flags.of);
    }
    index = found ? read(0x282d39, list + index * 8u + 4) : flags.logic(0, 4);
    index = flags.logic(Half(index), 4);
    datum = index * 5u;
    index = read(0x282cfd, islands::component_pool);
    cursor = read(0x282d02, index + 0x44);
    datum = flags.shift(datum, 5, 4);
    datum = read(0x282d08, datum + cursor + 8);
    cursor = read(0x282d0c, islands::object_pool);
    cursor = read(0x282d12, cursor + 0x44);
    index = flags.logic(Half(datum), 4);
    flags.logic(pass, 4);
    index = cursor + index * 12u;
    if (!positive()) {
        low(1, byte(0x282d26, index + 3));
        candidate = flags.shift(1, Byte(cursor), 4);
        if (test(candidate & 0x81u, 1)) low(3, flags.logic(0, 1));
        else low(3, 1);
    } else low(3, 1);
    low(1, flags.logic(0, 1));
    index = flags.logic(0, 4);
    flags.logic(selected, 4);
    if (positive()) {
        do {
            if (equal(read(0x282d50, stack + islands::selected + index * 4u), datum)) {
                low(1, 1);
                break;
            }
            index = flags.increment(index, 4, false);
            flags.minus(index, selected, 4);
        } while (flags.sf != flags.of);
    }
    list = read(0x282d5f, stack + 24);
    index = flags.logic(0, 4);
    flags.logic(list, 4);
    if (positive()) {
        do {
            if (equal(read(0x282d70, stack + islands::deferred + index * 4u), datum)) return;
            list = read(0x282d79, stack + 24);
            index = flags.increment(index, 4, false);
            flags.minus(index, list, 4);
        } while (flags.sf != flags.of);
    }
    if (test(Byte(cursor), 1)) return;
    if (test(Byte(candidate), 1)) {
        store(0x282d8a, stack + islands::selected + selected * 4u, datum);
        selected = flags.increment(selected, 4, false);
    } else {
        index = read(0x282d91, stack + 24);
        store(0x282d95, stack + islands::deferred + index * 4u, datum);
        index = flags.increment(index, 4, false);
        store(0x282d9d, stack + 24, index);
    }
}

// The same datum can be reached through its component and its object.
// Test both active bits against current memory before decrementing.
template<class State> void Update<State>::process_object() {
    auto &[object, table, flags_word, offset, stack, component, datum, index] = gp;
    datum = read(0x282de0, stack + islands::selected + index * 4u);
    flags_word = read(0x282de4, islands::object_pool);
    table = read(0x282dea, islands::game);
    object = flags.logic(Half(datum), 4);
    offset = object * 3u;
    object = read(0x282dfa, flags_word + 0x44);
    low(2, byte(0x282dfd, table + 12));
    offset = flags.shift(offset, 2, 4);
    equal(Byte(flags_word), 4, 1);
    object = read(0x282e06, object + offset + 8);
    if (flags.zf) {
        low(1, !equal(read(0x282e0c, object + 0xd4), none));
        if (test(Byte(table), 1)) {
            store(0x282e1a, object + 0xc0, flags.logic(byte(0x282e1a, object + 0xc0) | 0x20u, 1), 1);
            push(0x282e21, 0);
            push(0x282e23, datum);
            return call(0x282e24, 0x282e29, 0x1cc310);
        }
    }
    low(2, byte(0x282e2e, object + 0xc0));
    low(2, flags.right(Byte(flags_word), 6, 1, false));
    low(2, flags.logic(flags_word & 1u, 1));
    store(0x282e3a, stack + 19, Byte(flags_word), 1);
    if (!flags.zf) {
        call(0x282e40, 0x282e45);
        low(2, byte(0x282e45, stack + 19));
    }
    object = read(0x282e49, islands::object_pool);
    table = read(0x282e4e, object + 0x44);
    table = read(0x282e51, table + offset + 8);
    component = read(0x282e55, table + 0xb4);
    object = flags.plus(object, 0x44, 4);
    equal(component, none);
    store(0x282e61, stack + 36, table);
    if (!flags.zf) {
        flags_word = read(0x282e6b, islands::component_pool);
        index = read(0x282e71, flags_word + 0x44);
        object = flags.logic(Half(component), 4);
        datum = flags.shift(object * 5u, 5, 4);
        datum = flags.plus(datum, index, 4);
        index = read(0x282e83, datum + 8);
        call(0x282e86, 0x282e8b, 0x1d7ca0);
        flags_word = read(0x282e8b, islands::component_pool);
        object = component;
        call(0x282e93, 0x282e98, 0x16e8a0);
        object = read(0x282e98, islands::object_pool);
        flags_word = read(0x282e9d, object + 0x44);
        datum = read(0x282ea0, islands::active_counter);
        object = flags.plus(object, 0x44, 4);
        index = flags.logic(Half(index), 4);
        table = index * 3u;
        table = read(0x282eb2, flags_word + table * 4u + 8);
        if (test(byte(0x282eb6, table + 0xc0) & 1u, 1)) {
            store(0x282ebf, table + 0xc0, flags.logic(byte(0x282ebf, table + 0xc0) & 0xfeu, 1), 1);
            store(0x282ec6, datum, flags.increment(read(0x282ec6, datum), 4, true));
        }
        table = read(0x282ec8, stack + 36);
        low(2, byte(0x282ecc, stack + 19));
        index = read(0x282ed0, stack + 20);
        store(0x282ed4, table + 0xb4, none);
    } else datum = read(0x282ee0, islands::active_counter);
    object = read(0x282ee6, object);
    offset = read(0x282ee8, object + offset + 8);
    if (test(byte(0x282eec, offset + 0xc0) & 1u, 1)) {
        store(0x282ef5, offset + 0xc0, flags.logic(byte(0x282ef5, offset + 0xc0) & 0xfeu, 1), 1);
        store(0x282efc, datum, flags.increment(read(0x282efc, datum), 4, true));
    }
    if (test(Byte(flags_word), 1)) {
        call(0x282f02, 0x282f07);
        call(0x282f07, 0x282f0c);
    }
    object = read(0x282f0c, stack + islands::selected + index * 4u);
    push(0x282f10, object);
    call(0x282f11, 0x282f16, 0xba570);
    component = read(0x282f16, stack + 28);
}

template<class State> void Update<State>::process_deferred() {
    auto &[component, row, pool, datum, stack, index, object, pass] = gp;
    datum = read(0x282f31, stack + islands::deferred + index * 4u);
    pool = read(0x282f38, islands::object_pool);
    component = flags.logic(Half(datum), 4);
    row = component * 3u;
    component = read(0x282f48, pool + 0x44);
    object = read(0x282f4b, component + row * 4u + 8);
    component = read(0x282f4f, object + 0xb4);
    if (!equal(component, none)) {
        pool = read(0x282f5a, islands::component_pool);
        component = flags.logic(Half(component), 4);
        row = component * 5u;
        component = read(0x282f68, pool + 0x44);
        row = flags.shift(row, 5, 4);
        row = flags.plus(row, component, 4);
        call(0x282f70, 0x282f75, 0x1d9510);
    }
    store(0x282f75, object + 0xc0, flags.logic(byte(0x282f75, object + 0xc0) & 0xbfu, 1), 1);
    push(0x282f7c, datum);
    call(0x282f7d, 0x282f82, 0xba8c0);
}
} // namespace halo2::native_frame_world_update

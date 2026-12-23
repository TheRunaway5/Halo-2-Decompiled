#pragma once

#include "physics/runtime/native_tu15_frame_world_update_pairs.hpp"
#include "physics/runtime/native_tu15_frame_world_update_islands.hpp"

namespace halo2::native_frame_world_update {

// 314F80. The result lives in the last word of the listener event and
// the listener may alter it. Walk back through the array, skipping holes.
template<class State> void Update<State>::allow_listener() {
    auto &[answer, listener, args, b, stack, frame, index, owner] = gp;
    stack = flags.minus(stack, 16, 4);
    answer = read(0x314f83, stack + 20);
    push(0x314f87, index);
    store(0x314f88, stack + 8, answer);
    low(0, byte(0x314f8c, stack + 28));
    push(0x314f90, owner);
    owner = listener;
    index = read(0x314f93, owner + 0x40);
    listener = flags.logic(0, 4);
    low(1, test(Byte(answer), 1));
    index = flags.increment(index, 4, true);
    store(0x314f9e, stack + 16, Byte(answer), 1);
    store(0x314fa2, stack + 8, owner);
    answer = listener;
    store(0x314fa8, stack + 20, answer);
    if (!flags.sf) {
        do {
            args = read(0x314fb0, owner + 0x3c);
            listener = read(0x314fb3, args + index * 4u);
            if (test(listener)) {
                answer = read(0x314fba, listener);
                args = stack + 8;
                push(0x314fc0, args);
                call(0x314fc1, 0x314fc3, read(0x314fc1, answer));
            }
            index = flags.increment(index, 4, true);
        } while (!flags.sf);
        answer = read(0x314fc6, stack + 20);
    }
    owner = pop(0x314fca);
    index = pop(0x314fcb);
    stack = flags.plus(stack, 16, 4);
    finish(0x314fcf, 8);
}

template<class State> void Update<State>::add_listener() {
    auto &[index, array, count, present, stack, frame, owner, entry] = gp;
    push(0x315300, array);
    low(0, byte(0x315301, stack + 12));
    push(0x315305, present);
    push(0x315306, owner);
    low(3, flags.logic(0, 1));
    flags.logic(Byte(index), 1);
    push(0x31530b, entry);
    entry = read(0x31530c, stack + 20);
    owner = array;
    store(0x315312, stack + 12, Byte(present), 1);
    if (!flags.zf) {
        count = read(0x315318, owner + 0x84);
        index = flags.logic(0, 4);
        flags.logic(count, 4);
        if (positive()) {
            array = read(0x315324, owner + 0x80);
            do {
                if (equal(read(0x315330, array), entry)) {
                    low(3, 1);
                    store(0x315340, stack + 12, Byte(present), 1);
                    break;
                }
                index = flags.increment(index, 4, false);
                array = flags.plus(array, 4, 4);
                flags.minus(index, count, 4);
            } while (flags.sf != flags.of);
        }
    }
    index = read(0x315344, stack + 12);
    push(0x315348, index);
    push(0x315349, entry);
    array = owner;
    call(0x31534c, 0x315351);
    if (!test(index) && !test(Byte(present), 1)) {
        array = read(0x315359, owner + 0x88);
        index = read(0x31535f, owner + 0x84);
        owner = flags.plus(owner, 0x80, 4);
        array = flags.logic(array & 0x7fffffffu, 4);
        if (equal(index, array)) {
            push(0x315375, 4);
            push(0x315377, owner);
            call(0x315378, 0x31537d);
            stack = flags.plus(stack, 8, 4);
        }
        count = read(0x315380, owner + 4);
        index = read(0x315383, owner);
        store(0x315385, index + count * 4u, entry);
        store(0x315388, owner + 4, flags.increment(read(0x315388, owner + 4), 4, false));
    }
    entry = pop(0x31538b);
    owner = pop(0x31538c);
    present = pop(0x31538d);
    array = pop(0x31538e);
    finish(0x31538f, 8);
}

// 315A70. A match replaces the entry with the last element of the
// post-callback list. A miss broadcasts the removal without editing it.
template<class State> void Update<State>::remove_listener() {
    auto &[cursor, entry, args, b, stack, frame, owner, index] = gp;
    stack = flags.minus(stack, 12, 4);
    push(0x315a73, owner);
    owner = entry;
    entry = read(0x315a76, stack + 20);
    flags.minus(read(0x315a7a, entry), 0, 4);
    push(0x315a7d, index);
    bool found = false;
    if (!flags.zf) {
        index = flags.increment(read(0x315a80, owner + 0xc4), 4, true);
        if (!flags.sf) {
            cursor = read(0x315a89, owner + 0xc0) + index * 4u;
            do {
                if (equal(read(0x315a92, cursor), entry)) {
                    found = true;
                    break;
                }
                index = flags.increment(index, 4, true);
                cursor = flags.minus(cursor, 4, 4);
                flags.logic(index, 4);
            } while (flags.sf == flags.of);
        }
        if (found) {
            push(0x315ad0, entry);
            cursor = stack;
            push(0x315ad3, entry);
            entry = owner;
            store(0x315ad6, cursor, 1, 1);
            call(0x315ad9, 0x315ade);
            cursor = flags.increment(read(0x315ade, owner + 0xc4), 4, true);
            store(0x315ae5, owner + 0xc4, cursor);
            owner = read(0x315aeb, owner + 0xc0);
            entry = read(0x315af1, owner + cursor * 4u);
            store(0x315af4, owner + index * 4u, entry);
        } else {
            index = flags.increment(read(0x315a9e, owner + 0x40), 4, true);
            store(0x315aa2, stack + 12, entry);
            store(0x315aa6, stack + 8, owner);
            store(0x315aaa, stack + 16, 0, 1);
            while (!flags.sf) {
                args = read(0x315ab1, owner + 0x3c);
                entry = read(0x315ab4, args + index * 4u);
                if (test(entry)) {
                    cursor = read(0x315abb, entry);
                    args = stack + 8;
                    push(0x315ac1, args);
                    call(0x315ac2, 0x315ac5, read(0x315ac2, cursor + 4));
                }
                index = flags.increment(index, 4, true);
            }
        }
    }
    index = pop(found ? 0x315af7 : 0x315ac8);
    owner = pop(found ? 0x315af8 : 0x315ac9);
    stack = flags.plus(stack, 12, 4);
    finish(found ? 0x315afc : 0x315acd, 4);
}
} // namespace halo2::native_frame_world_update

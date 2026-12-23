#pragma once

#include "physics/runtime/native_tu15_frame_update_agents.hpp"

namespace halo2::native_frame_callbacks {
struct UpdateListeners : UpdateAgents {
    void child_callback();
    void detach();
    void release_arrays();
    template<Word Entry, Word Offset, Word Method> void notify();
};

// 31C810. Forward the live world's dispatcher data to the child shape.
inline void UpdateListeners::child_callback() {
    auto& value = gp[0];
    auto& field = gp[1];
    auto& data = gp[2];
    auto& arg = gp[6];
    push(0x31c810, arg);
    arg = slot(0x31c811, 8);
    push(0x31c815, arg);
    value = field;
    arg = read(0x31c818, value + 8);
    arg = read(0x31c81b, arg + 0xcc);
    field = read(0x31c821, value + 12);
    arg = read(0x31c824, arg + 8);
    data = read(0x31c827, field);
    push(0x31c829, arg);
    value = plus(value, 0x80);
    push(0x31c82f, value);
    call(0x31c830, read(0x31c830, data + 24), 3);
    arg = pop(0x31c833);
    finish(0x31c834, 4);
}

// 31FDE0. The first listener list visits the original extent in reverse.
// The two embedded-interface lists refresh their counts after each callback.
inline void UpdateListeners::detach() {
    auto& [value, field, data, saved, stack, frame, owner, index] = gp;
    push(0x31fde0, owner);
    owner = slot(0x31fde1, 8);
    push(0x31fde5, index);
    index = read(0x31fde6, owner + 0x80);
    index = flags.increment(index, 4, true);
    while (!flags.sf) {
        value = read(0x31fdf0, owner + 0x7c);
        field = read(0x31fdf3, value + index * 4);
        if (test(field)) {
            data = read(0x31fdfa, field);
            push(0x31fdfc, owner);
            call(0x31fdfd, read(0x31fdfd, data + 8), 3);
        }
        index = flags.increment(index, 4, true);
    }
    const auto visit = [&](Word offset, Word first, Word next) {
        value = read(first, owner + offset + 4);
        index = flags.logic(0, 4);
        test(value);
        if (positive()) {
            do {
                value = read(next, owner + offset);
                value = read(next + 6, value + index * 4);
                if (test(value)) {
                    data = read(next + 13, value + 8);
                    field = value + 8;
                    push(next + 19, owner);
                    call(next + 20, read(next + 20, data + 8), 3);
                }
                value = read(next + 23, owner + offset + 4);
                index = increment(index);
                equal(index, value);
            } while (less());
        }
    };
    visit(0x88, 0x31fe03, 0x31fe10);
    visit(0x94, 0x31fe32, 0x31fe40);
    index = pop(0x31fe62);
    owner = pop(0x31fe63);
    finish(0x31fe64);
}

// 322210 and 3222F0. Announce in reverse order, then remove null entries
// in reverse order with stable compaction. A listener can invalidate itself
// or change another slot. Re-read the backing pointer and length as needed.
template<Word Entry, Word Offset, Word Method>
inline void UpdateListeners::notify() {
    auto& [value, field, data, argument, stack, frame, owner, index] = gp;
    push(Entry, argument);
    push(Entry + 1, owner);
    owner = slot(Entry + 2, 12);
    push(Entry + 6, index);
    index = read(Entry + 7, owner + Offset + 4);
    index = flags.increment(index, 4, true);
    if (!flags.sf) {
        argument = slot(Entry + 13, 20);
        do {
            value = read(Entry + 17, owner + Offset);
            field = read(Entry + 20, value + index * 4);
            if (test(field)) {
                data = read(Entry + 27, field);
                push(Entry + 29, argument);
                call(Entry + 30, read(Entry + 30, data + Method), 3);
            }
            index = flags.increment(index, 4, true);
        } while (!flags.sf);
    }
    data = read(Entry + 36, owner + Offset + 4);
    data = flags.increment(data, 4, true);
    while (!flags.sf) {
        value = read(Entry + 48, owner + Offset);
        if (equal(read(Entry + 51, value + data * 4), 0)) {
            argument = read(Entry + 57, owner + Offset + 4);
            argument = flags.increment(argument, 4, true);
            field = argument;
            equal(data, field);
            store(Entry + 65, owner + Offset + 4, argument);
            value = data;
            while (less()) {
                field = read(Entry + 80, owner + Offset);
                index = read(Entry + 83, field + value * 4 + 4);
                field += value * 4;
                store(Entry + 90, field, index);
                field = read(Entry + 92, owner + Offset + 4);
                value = increment(value);
                equal(value, field);
            }
        }
        data = flags.increment(data, 4, true);
    }
    index = pop(Entry + 103);
    owner = pop(Entry + 104);
    argument = pop(Entry + 105);
    finish(Entry + 106);
}

// 3213A0. Dispose seven independently owned arrays in order. The local
// unwind index is word-sized only for its initial publication. An allocator
// callback can replace the backing of the remaining arrays.
inline void UpdateListeners::release_arrays() {
    auto& [value, field, data, saved, stack, frame, owner, table] = gp;
    enter_handler(0x3213a0, 0x37fdd4);
    reserve(8);
    push(0x3213b8, owner);
    owner = field;
    push(0x3213bb, table);
    save(0x3213bc, 12, owner);
    store(0x3213c0, owner, 0x41f080);
    store(0x3213c6, owner + 28, 0x41f074);
    const auto dispose = [&](Word offset, Word shift, Word phase, Word read_pc, Word publish_pc,
                             Word data_pc, Word allocator_pc) {
        value = read(read_pc, owner + offset + 8);
        test(value);
        store(publish_pc, sp + 24, phase, phase == 7 ? 4 : 1);
        if (flags.sf) return;
        data = read(data_pc, owner + offset);
        field = read(allocator_pc, allocator);
        table = read(allocator_pc + 6, field);
        value = flags.logic(value & 0x7fffffff, 4);
        push(allocator_pc + 13, 0x12);
        value = flags.shift(value, shift, 4);
        push(allocator_pc + 18, value);
        push(allocator_pc + 19, data);
        call(allocator_pc + 20, read(allocator_pc + 20, table + 20), 3);
    };
    dispose(0x8c, 3, 7, 0x3213cd, 0x3213d5, 0x3213df, 0x3213e5);
    dispose(0x80, 3, 6, 0x3213fc, 0x321404, 0x32140b, 0x321411);
    dispose(0x74, 3, 5, 0x321428, 0x32142d, 0x321434, 0x321437);
    dispose(0x68, 4, 4, 0x32144e, 0x321453, 0x32145a, 0x32145d);
    dispose(0x58, 2, 3, 0x321474, 0x321479, 0x321480, 0x321483);
    dispose(0x4c, 2, 2, 0x32149a, 0x32149f, 0x3214a6, 0x3214a9);
    value = read(0x3214c0, owner + 0x44);
    test(value);
    store(0x3214c5, sp + 24, 1, 1);
    if (!flags.sf) {
        field = read(0x3214cc, allocator);
        data = read(0x3214d2, field);
        value = flags.logic(value & 0x7fffffff, 4);
        push(0x3214d9, 0x12);
        value = flags.shift(value, 2, 4);
        push(0x3214de, value);
        value = read(0x3214df, owner + 0x3c);
        push(0x3214e2, value);
        call(0x3214e3, read(0x3214e3, data + 20), 3);
    }
    field = slot(0x3214e6, 16);
    store(0x3214ea, owner + 28, 0x41d92c);
    store(0x3214f1, owner, 0x45edf0);
    table = pop(0x3214f7);
    owner = pop(0x3214f8);
    store(0x3214f9, s.fs_base, field);
    release(20);
    finish(0x321503);
}
} // namespace halo2::native_frame_callbacks

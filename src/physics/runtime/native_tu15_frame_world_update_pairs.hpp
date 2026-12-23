#pragma once

#include "physics/runtime/native_tu15_frame_world_update_boundary.hpp"

namespace halo2::native_frame_world_update {

// 2E9A00. Equal nonzero group identifiers override the layer bit matrix.
template<class State> void Update<State>::filter() {
    auto &[a, b, table, unused, stack, frame, bits, dest] = gp;
    a = read(0x2e9a00, stack + 12);
    table = b;
    b = read(0x2e9a06, a + 28);
    a = read(0x2e9a09, stack + 8);
    a = read(0x2e9a0d, a + 28);
    push(0x2e9a10, bits);
    bits = flags.logic(a ^ b, 4);
    if (!test(bits & 0xffff0000u) && test(a & 0xffff0000u)) {
        a = read(0x2e9a24, stack + 8);
        store(0x2e9a28, a, 0, 1);
        bits = pop(0x2e9a2b);
        return finish(0x2e9a2c, 12);
    }
    b = flags.logic(b & 31u, 4);
    bits = flags.shift(1, b, 4);
    a = flags.logic(a & 31u, 4);
    b = read(0x2e9a3c, table + 20 + a * 4u);
    a = read(0x2e9a40, stack + 8);
    low(1, test(b & bits));
    store(0x2e9a49, a, Byte(b), 1);
    bits = pop(0x2e9a4b);
    finish(0x2e9a4c, 12);
}

// 31FFC0 and 320040. Query the second handle after delivering the first
// callback. It may have changed. The removal's final dispatch is a tail.
template<class State> void Update<State>::pair_added() {
    auto &[a, listener, other, b, stack, frame, pair, dest] = gp;
    push(0x31ffc0, pair);
    pair = read(0x31ffc1, stack + 8);
    a = read(0x31ffc5, pair);
    if (equal(read(0x31ffc7, a + 8), 2)) {
        listener = test(a) ? a - 16 : flags.logic(0, 4);
        a = read(0x31ffd8, pair + 4);
        other = test(a) ? a - 16 : flags.logic(0, 4);
        listener = read(0x31ffe6, listener + 32);
        push(0x31ffe9, listener);
        a = stack;
        store(0x31ffec, a, 0, 1);
        a = read(0x31ffef, listener);
        push(0x31fff1, other);
        call(0x31fff2, 0x31fff5, read(0x31fff2, a + 28));
    }
    listener = read(0x31fff5, pair + 4);
    if (equal(read(0x31fff8, listener + 8), 2)) {
        a = read(0x31fffe, pair);
        other = test(a) ? a - 16 : flags.logic(0, 4);
        const bool valid = test(listener);
        a = valid ? listener - 16 : flags.logic(0, 4);
        listener = read(valid ? 0x320012 : 0x320027, a + 32);
        push(valid ? 0x320015 : 0x32002a, listener);
        a = stack;
        store(valid ? 0x320018 : 0x32002d, a, 0, 1);
        a = read(valid ? 0x32001b : 0x320030, listener);
        push(valid ? 0x32001d : 0x320032, other);
        if (valid) {
            call(0x32001e, 0x320021, read(0x32001e, a + 28));
            pair = pop(0x320021);
            return finish(0x320022, 4);
        }
        call(0x320033, 0x320036, read(0x320033, a + 28));
    }
    pair = pop(0x320036);
    finish(0x320037, 4);
}

template<class State> void Update<State>::pair_removed() {
    auto &[a, listener, other, b, stack, frame, pair, dest] = gp;
    push(0x320040, pair);
    pair = read(0x320041, stack + 8);
    a = read(0x320045, pair);
    if (equal(read(0x320047, a + 8), 2)) {
        listener = test(a) ? a - 16 : flags.logic(0, 4);
        a = read(0x320058, pair + 4);
        a = test(a) ? flags.plus(a, 0xfffffff0u, 4) : flags.logic(0, 4);
        listener = read(0x320066, listener + 32);
        other = read(0x320069, listener);
        push(0x32006b, a);
        call(0x32006c, 0x32006f, read(0x32006c, other + 32));
    }
    listener = read(0x32006f, pair + 4);
    if (equal(read(0x320072, listener + 8), 2)) {
        a = read(0x320078, pair);
        other = test(a) ? a - 16 : flags.logic(0, 4);
        a = test(listener) ? listener - 16 : flags.logic(0, 4);
        listener = read(0x320090, a + 32);
        a = read(0x320093, listener);
        pair = pop(0x320095);
        store(0x320096, stack + 4, other);
        return this->child(s, 0x31c50a, read(0x32009a, a + 32));
    }
    pair = pop(0x32009d);
    finish(0x32009e, 4);
}

struct Pair { Word first, second; };
static_assert(sizeof(Pair) == 8);

// 37CBF0. Canonicalize the two IDs inside each pair, then invoke the
// original sorter for a nontrivial range. Its argument word is reused.
template<class State> void Update<State>::order() {
    auto &[index, pairs, second, id, stack, frame, first, count] = gp;
    push(0x37cbf0, count);
    count = read(0x37cbf1, stack + 12);
    if (test(count)) {
        pairs = read(0x37cbf9, stack + 8);
        index = flags.logic(0, 4);
        flags.logic(count, 4);
        if (positive()) {
            push(0x37cc03, id);
            push(0x37cc04, first);
            do {
                const Word pair = pairs + index * 8u;
                if (const auto fields = ordinary<Pair>(s.memory, pair)) {
                    second = fields->second;
                    first = fields->first;
                } else {
                    second = read(0x37cc05, pair + 4);
                    first = read(0x37cc09, pair);
                }
                id = read(0x37cc0c, first + 4);
                flags.minus(id, read(0x37cc0f, second + 4), 4);
                if (!flags.cf && !flags.zf) {
                    store(0x37cc14, pair, second);
                    store(0x37cc17, pair + 4, first);
                }
                index = flags.increment(index, 4, false);
                flags.minus(index, count, 4);
            } while (flags.sf != flags.of);
            first = pop(0x37cc20);
            id = pop(0x37cc21);
        }
        flags.minus(count, 1, 4);
        store(0x37cc25, stack + 12, 0, 1);
        if (positive()) {
            index = read(0x37cc2c, stack + 12);
            push(0x37cc30, index);
            count = flags.increment(count, 4, true);
            push(0x37cc32, count);
            push(0x37cc33, 0);
            push(0x37cc35, pairs);
            call(0x37cc36, 0x37cc3b);
            stack = flags.plus(stack, 16, 4);
        }
    }
    count = pop(0x37cc3e);
    finish(0x37cc3f);
}

// 37C960. Merge two ordered pair lists. A match consumes both. A removal
// is unconditional. An addition must first pass the current filter.
template<class State> void Update<State>::reconcile() {
    auto &[a, b, c, handlers, stack, predicate, added, removed] = gp;
    push(0x37c960, b);
    a = read(0x37c961, stack + 12);
    push(0x37c965, handlers);
    push(0x37c966, predicate);
    predicate = read(0x37c967, stack + 32);
    push(0x37c96b, added);
    added = read(0x37c96c, stack + 20);
    handlers = b;
    b = read(0x37c972, stack + 32);
    push(0x37c976, removed);
    removed = read(0x37c977, stack + 32);
    a = added + a * 8u;
    flags.minus(added, a, 4);
    c = removed + b * 8u;
    store(0x37c983, stack + 16, handlers);
    store(0x37c987, stack + 28, a);
    store(0x37c98b, stack + 32, c);
    const auto accept = [&](bool tail) {
        const Word pc = tail ? 0x37ca58 : 0x37ca00;
        a = read(pc, added);
        b = test(a) ? a - 16 : flags.logic(0, 4);
        a = read(pc + 13, added + 4);
        a = test(a) ? flags.plus(a, 0xfffffff0u, 4) : flags.logic(0, 4);
        c = read(pc + 27, predicate);
        push(pc + 30, a);
        push(pc + 31, b);
        a = stack + (tail ? 48u : 32u);
        push(pc + 36, a);
        b = predicate;
        call(pc + 39, pc + 41, read(pc + 39, c));
        return !equal(byte(pc + 41, a), 0, 1);
    };
    const auto deliver = [&](Word pc, Word pair, Word slot) {
        b = read(pc, pair);
        c = read(pc + 2, b + 8);
        a = read(pc + 5, pair + 4);
        b = read(pc + 8, a + 8);
        c = b + c * 8u;
        b = read(pc + 14, handlers + c * 4u);
        a = read(pc + 17, b);
        push(pc + 19, pair);
        call(pc + 20, pc + 23, read(pc + 20, a + slot));
    };
    while (!flags.zf && !equal(removed, read(0x37c995, stack + 32))) {
        a = read(0x37c99f, added);
        c = read(0x37c9a1, removed);
        a = read(0x37c9a3, a + 4);
        b = read(0x37c9a6, c + 4);
        bool match = false;
        if (equal(b, a)) {
            handlers = read(0x37c9ad, removed + 4);
            predicate = read(0x37c9b0, added + 4);
            handlers = read(0x37c9b3, handlers + 4);
            match = equal(handlers, read(0x37c9b6, predicate + 4));
            handlers = read(0x37c9b9, stack + 16);
            predicate = read(0x37c9bd, stack + 40);
            if (!match) flags.minus(b, a, 4);
        }
        if (match) {
            added = flags.plus(added, 8, 4);
            removed = flags.plus(removed, 8, 4);
        } else {
            bool remove = flags.cf;
            if (!remove && equal(b, a)) {
                a = read(0x37c9d3, removed + 4);
                a = read(0x37c9d6, a + 4);
                b = read(0x37c9d9, added + 4);
                flags.minus(a, read(0x37c9dc, b + 4), 4);
                low(0, flags.cf);
                remove = test(Byte(a), 1);
            }
            if (remove) {
                b = read(0x37c9e6, c + 8);
                c = read(0x37c9e9, removed + 4);
                a = read(0x37c9ec, c + 8);
                b = a + b * 8u;
                b = read(0x37c9f2, handlers + b * 4u);
                c = read(0x37c9f5, b);
                push(0x37c9f7, removed);
                call(0x37c9f8, 0x37c9fb, read(0x37c9f8, c + 8));
                removed = flags.plus(removed, 8, 4);
            } else {
                if (accept(false)) deliver(0x37ca2e, added, 4);
                added = flags.plus(added, 8, 4);
            }
        }
        flags.minus(added, read(0x37ca48, stack + 28), 4);
    }
    flags.minus(added, read(0x37ca52, stack + 28), 4);
    while (flags.cf) {
        if (accept(true)) deliver(0x37ca86, added, 4);
        a = read(0x37ca9d, stack + 28);
        added = flags.plus(added, 8, 4);
        flags.minus(added, a, 4);
    }
    flags.minus(removed, read(0x37caa8, stack + 32), 4);
    while (flags.cf) {
        deliver(0x37cab0, removed, 8);
        a = read(0x37cac7, stack + 32);
        removed = flags.plus(removed, 8, 4);
        flags.minus(removed, a, 4);
    }
    removed = pop(0x37cad2);
    added = pop(0x37cad3);
    predicate = pop(0x37cad4);
    handlers = pop(0x37cad5);
    b = pop(0x37cad6);
    finish(0x37cad7, 20);
}
} // namespace halo2::native_frame_world_update

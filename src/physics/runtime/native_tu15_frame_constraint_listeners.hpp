#pragma once

#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"

namespace halo2::native_frame_constraints {
using namespace native_frame_world_queries;

// The World and MapWorldSupport entry points select the same TU1.5 code
// and differ in their observer addresses and their child dispatch tables.
// Each binding supplies its own Queries cursor, address delta and children.
template<class State> struct Listeners : Queries<State> {
    using Base = Queries<State>;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::call;
    using Base::test;
    using Base::equal;
    Word half(Word site, Word address) { return this->template read<Half>(site, address); }

    // The array capacity carries an ownership bit. The growth service can
    // replace its storage, so obtain the live data and size after that call.
    void subscribe() {
        auto &[value, size, data, saved, stack, frame, array, item] = gp;
        value = read(0x315e10, size + 0x90);
        push(0x315e16, array);
        array = size + 0x88;
        size = read(0x315e1d, array + 4);
        value = flags.logic(value & 0x7fffffffu, 4);
        if (equal(size, value)) {
            push(0x315e29, 4);
            push(0x315e2b, array);
            call(0x315e2c, 0x315e31, 0x2e3250);
            stack = flags.plus(stack, 8, 4);
        }
        size = read(0x315e34, array + 4);
        data = read(0x315e37, array);
        value = read(0x315e39, stack + 8);
        store(0x315e3d, data + size * 4, value);
        store(0x315e40, array + 4, flags.increment(read(0x315e40, array + 4), 4, false));
        array = pop(0x315e43);
        finish(0x315e44, 4);
    }

    // The two adjacent bindings share the same retain-before-release order.
    // A removal can change the previous binding or defer its destruction.
    template<Word entry> void replace() {
        static_assert(entry == 0x325bd0 || entry == 0x325c40);
        constexpr Word field = entry == 0x325bd0 ? 12 : 16;
        auto &[value, listener, data, next, stack, frame, old, object] = gp;
        push(entry, next);
        next = read(entry + 1, stack + 8);
        test(next);
        push(entry + 7, object);
        object = listener;
        if (!flags.zf) {
            store(entry + 0xc, next + 6, flags.increment(half(entry + 0xc, next + 6), 2, false), 2);
            push(entry + 0x10, object);
            listener = next;
            call(entry + 0x13, entry + 0x18);
        }
        listener = read(entry + 0x18, object + field);
        bool deferred = false;
        if (test(listener)) {
            push(entry + 0x1f, old);
            push(entry + 0x20, object);
            call(entry + 0x21, entry + 0x26);
            old = read(entry + 0x26, object + field);
            store(entry + 0x29, old + 6, flags.increment(half(entry + 0x29, old + 6), 2, true), 2);
            if (equal(half(entry + 0x2d, old + 6), 0, 2)) {
                push(entry + 0x34, old);
                call(entry + 0x35, entry + 0x3a, 0x283450);
                stack = flags.plus(stack, 4, 4);
                deferred = test(Byte(value), 1);
                if (deferred) store(entry + 0x41, old + 6, 1, 2);
                else {
                    value = read(entry + 0x50, old);
                    push(entry + 0x52, 1);
                    listener = old;
                    call(entry + 0x56, entry + 0x58, read(entry + 0x56, value));
                }
            }
            old = pop(entry + (deferred ? 0x47 : 0x58));
        }
        store(entry + (deferred ? 0x48 : 0x59), object + field, next);
        object = pop(entry + (deferred ? 0x4b : 0x5c));
        next = pop(entry + (deferred ? 0x4c : 0x5d));
        finish(entry + (deferred ? 0x4d : 0x5e), 4);
    }
};
} // namespace halo2::native_frame_constraints

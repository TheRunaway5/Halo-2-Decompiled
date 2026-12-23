#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {
struct UpdateAgents : Boundary<fp::WorldState> {
    static constexpr Word allocator = 0x48c938;
    void drop_children();
    void construct();
    void allocate();
    void release_collector();
    template<Word Entry, Word Offset, Word Handler, Word Vtable> void destroy_list();
    template<Word Entry, Word Category> void destroy_object();

    // The original linked exception frame is visible to every allocator
    // and every callback. It is restored only on a successful return.
    void enter_handler(Word pc, Word handler) const {
        push(pc, none);
        push(pc + 2, handler);
        gp[0] = read(pc + 7, s.fs_base);
        push(pc + 13, gp[0]);
        store(pc + 14, s.fs_base, sp);
    }
};

// 2F7A20. The array and count can change after each child is released.
inline void UpdateAgents::drop_children() {
    auto& [value, field, data, saved, stack, frame, index, owner] = gp;
    push(0x2f7a20, index);
    push(0x2f7a21, owner);
    owner = field;
    value = read(0x2f7a24, owner + 16);
    index = flags.logic(0, 4);
    test(value);
    if (positive()) {
        do {
            value = read(0x2f7a30, owner + 12);
            field = read(0x2f7a33, value + index * 4);
            data = read(0x2f7a36, field);
            call(0x2f7a38, read(0x2f7a38, data + 20), 3);
            value = read(0x2f7a3b, owner + 16);
            index = increment(index);
            equal(index, value);
        } while (less());
    }
    value = read(0x2f7a43, owner);
    push(0x2f7a45, 1);
    field = owner;
    call(0x2f7a49, read(0x2f7a49, value), 2);
    owner = pop(0x2f7a4b);
    index = pop(0x2f7a4c);
    finish(0x2f7a4d);
}

// 2F7D20. A child slot always receives either the selected agent or the
// registered empty agent. Resolve both shapes and the constructor through
// the live dispatch table, retaining the small-array allocation policy.
inline void UpdateAgents::construct() {
    auto& [value, field, data, array, stack, owner, shape, index] = gp;
    enter_handler(0x2f7d20, 0x37e953);
    reserve(28);
    value = slot(0x2f7d38, 56);
    push(0x2f7d3c, array);
    push(0x2f7d3d, owner);
    owner = field;
    push(0x2f7d40, shape);
    push(0x2f7d41, index);
    save(0x2f7d42, 16, owner);
    store(0x2f7d46, owner + 8, value);
    array = owner + 12;
    value = flags.logic(0, 4);
    store(0x2f7d4e, owner, 0x41ccc8);
    field = array + 12;
    save(0x2f7d58, 52, value);
    store(0x2f7d5c, array, field);
    store(0x2f7d5e, array + 4, value);
    store(0x2f7d61, array + 8, 0x80000004);
    value = slot(0x2f7d68, 60);
    data = read(0x2f7d6c, value + 8);
    shape = read(0x2f7d6f, value);
    save(0x2f7d71, 40, value);
    save(0x2f7d75, 36, data);
    value = read(0x2f7d79, shape);
    field = shape;
    store(0x2f7d7d, sp + 52, 1, 1);
    save(0x2f7d82, 24, shape);
    call(0x2f7d86, read(0x2f7d86, value + 40), 3);
    index = value;
    value = read(0x2f7d8b, array + 8);
    value = flags.logic(value & 0x7fffffff, 4);
    equal(value, index);
    if (less()) {
        value = plus(value, value);
        equal(index, value);
        if (!less()) value = index;
        push(0x2f7d9f, 4);
        push(0x2f7da1, value);
        push(0x2f7da2, array);
        call(0x2f7da3);
        release(12);
    }
    store(0x2f7dab, array + 4, index);
    value = read(0x2f7dae, owner + 16);
    index = flags.logic(0, 4);
    test(value);
    if (!positive()) {
        field = slot(0x2f7e74, 44);
        index = pop(0x2f7e78);
        shape = pop(0x2f7e79);
        value = owner;
        owner = pop(0x2f7e7c);
        array = pop(0x2f7e7d);
        store(0x2f7e7e, s.fs_base, field);
        release(40);
        finish(0x2f7e88, 16);
        return;
    }
    owner = slot(0x2f7dbb, 68);
    do {
        field = read(0x2f7dc0, shape + 12);
        data = read(0x2f7dc3, field + index * 8);
        field = read(0x2f7dc6, owner + 4);
        push(0x2f7dc9, index);
        save(0x2f7dca, 32, data);
        data = slot(0x2f7dce, 64);
        push(0x2f7dd2, shape);
        push(0x2f7dd3, data);
        data = slot(0x2f7dd4, 76);
        push(0x2f7dd8, data);
        push(0x2f7dd9, owner);
        data = sp + 88;
        save(0x2f7dde, 52, index);
        value = read(0x2f7de2, field);
        push(0x2f7de4, data);
        call(0x2f7de5, read(0x2f7de5, value), 2);
        if (!equal(byte(0x2f7de7, value), 0, 1)) {
            field = slot(0x2f7dec, 28);
            value = read(0x2f7df0, owner);
            data = read(0x2f7df3, field);
            save(0x2f7df5, 20, value);
            call(0x2f7df9, read(0x2f7df9, data + 20), 3);
            shape = value;
            value = slot(0x2f7dfe, 64);
            field = read(0x2f7e02, value);
            data = read(0x2f7e04, field);
            call(0x2f7e06, read(0x2f7e06, data + 20), 3);
            field = read(0x2f7e09, array);
            data = slot(0x2f7e0b, 72);
            shape = flags.shift(shape, 5, 4);
            shape = plus(shape, value);
            value = slot(0x2f7e14, 20);
            value = read(0x2f7e18, value + 0x18c + shape * 4);
            push(0x2f7e1f, data);
            shape = field + index * 4;
            field = slot(0x2f7e23, 68);
            push(0x2f7e27, owner);
            push(0x2f7e28, field);
            data = sp + 40;
            push(0x2f7e2d, data);
            call(0x2f7e2e, value, 2);
            store(0x2f7e30, shape, value);
            shape = slot(0x2f7e32, 40);
            release(16);
        } else {
            value = read(0x2f7e3b, array);
            field = value + index * 4;
            save(0x2f7e40, 20, field);
            call(0x2f7e44);
            data = slot(0x2f7e49, 20);
            store(0x2f7e4d, data, value);
        }
        value = slot(0x2f7e4f, 16);
        field = read(0x2f7e53, value + 16);
        index = increment(index);
        equal(index, field);
    } while (less());
    index = pop(0x2f7e5f);
    shape = pop(0x2f7e60);
    owner = pop(0x2f7e61);
    array = pop(0x2f7e62);
    field = slot(0x2f7e63, 28);
    store(0x2f7e67, s.fs_base, field);
    release(40);
    finish(0x2f7e71, 16);
}

// 2F8030. The allocator and constructor are separate observable services.
inline void UpdateAgents::allocate() {
    auto& value = gp[0];
    auto& field = gp[1];
    auto& data = gp[2];
    enter_handler(0x2f8030, 0x37e9eb);
    push(0x2f8045, field);
    field = read(0x2f8046, allocator);
    value = read(0x2f804c, field);
    push(0x2f804e, 0x1a);
    push(0x2f8050, 40);
    call(0x2f8052, read(0x2f8052, value + 16), 3);
    store(0x2f8055, value + 4, 40, 2);
    save(0x2f805b, 0, value);
    field = slot(0x2f805e, 32);
    data = slot(0x2f8062, 28);
    push(0x2f8066, field);
    field = slot(0x2f8067, 28);
    push(0x2f806b, data);
    data = slot(0x2f806c, 28);
    push(0x2f8070, field);
    push(0x2f8071, data);
    field = value;
    save(0x2f8074, 28, 0);
    call(0x2f807c);
    field = slot(0x2f8081, 4);
    store(0x2f8085, s.fs_base, field);
    release(16);
    finish(0x2f808f);
}

// 2F7E90 and 317D20. Identical instruction spacing. A set sign bit marks
// non-owned storage. Each type has its own array offset and teardown vtable.
template<Word Entry, Word Offset, Word Handler, Word Vtable>
inline void UpdateAgents::destroy_list() {
    auto& value = gp[0];
    auto& field = gp[1];
    auto& data = gp[2];
    auto& owner = gp[6];
    enter_handler(Entry, Handler);
    push(Entry + 0x15, field);
    push(Entry + 0x16, owner);
    owner = field;
    save(Entry + 0x19, 4, owner);
    value = read(Entry + 0x1d, owner + Offset + 8);
    test(value);
    save(Entry + 0x22, 16, 0);
    if (!flags.sf) {
        field = read(Entry + 0x2c, allocator);
        data = read(Entry + 0x32, field);
        value = flags.logic(value & 0x7fffffff, 4);
        push(Entry + 0x39, 0x12);
        value = flags.shift(value, 2, 4);
        push(Entry + 0x3e, value);
        value = read(Entry + 0x3f, owner + Offset);
        push(Entry + 0x42, value);
        call(Entry + 0x43, read(Entry + 0x43, data + 20), 3);
    }
    field = slot(Entry + 0x46, 8);
    store(Entry + 0x4a, owner, Vtable);
    owner = pop(Entry + 0x50);
    store(Entry + 0x51, s.fs_base, field);
    release(16);
    finish(Entry + 0x5b);
}

// 315570. Release array storage before invoking the base destructor.
inline void UpdateAgents::release_collector() {
    auto& [value, field, data, saved, stack, frame, owner, table] = gp;
    enter_handler(0x315570, 0x37f268);
    push(0x315585, field);
    push(0x315586, owner);
    owner = field;
    save(0x315589, 4, owner);
    store(0x31558d, owner, 0x41d87c);
    value = read(0x315593, owner + 0x88);
    test(value);
    save(0x31559b, 16, 0);
    if (!flags.sf) {
        data = read(0x3155a5, owner + 0x80);
        field = read(0x3155ab, allocator);
        push(0x3155b1, table);
        table = read(0x3155b2, field);
        value = flags.logic(value & 0x7fffffff, 4);
        push(0x3155b9, 0x12);
        value = flags.shift(value, 2, 4);
        push(0x3155be, value);
        push(0x3155bf, data);
        call(0x3155c0, read(0x3155c0, table + 20), 3);
        table = pop(0x3155c3);
    }
    field = owner;
    save(0x3155c6, 16, none);
    call(0x3155ce);
    field = slot(0x3155d3, 8);
    owner = pop(0x3155d7);
    store(0x3155d8, s.fs_base, field);
    release(16);
    finish(0x3155e2);
}

// 2F8090 and 315620. Test the caller's delete bit after the destructor.
template<Word Entry, Word Category>
inline void UpdateAgents::destroy_object() {
    auto& value = gp[0];
    auto& field = gp[1];
    auto& data = gp[2];
    auto& owner = gp[6];
    push(Entry, owner);
    owner = field;
    call(Entry + 3);
    if (test(byte(Entry + 8, sp + 8) & 1, 1)) {
        data = half(Entry + 15, owner + 4);
        field = read(Entry + 19, allocator);
        value = read(Entry + 25, field);
        push(Entry + 27, Category);
        push(Entry + 29, data);
        push(Entry + 30, owner);
        call(Entry + 31, read(Entry + 31, value + 20), 3);
    }
    value = owner;
    owner = pop(Entry + 36);
    finish(Entry + 37, 4);
}
} // namespace halo2::native_frame_callbacks

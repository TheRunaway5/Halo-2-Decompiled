#pragma once

#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"

namespace halo2::native_frame_world_update {
using namespace native_frame_world_queries;

inline bool update_reference() {
    static const bool value = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_WORLD_UPDATE");
        return p && *p;
    }();
    return value;
}

template<class State> struct Update : Queries<State> {
    using Base = Queries<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::call;
    using Base::equal;
    using Base::test;
    Word byte(Word site, Word address) { return this->template read<Byte>(site, address); }
    void low(unsigned reg, Word value) { s.set(reg, value, 1, 0); }
    bool positive() const { return !flags.zf && flags.sf == flags.of; }
    Word argument(Word offset) const { return gp[4] + offset; }

    void submit();
    void initialize();
    void reconcile();
    void order();
    void filter();
    void pair_added();
    void pair_removed();
    void add_listener();
    void allow_listener();
    void remove_listener();
    void dirty_islands();
    void collect_island();
    void collect_object();
    void process_object();
    void process_deferred();
};

template<Word canonical, Word first, Word last, class State, class Method>
Word run(State &s, typename Queries<State>::Child child, Method method) {
    Update<State> frame{{s, child, first, last, first - canonical}};
    if (update_reference() || !frame.admit()) return none;
    try {
        method(frame);
        return 0;
    } catch (Resume resume) {
        return resume.pc;
    }
}

// 18C090. Both three-word vectors may alias the destination. The association
// byte retains bits of DX unless the original short handle is NONE.
template<class State> void Update<State>::initialize() {
    auto &[second, first, index, vector, stack, saved, result, object] = gp;
    push(0x18c090, vector);
    push(0x18c091, saved);
    saved = read(0x18c092, first);
    vector = result + 4;
    store(0x18c097, vector, saved);
    saved = read(0x18c099, first + 4);
    store(0x18c09c, vector + 4, saved);
    first = read(0x18c09f, first + 8);
    store(0x18c0a2, vector + 8, first);
    vector = read(0x18c0a5, second);
    first = result + 16;
    store(0x18c0aa, first, vector);
    vector = read(0x18c0ac, second + 4);
    store(0x18c0af, first + 4, vector);
    second = read(0x18c0b2, second + 8);
    flags.minus(Half(index), none, 2);
    store(0x18c0b9, first + 8, second);
    low(1, flags.zf);
    low(1, flags.increment(Byte(first), 1, true));
    push(0x18c0c1, object);
    object = read(0x18c0c2, stack + 20);
    store(0x18c0c6, result + 36, none);
    first = flags.logic(first & index, 4);
    flags.minus(object, none, 4);
    store(0x18c0d2, result, Byte(first), 1);
    if (!flags.zf) {
        index = read(0x18c0d6, stack + 16);
        first = object;
        call(0x18c0dc, 0x18c0e1);
        if (test(Byte(second), 1)) {
            second = read(0x18c0e5, 0x4ecbd0);
            first = read(0x18c0ea, second + 0x44);
            object = flags.logic(object & 0xffffu, 4);
            index = object * 3u;
            second = first + index * 4u;
            low(1, byte(0x18c0f9, second + 3));
            index = flags.shift(1, Byte(first), 4);
            if (test(index & 4u, 1)) {
                second = read(0x18c108, second + 8);
                if (test(byte(0x18c10b, second + 0x12c) & 1u, 1)) {
                    second = read(0x18c114, second + 0x154);
                    if (!equal(second, none)) store(0x18c11f, result + 36, second);
                }
            }
        }
    }
    object = pop(0x18c122);
    saved = pop(0x18c123);
    vector = pop(0x18c124);
    finish(0x18c125, 8);
}

// 18C130. The first service edits the caller's type byte. Fill the event
// after that call and publish it only when the virtual builder succeeds.
template<class State> void Update<State>::submit() {
    auto &[value, field, record, id, stack, owner, source, builder] = gp;
    stack = flags.minus(stack, 0x58, 4);
    low(0, byte(0x18c133, stack + 0x60));
    push(0x18c137, id);
    push(0x18c138, owner);
    owner = read(0x18c139, stack + 0x6c);
    id = flags.logic(0, 4);
    push(0x18c13f, id);
    field = stack + 0x70;
    push(0x18c144, field);
    push(0x18c145, source);
    store(0x18c146, stack + 0x14, id, 2);
    store(0x18c14b, stack + 0x78, Byte(value), 1);
    call(0x18c14f, 0x18c154);
    low(0, byte(0x18c154, stack + 0x6c));
    field = read(0x18c158, stack + 0x78);
    s.xmm[0] = sse::scalar(read(0x18c15c, stack + 0x70));
    low(2, Byte(value));
    low(0, flags.shift(Byte(value), 4, 1));
    low(2, flags.logic(record & 15u, 1));
    low(2, flags.logic(Byte(record) | Byte(value), 1));
    store(0x18c16c, stack + 11, Byte(record), 1);
    record = stack + 8;
    push(0x18c174, record);
    store(0x18c175, stack + 14, Byte(id), 1);
    store(0x18c179, stack + 12, Half(id), 2);
    store(0x18c17e, stack + 20, id);
    id = read(0x18c182, stack + 0x68);
    value = none;
    push(0x18c18b, owner);
    store(0x18c18c, stack + 0x38, value);
    store(0x18c190, stack + 0x3c, Half(value), 2);
    s.set(0, this->template read<Half>(0x18c195, 0x474c24), 2, 0);
    push(0x18c19b, id);
    push(0x18c19c, source);
    store(0x18c19d, stack + 0x46, Half(value), 2);
    store(0x18c1a2, stack + 0x1c, sse::bits(s.xmm[0]));
    store(0x18c1a8, stack + 0x6c, field);
    call(0x18c1ac, 0x18c1ae, read(0x18c1ac, builder));
    const bool built = test(Byte(value), 1);
    if (built) {
        value = read(0x18c1b2, stack + 0x74);
        store(0x18c1b6, stack + 0x4c, value);
        push(0x18c1ba, id);
        value = stack + 12;
        store(0x18c1bf, stack + 0x54, source);
        store(0x18c1c3, stack + 0x5c, owner);
        store(0x18c1c7, stack + 0x58, builder);
        call(0x18c1cb, 0x18c1d0);
    }
    owner = pop(built ? 0x18c1d0 : 0x18c1d8);
    if (!built) value = flags.logic(none, 4);
    id = pop(built ? 0x18c1d1 : 0x18c1dc);
    stack = flags.plus(stack, 0x58, 4);
    finish(built ? 0x18c1d5 : 0x18c1e0, 24);
}
} // namespace halo2::native_frame_world_update

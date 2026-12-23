#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {
struct Sandbox : Boundary<fp::WorldState> {
    void reset_component();
    void reverse_cast();
};

// 1CC310. Rebuild a component with its caller's flags. The incoming
// bit 5 controls both sides of the rebuild and must survive child calls.
inline void Sandbox::reset_component() {
    auto& [value, field, data, was_active, stack, base, component, body] = gp;
    value = slot(0x1cc310, 4);
    field = read(0x1cc314, objects);
    data = read(0x1cc31a, field + 0x44);
    value = index(value) * 3;
    push(0x1cc325, body);
    body = read(0x1cc326, data + value * 4 + 8);
    value = read(0x1cc32a, body + 0xb4);
    if (!equal(value, none)) {
        push(0x1cc335, was_active);
        value = index(value);
        push(0x1cc33b, component);
        component = value * 5;
        value = read(0x1cc33f, components);
        data = read(0x1cc344, value + 0x44);
        component = flags.shift(component, 5, 4);
        was_active = read(0x1cc34a, component + data + 4);
        component = plus(component, data);
        was_active = flags.right(was_active, 5, 4, false);
        set_byte(3, flags.logic(was_active & 1, 1));
        if (!flags.zf) {
            field = component;
            call(0x1cc35a);
        }
        push(0x1cc35f, component);
        call(0x1cc360);
        field = slot(0x1cc365, 0x14);
        store(0x1cc369, component + 4, field);
        value = read(0x1cc36c, body + 0xb4);
        call(0x1cc372);
        if (test(Byte(was_active), 1)) {
            field = component;
            call(0x1cc37d);
        }
        component = pop(0x1cc382);
        was_active = pop(0x1cc383);
    }
    body = pop(0x1cc384);
    finish(0x1cc385, 8);
}

// 30B980. Reverse a cast by moving the origin to its endpoint, preserving
// the length and applying the source sign mask to every component.
inline void Sandbox::reverse_cast() {
    auto& [value, field, data, saved, stack, base, owner, temp] = gp;
    const auto load = [&](Word pc, Word ptr) {
        at(pc);
        return fp::v(s.memory, ptr);
    };
    push(0x30b980, base);
    base = sp;
    sp = flags.logic(sp & ~15u, 4);
    reserve(0x3c);
    value = read(0x30b989, base + 8);
    data = read(0x30b98c, value + 0x20);
    x[0] = load(0x30b98f, value + 16);
    push(0x30b993, owner);
    owner = field;
    field = read(0x30b996, value + 0x24);
    save(0x30b999, 0x30, field);
    field = read(0x30b99d, value + 12);
    save(0x30b9a0, 12, field);
    x[1] = sse::scalar(slot(0x30b9a4, 12));
    x[2] = x[1];
    x[2] = _mm_shuffle_ps(x[2], x[1], 0);
    x[1] = load(0x30b9b1, value);
    save(0x30b9b4, 0x34, data);
    x[2] = _mm_mul_ps(x[2], x[0]);
    data = field;
    field = read(0x30b9bd, owner + 8);
    x[1] = _mm_add_ps(x[1], x[2]);
    fp::vw(s.memory, s.observe, at(0x30b9c3), sp + 16, x[1]);
    x[1] = load(0x30b9c8, 0x461960);
    save(0x30b9cf, 0x1c, data);
    x[0] = _mm_xor_ps(x[0], x[1]);
    data = sp + 16;
    fp::vw(s.memory, s.observe, at(0x30b9da), sp + 32, x[0]);
    value = read(0x30b9df, field);
    push(0x30b9e1, data);
    call(0x30b9e2, read(0x30b9e2, value + 4), 3);
    value = read(0x30b9e5, owner + 8);
    field = read(0x30b9e8, value + 4);
    store(0x30b9eb, owner + 4, field);
    owner = pop(0x30b9ee);
    sp = base;
    base = pop(0x30b9f1);
    finish(0x30b9f2, 4);
}

} // namespace halo2::native_frame_callbacks

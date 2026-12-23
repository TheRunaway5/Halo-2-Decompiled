#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {
struct UpdateComponents : Boundary<fp::WorldState> {
    void reset_suspended();
    void reset_active();
    void mark_updated();
    void begin_changes();
    void finish_changes();
};

// 1CC3F0. Objects without a component and those already carrying bit 17
// skip reconstruction. The component is resolved again by the real child.
inline void UpdateComponents::reset_suspended() {
    auto& value = gp[0];
    auto& data = gp[2];
    data = read(0x1cc3f0, objects);
    data = read(0x1cc3f6, data + 0x44);
    value = index(gp[1]) * 3;
    value = read(0x1cc403, data + value * 4 + 8);
    value = read(0x1cc407, value + 0xb4);
    if (!equal(value, none)) {
        data = read(0x1cc412, components);
        data = read(0x1cc418, data + 0x44);
        value = flags.shift(index(value) * 5, 5, 4);
        value = read(0x1cc426, value + data + 4);
        value = flags.right(value, 17, 4, false);
        if (!test(value & 1, 1)) {
            push(0x1cc431, 0);
            push(0x1cc433, gp[1]);
            call(0x1cc434);
        }
    }
    finish(0x1cc439);
}

// 1CC440. Run the type-specific notification before resolving the current
// component. The notification itself can change this object's attachment.
inline void UpdateComponents::reset_active() {
    auto& [value, field, data, body, stack, handle, row, table] = gp;
    push(0x1cc440, body);
    push(0x1cc441, handle);
    handle = slot(0x1cc442, 12);
    push(0x1cc446, row);
    value = index(handle);
    push(0x1cc44e, table);
    table = read(0x1cc44f, objects);
    field = read(0x1cc455, table + 0x44);
    value = flags.shift(value * 3, 2, 4);
    body = read(0x1cc45e, field + value + 8);
    row = field + value;
    set_byte(1, byte(0x1cc465, row + 3));
    data = flags.shift(1, Byte(field), 4);
    if (test(data & 1, 1)) {
        field = read(0x1cc474, table + 0x44);
        value = read(0x1cc477, field + value + 8);
        if (equal(byte(0x1cc47b, value + 0x34b), 1, 1) &&
            equal(byte(0x1cc484, value + 0x3dc), 3, 1)) {
            push(0x1cc48d, 0);
            value = handle;
            call(0x1cc491);
        }
    }
    value = read(0x1cc496, body + 0xb4);
    if (!equal(value, none)) {
        value = index(value);
        data = value * 5;
        value = read(0x1cc4a9, components);
        field = read(0x1cc4ae, value + 0x44);
        data = flags.shift(data, 5, 4);
        data = read(0x1cc4b4, data + field + 4);
        data = flags.right(data, 17, 4, false);
        if (test(data & 1, 1)) {
            push(0x1cc4c0, 0);
            push(0x1cc4c2, handle);
            call(0x1cc4c3);
        }
    }
    table = pop(0x1cc4c8);
    row = pop(0x1cc4c9);
    handle = pop(0x1cc4ca);
    body = pop(0x1cc4cb);
    finish(0x1cc4cc, 4);
}

// 1CC520. Increment the active-list counter only on a clear-to-set edge.
inline void UpdateComponents::mark_updated() {
    auto& value = gp[0];
    auto& field = gp[1];
    auto& data = gp[2];
    field = read(0x1cc520, objects);
    data = read(0x1cc526, field + 0x44);
    value = index(value) * 3;
    value = read(0x1cc531, data + value * 4 + 8);
    set_byte(2, byte(0x1cc535, value + 0xc0));
    field = 1;
    if (!test(data & 1, 1)) {
        store(0x1cc544, value + 0xc0, flags.logic(half(0x1cc544, value + 0xc0) | 1, 2), 2);
        value = read(0x1cc54b, 0x52be44);
        store(0x1cc550, value, increment(read(0x1cc550, value)));
    }
    finish(0x1cc552);
}

// 282BC0 and 282BE0. The service observes the current scope on entry
// and its removal on exit. Both samples come from the real 149B90.
inline void UpdateComponents::begin_changes() {
    gp[0] = slot(0x282bc0, 4);
    store(0x282bc4, 0x56dfdc, gp[0]);
    call(0x282bc9);
    store(0x282bce, 0x56dfd0, gp[0]);
    finish(0x282bd3);
}

inline void UpdateComponents::finish_changes() {
    store(0x282be0, 0x56dfdc, 0);
    call(0x282bea);
    gp[0] = flags.minus(gp[0], read(0x282bef, 0x56dfd0), 4);
    if (!flags.zf) {
        gp[1] = slot(0x282bf7, 4);
        set_byte(0, 1);
        store(0x282bfd, gp[1] + 0xae, 1, 1);
        store(0x282c03, 0x56dfcc, 1, 1);
    }
    finish(0x282c08);
}
} // namespace halo2::native_frame_callbacks

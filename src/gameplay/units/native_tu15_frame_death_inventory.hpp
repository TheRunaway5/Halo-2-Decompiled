#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"
#include "physics/runtime/native_tu15_first_person_transfer.hpp"
#include "halo2/source_first_person_action_tu15.hpp"

namespace halo2::native_frame_callbacks {
struct DeathInventory : Boundary<fp::WorldState> {
    void describe();
    void reset_timer();
    void collect_mask();
    void release_slot();
    void release_unselected();
    void release_counts();
    void release_hand();
    void start_action();
    void enter_state();
};

// D2AD0. The descriptor may overlap the unit. The final member is read
// only after publishing the three leading fields.
inline void DeathInventory::describe() {
    auto& [unit, out, handle, saved, stack, frame, rows, other] = gp;
    unit = handle;
    push(0xd2ad2, rows);
    rows = read(0xd2ad3, objects);
    rows = read(0xd2ad9, rows + 0x44);
    unit = index(unit) * 3;
    unit = read(0xd2ae4, rows + 4 * unit + 8);
    store(0xd2ae8, out, handle);
    handle = flags.logic(none, 4);
    store(0xd2aed, out + 4, handle);
    store(0xd2af0, out + 8, handle, 2);
    handle = read(0xd2af4, unit + 0x10);
    store(0xd2af7, out + 12, handle);
    rows = pop(0xd2afa);
    finish(0xd2afb);
}

// D3340. The two flag clears have separate store observations.
inline void DeathInventory::reset_timer() {
    auto& [unit, row, pool, saved, stack, frame, state, other] = gp;
    pool = read(0xd3340, objects);
    const Word scale = read(0xd3346, 0x46a130);
    x[0] = _mm_move_ss(x[0], sse::scalar(sse::multiply(sse::bits(x[0]), scale)));
    unit = index(unit);
    row = unit * 3;
    unit = read(0xd3356, pool + 0x44);
    row = flags.shift(row, 2, 4);
    unit = read(0xd335c, unit + row + 8);
    push(0xd3360, state);
    state = read(0xd3361, unit + 0x134);
    state = flags.logic(state & ~8u, 4);
    store(0xd336a, unit + 0x134, state);
    state = flags.logic(state & ~16u, 4);
    store(0xd3373, unit + 0x134, state);
    store(0xd3379, unit + 0x2b8, sse::bits(x[0]));
    pool = read(0xd3381, pool + 0x44);
    row = read(0xd3384, pool + row + 8);
    unit = read(0xd3388, row + 0xd4);
    equal(unit, none);
    state = pop(0xd3391);
    if (!flags.zf) {
        push(0xd3394, 0x800000);
        push(0xd3399, unit);
        call(0xd339a);
    }
    finish(0xd339f);
}

// DCFA0. The count and list are refreshed on each iteration. SHL uses
// the original five-bit count even when the authored list exceeds 16.
inline void DeathInventory::collect_mask() {
    auto& [group, i, offset, row, stack, match, out, excluded] = gp;
    offset = read(0xdcfa0, group + 0xe0);
    i = flags.logic(0, 4);
    test(offset);
    if (positive()) {
        push(0xdcfac, row);
        offset = flags.logic(0, 4);
        push(0xdcfaf, match);
        do {
            row = read(0xdcfb0, group + 0xe4);
            row = read(0xdcfb6, row + offset + 8);
            match = slot(0xdcfba, 12);
            if (equal(row, read(0xdcfbe, match + 0x3c))) {
                row = flags.shift(1, Byte(i), 4);
                match = Half(excluded);
                if (!test(match & row)) {
                    row = flags.shift(1, Byte(i), 4);
                    const Word mask = half(0xdcfd8, out);
                    store(0xdcfd8, out, flags.logic(mask | Half(row), 2), 2);
                }
            }
            row = read(0xdcfdb, group + 0xe0);
            i = increment(i);
            offset = plus(offset, 20);
            equal(i, row);
        } while (less());
        match = pop(0xdcfe9);
        row = pop(0xdcfea);
    }
    finish(0xdcfeb, 4);
}

// D0E10. The hand substitutions must use the post-release selections.
// In particular the service can replace the argument and the object row.
inline void DeathInventory::release_slot() {
    auto& [value, rows, data, handle, stack, slot_id, item, unit] = gp;
    value = read(0xd0e10, objects);
    rows = read(0xd0e15, value + 0x44);
    push(0xd0e18, slot_id);
    slot_id = slot(0xd0e19, 8);
    value = index(handle);
    push(0xd0e24, item);
    data = value * 3;
    value = signed_half(slot_id);
    push(0xd0e2b, unit);
    unit = read(0xd0e2c, rows + 4 * data + 8);
    item = read(0xd0e30, unit + 0x218 + 4 * value);
    if (!equal(item, none)) {
        data = read(0xd0e40, 0x4f3218);
        bool force = equal(byte(0xd0e46, data + 12), 4, 1);
        if (!force) {
            value = index(item) * 3;
            rows = read(0xd0e56, rows + 4 * value + 8);
            x[0] = sse::scalar(read(0xd0e5a, rows + 0x184));
            flags.scalar_compare(x[0], sse::scalar(read(0xd0e62, 0x46a0d0)), false);
            force = !flags.cf;
            if (!force && equal(read(0xd0e6b, data + 8), 2)) {
                value = item;
                call(0xd0e73);
                if (!test(Byte(value), 1)) {
                    value = item;
                    call(0xd0e7e);
                    force = !test(Byte(value), 1);
                }
            }
        }
        if (force) save(0xd0e87, 20, 1);
        value = slot(0xd0e8f, 20);
        push(0xd0e93, handle);
        rows = flags.logic(none, 4);
        data = slot_id;
        call(0xd0e99);
        item = unit + 0x216;
        slot_id = flags.minus(0xfffffdeau, unit, 4);
        do {
            set_half(2, signed_byte(byte(0xd0eb0, item)));
            if (equal(half(0xd0eb4, sp + 16), Half(data), 2)) {
                set_byte(0, byte(0xd0ebb, sp + 24));
                if (test(Byte(value), 1)) {
                    value = item + slot_id;
                    set_half(1, signed_byte(byte(0xd0ec6, unit + 0x212 + value)));
                    push(0xd0ecf, 0);
                    push(0xd0ed1, rows);
                    push(0xd0ed2, none);
                    push(0xd0ed4, handle);
                    call(0xd0ed5);
                    store(0xd0eda, item, Byte(value), 1);
                } else {
                    store(0xd0ede, item, 0xff, 1);
                }
            }
            item = increment(item);
            data = item + slot_id;
            equal(data, 2);
        } while (less());
    }
    unit = pop(0xd0eea);
    item = pop(0xd0eeb);
    slot_id = pop(0xd0eec);
    finish(0xd0eed, 12);
}

inline void DeathInventory::release_unselected() {
    auto& [value, rows, data, handle, stack, frame, i, unit] = gp;
    rows = read(0xd11d0, objects);
    data = read(0xd11d6, rows + 0x44);
    push(0xd11d9, handle);
    handle = value;
    value = index(value);
    push(0xd11e1, i);
    value *= 3;
    push(0xd11e5, unit);
    unit = read(0xd11e6, data + 4 * value + 8);
    i = flags.logic(0, 4);
    do {
        value = signed_byte(byte(0xd11f0, unit + 0x212));
        if (!equal(i, value)) {
            rows = signed_byte(byte(0xd11fb, unit + 0x213));
            if (!equal(i, rows)) {
                push(0xd1206, 0);
                push(0xd1208, 0);
                push(0xd120a, i);
                call(0xd120b);
            }
        }
        i = increment(i);
        equal(i, 4);
    } while (less());
    unit = pop(0xd1216);
    i = pop(0xd1217);
    handle = pop(0xd1218);
    finish(0xd1219);
}

// D1020. Two authored types share the same construction scratch. The saved
// count pointer and definition are deliberately reloaded after the child.
inline void DeathInventory::release_counts() {
    auto& [value, offset, data, row, stack, handle, item, info] = gp;
    reserve(0xd8);
    push(0xd1026, row);
    push(0xd1027, handle);
    handle = slot(0xd1028, 0xe4);
    value = index(handle);
    row = value * 3;
    value = read(0xd1039, objects);
    offset = read(0xd103e, value + 0x44);
    row = flags.shift(row, 2, 4);
    value = read(0xd1044, offset + row + 8);
    offset = flags.logic(0, 4);
    value = plus(value, 0x23e);
    push(0xd104f, item);
    data = value;
    push(0xd1052, info);
    save(0xd1053, 16, offset);
    save(0xd1057, 20, offset);
    save(0xd105b, 32, value);
    save(0xd105f, 24, data);
    do {
        item = read(0xd1070, 0x4ecc1c);
        info = read(0xd1076, item + 0x100);
        bool available = test(info);
        if (available) {
            info = read(0xd1084, item + 0x104);
            info = plus(info, offset);
            save(0xd108c, 28, info);
            available = !flags.zf;
        }
        if (available) {
            item = slot(0xd1096, 16);
            equal(byte(0xd109a, value + item), 0, 1);
            available = positive();
        }
        if (available) {
            do {
                data = read(0xd10b0, 0x4f3218);
                if (!equal(byte(0xd10b6, data + 12), 4, 1)) {
                    value = read(0xd10c0, info + 32);
                    push(0xd10c3, 0);
                    push(0xd10c5, handle);
                    push(0xd10c6, value);
                    item = sp + 0x30;
                    call(0xd10cb);
                    offset = item;
                    push(0xd10d2, offset);
                    call(0xd10d3);
                    item = value;
                    if (!equal(item, none)) {
                        push(0xd10e3, handle);
                        call(0xd10e4);
                        value = item;
                        call(0xd10eb);
                        data = read(0xd10f0, objects);
                        offset = read(0xd10f6, data + 0x44);
                        value = index(item) * 3;
                        data = read(0xd1103, offset + 4 * value + 8);
                        value = read(0xd1107, data);
                        data = read(0xd1109, definitions);
                        offset = read(0xd110f, offset + row + 8);
                        value = tag(value);
                        value = read(0xd111b, data + value + 8);
                        set_byte(2, byte(0xd111f, offset + 0x136));
                        info = flags.logic(0, 4);
                        if (test(data & 1, 1)) info = 1;
                        if (equal(read(0xd1131, value + 0x38), none)) info = 1;
                        value = item;
                        call(0xd113e);
                        push(0xd1143, none);
                        value = item;
                        call(0xd1147);
                        if (equal(info, 1)) {
                            push(0xd1151, item);
                            call(0xd1152);
                        } else {
                            value = flags.logic(0, 4);
                            info = flags.minus(info, 2, 4);
                            if (flags.zf) value = 0xa0005ad;
                            else {
                                info = flags.increment(info, 4, true);
                                if (flags.zf) value = 0x9000536;
                            }
                            push(0xd116f, 0x3f800000);
                            push(0xd1174, item);
                            offset = handle;
                            call(0xd1177);
                        }
                        info = slot(0xd117c, 28);
                    }
                }
                data = slot(0xd1180, 24);
                set_byte(1, byte(0xd1184, data));
                set_byte(1, flags.increment(Byte(offset), 1, true));
                set_byte(0, Byte(offset));
                test(Byte(value), 1);
                store(0xd118c, data, Byte(offset), 1);
            } while (positive());
            offset = slot(0xd1194, 20);
            value = slot(0xd1198, 32);
        }
        info = slot(0xd119c, 16);
        info = increment(info);
        offset = plus(offset, 0x2c);
        data = increment(data);
        equal(offset, 0x58);
        save(0xd11a8, 16, info);
        save(0xd11ac, 20, offset);
        save(0xd11b0, 24, data);
    } while (less());
    info = pop(0xd11ba);
    item = pop(0xd11bb);
    handle = pop(0xd11bc);
    row = pop(0xd11bd);
    release(0xd8);
    finish(0xd11c4, 4);
}

// EA9B0. The selected hand and the action ID use the original low byte,
// not the full incoming register.
inline void DeathInventory::release_hand() {
    auto& [value, rows, id, action, stack, unit, selected, hand] = gp;
    push(0xea9b0, action);
    set_byte(3, Byte(value));
    value = flags.logic(0, 4);
    test(Byte(action), 1);
    set_byte(0, flags.zf);
    push(0xea9ba, unit);
    unit = read(0xea9bb, objects);
    rows = read(0xea9c1, unit + 0x44);
    push(0xea9c4, hand);
    hand = value;
    value = slot(0xea9c7, 16);
    value = flags.shift(index(value) * 3, 2, 4);
    rows = read(0xea9d6, rows + value + 8);
    set_half(2, signed_byte(byte(0xea9da, rows + 0x212 + hand)));
    if (!equal(Half(id), none, 2)) {
        id = signed_half(id);
        push(0xea9ec, selected);
        selected = read(0xea9ed, rows + 0x218 + 4 * id);
        if (!equal(selected, none)) {
            rows = read(0xea9f9, unit + 0x44);
            unit = read(0xea9fc, rows + value + 8);
            value = selected;
            call(0xeaa02);
            push(0xeaa07, 1);
            push(0xeaa09, selected);
            call(0xeaa0a);
            value = index(selected);
            id = value * 3;
            value = read(0xeaa19, objects);
            rows = read(0xeaa1e, value + 0x44);
            id = read(0xeaa21, rows + 4 * id + 8);
            push(0xeaa25, selected);
            store(0xeaa26, id + 0x16e, 0, 2);
            call(0xeaa2f);
            value = selected;
            call(0xeaa36);
            rows = slot(0xeaa3b, 20);
            set_byte(3, flags.minus(0, Byte(action), 1));
            store(0xeaa41, unit + 0x212 + hand, 0xff, 1);
            action = flags.borrow(action, action, 4);
            action = plus(action, 0x19);
            value = action;
            call(0xeaa50);
        }
        selected = pop(0xeaa55);
    }
    hand = pop(0xeaa56);
    unit = pop(0xeaa57);
    action = pop(0xeaa58);
    finish(0xeaa59, 4);
}

// 16B736. Preserve the observer before any stack mutation. If that
// observer changes the instruction services, resume at the first push.
inline void DeathInventory::start_action() {
    SourceFirstPersonActionObserverTu15::entry(s.memory, s.save(), s.services);
    if (!admitted()) throw native_frame_world_queries::Resume{0x16b736};
    auto& [value, offset, data, action, stack, frame, state, hand] = gp;
    push(0x16b736, frame);
    frame = sp;
    push(0x16b739, offset);
    offset = action;
    call(0x16b73c);
    equal(read(0x16b741, frame + 8), none);
    store(0x16b745, frame - 4, value);
    if (flags.zf) {
        if (!equal(read(0x16b7fc, frame + 12), none)) {
            push(0x16b802, value);
            push(0x16b803, read(0x16b803, frame + 12));
            call(0x16b806);
        }
    } else {
        value = read(0x16b74e, frame + 8);
        offset = read(0x16b751, frame + 16);
        value = flags.product(value, 0x20cc);
        value = plus(value, read(0x16b75a, 0x4f6498));
        offset = flags.product(offset, 0x1010);
        equal(action, 1);
        push(0x16b769, state);
        state = offset + value + 12;
        if (flags.zf) {
            value = state + 0xe8;
            x[0] = sse::scalar(read(0x16b79f, value));
            x[0] = sse::scalar(sse::add(sse::bits(x[0]), read(0x16b7a3, 0x46a12c)));
            store(0x16b7ab, state + 0xf2, 4, 2);
            store(0x16b7b4, value, sse::bits(x[0]));
        } else {
            equal(action, 0x13);
            if (positive()) {
                equal(action, 0x15);
                bool both_hands = !positive();
                if (!both_hands) {
                    equal(action, 0x17);
                    if (positive()) {
                        equal(action, 0x19);
                        both_hands = !positive();
                    }
                }
                if (both_hands) {
                    push(0x16b784, hand);
                    hand = flags.logic(0, 4);
                    do {
                        push(0x16b787, hand);
                        push(0x16b788, read(0x16b788, frame + 8));
                        call(0x16b78b);
                        hand = increment(hand);
                        equal(hand, 2);
                    } while (less());
                    hand = pop(0x16b796);
                }
            }
        }
        if (!equal(read(0x16b7b8, state + 0x1008), none)) {
            value = signed_half(half(0x16b7c1, state + 0x100c));
            equal(value, read(0x16b7c8, frame - 4));
            store(0x16b7cb, frame + 12, 1, 1);
            if (flags.zf) store(0x16b7d1, frame + 12, 0, 1);
        } else {
            store(0x16b7d1, frame + 12, 0, 1);
        }
        equal(action, 10);
        state = pop(0x16b7d8);
        if (!less()) {
            equal(action, 12);
            if (!positive()) store(0x16b7e0, frame + 12, 0, 1);
        }
        value = read(0x16b7e4, frame - 4);
        if (!equal(value, none)) enter_state();
    }
    sp = frame;
    frame = pop(0x16b80b);
    finish(0x16b80c, 12);
}

inline void DeathInventory::enter_state() {
    if (native_first_person_transfer::state(s,cursor,native_first_person_transfer::Caller::inventory)) {
        if (!admitted()) throw native_frame_world_queries::Resume{0x16b7fa};
        return;
    }
    const auto& frame=gp[5];
    push(0x16b7ec, read(0x16b7ec, frame + 12));
    push(0x16b7ef, read(0x16b7ef, frame + 16));
    push(0x16b7f2, read(0x16b7f2, frame + 8));
    call(0x16b7f5);
}
} // namespace halo2::native_frame_callbacks

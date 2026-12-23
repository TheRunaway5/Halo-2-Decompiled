#pragma once

#include "physics/runtime/native_tu15_frame_update_agents.hpp"

namespace halo2::native_frame_callbacks {
struct UpdateIslands : UpdateAgents {
    void remove_entry();
    void remove_body();
    void remove_phantom();
    void filter_pairs();
    Word decrement(Word value) const { return flags.increment(value, 4, true); }
    void release_reference(Word& object, Word push_pc) {
        push(push_pc, object);
        call(push_pc + 1);
        release(4);
        if (test(Byte(gp[0]), 1)) store(push_pc + 13, object + 6, 1, 2);
        else {
            gp[0] = read(push_pc + 21, object);
            push(push_pc + 23, 1);
            gp[1] = object;
            call(push_pc + 27, read(push_pc + 27, gp[0]), 2);
        }
    }
};

// 320150. Swap-remove the body from its current island and repair the
// moved index, including the remove-last case. Both virtual updates occur
// before the island is marked dirty.
inline void UpdateIslands::remove_entry() {
    auto& [value, field, data, saved, stack, frame, island, index] = gp;
    value = slot(0x320150, 4);
    push(0x320154, island);
    island = field;
    field = read(0x320157, island + 0x3c);
    data = read(0x32015a, island + 0x40);
    data = read(0x32015d, field + data * 4 - 4);
    push(0x320161, index);
    index = read(0x320162, value + 0x58);
    store(0x320165, field + index * 4, data);
    field = read(0x320168, value + 0x58);
    data = read(0x32016b, island + 0x3c);
    data = read(0x32016e, data + field * 4);
    store(0x320171, data + 0x58, field);
    store(0x320174, island + 0x40, decrement(read(0x320174, island + 0x40)));
    store(0x320177, value + 0x44, 0);
    store(0x32017e, value + 0x58, none);
    value = read(0x320185, value + 0x3c);
    data = read(0x320188, value);
    index = read(0x32018a, island);
    field = value;
    call(0x32018e, read(0x32018e, data + 20), 3);
    value = flags.minus(0, value, 4);
    push(0x320193, value);
    field = island;
    call(0x320196, read(0x320196, index + 16), 3);
    index = pop(0x320199);
    store(0x32019a, island + 0x28, 1, 1);
    island = pop(0x32019e);
    finish(0x32019f, 4);
}

// 318360. Remove the empty island from the appropriate world list. Drain
// pending releases in the same order, retaining static cache references.
inline void UpdateIslands::remove_body() {
    auto& [value, field, data, saved, stack, index, world, island] = gp;
    value = slot(0x318360, 4);
    push(0x318364, index);
    push(0x318365, world);
    push(0x318366, island);
    island = read(0x318367, value + 0x44);
    world = field;
    push(0x31836c, value);
    field = island;
    store(0x31836f, value + 8, 0);
    call(0x318376);
    if (!equal(read(0x31837b, island + 0x24), none)) {
        value = read(0x318381, island + 0x40);
        if (!test(value)) {
            set_byte(0, byte(0x318388, island + 0x29));
            if (!test(Byte(value), 1)) {
                value = read(0x31838f, world + 20);
                field = read(0x318392, world + 24);
                field = read(0x318395, value + field * 4 - 4);
                data = read(0x318399, island + 0x24);
                store(0x31839c, value + data * 4, field);
                value = read(0x31839f, island + 0x24);
                data = read(0x3183a2, world + 20);
                field = read(0x3183a5, data + value * 4);
                store(0x3183a8, field + 0x24, value);
                store(0x3183ab, world + 24, decrement(read(0x3183ab, world + 24)));
            } else {
                value = read(0x3183b0, world + 8);
                data = read(0x3183b3, world + 12);
                data = read(0x3183b6, value + data * 4 - 4);
                field = read(0x3183ba, island + 0x24);
                store(0x3183bd, value + field * 4, data);
                value = read(0x3183c0, island + 0x24);
                field = read(0x3183c3, world + 8);
                data = read(0x3183c6, field + value * 4);
                store(0x3183c9, data + 0x24, value);
                store(0x3183cc, world + 12, decrement(read(0x3183cc, world + 12)));
            }
            value = read(0x3183cf, island);
            push(0x3183d1, 1);
            field = island;
            call(0x3183d5, read(0x3183d5, value), 2);
        }
    }
    value = read(0x3183d7, world + 0x118);
    index = flags.logic(0, 4);
    test(value);
    if (positive()) {
        do {
            field = read(0x3183f0, world + 0x114);
            field = read(0x3183f6, field + index * 4);
            call(0x3183f9);
            data = read(0x3183fe, world + 0x114);
            island = read(0x318404, data + index * 4);
            store(0x318407, island + 6, flags.increment(half(0x318407, island + 6), 2, true), 2);
            if (equal(half(0x31840b, island + 6), 0, 2)) release_reference(island, 0x318412);
            value = read(0x31842f, world + 0x118);
            index = increment(index);
            equal(index, value);
        } while (less());
    }
    island = pop(0x31843a);
    store(0x31843b, world + 0x118, 0);
    world = pop(0x318445);
    index = pop(0x318446);
    finish(0x318447, 4);
}

// 318680. Remove broadphase pairs before notifying the listener list.
// The original swap removal still uses index -1 when no match is found.
inline void UpdateIslands::remove_phantom() {
    auto& [value, field, data, saved, stack, array, world, object] = gp;
    enter_handler(0x318680, 0x37f4f8);
    reserve(20);
    push(0x318698, array);
    push(0x318699, world);
    world = field;
    value = read(0x31869c, world + 0x234);
    push(0x3186a2, object);
    push(0x3186a3, value);
    field = sp + 16;
    call(0x3186a8);
    object = slot(0x3186ad, 48);
    value = object + 12;
    test(value);
    save(0x3186b6, 40, 0);
    value = !flags.zf ? plus(value, 16) : flags.logic(0, 4);
    field = read(0x3186c7, world + 0xc4);
    data = read(0x3186cd, field);
    array = sp + 12;
    push(0x3186d3, array);
    push(0x3186d4, value);
    call(0x3186d5, read(0x3186d5, data + 12), 3);
    value = slot(0x3186d8, 16);
    if (test(value)) {
        push(0x3186e0, value);
        value = slot(0x3186e1, 16);
        push(0x3186e5, value);
        call(0x3186e6);
        value = read(0x3186eb, world + 0xd0);
        release(8);
        value = test(value) ? plus(value, 8) : flags.logic(0, 4);
        field = slot(0x3186ff, 16);
        data = slot(0x318703, 12);
        push(0x318707, value);
        push(0x318708, field);
        field = read(0x318709, world + 0x138);
        push(0x31870f, data);
        push(0x318710, 0);
        push(0x318712, 0);
        call(0x318714);
    }
    push(0x318719, object);
    push(0x31871a, world);
    call(0x31871b);
    release(8);
    store(0x318723, object + 6, flags.increment(half(0x318723, object + 6), 2, true), 2);
    equal(half(0x318727, object + 6), 0, 2);
    store(0x31872c, object + 8, 0);
    if (flags.zf) release_reference(object, 0x318735);
    field = read(0x318752, world + 0x124);
    value = flags.logic(0, 4);
    test(field);
    bool found = false;
    if (positive()) {
        data = read(0x31875e, world + 0x120);
        do {
            if (equal(read(0x318764, data), object)) {
                found = true;
                break;
            }
            value = increment(value);
            data = plus(data, 4);
            equal(value, field);
        } while (less());
    }
    if (!found) value = flags.logic(none, 4);
    field = read(0x318773, world + 0x124);
    field = decrement(field);
    store(0x31877a, world + 0x124, field);
    world = read(0x318780, world + 0x120);
    field = read(0x318786, world + field * 4);
    store(0x318789, world + value * 4, field);
    field = sp + 12;
    save(0x318790, 40, none);
    call(0x318798);
    field = slot(0x31879d, 32);
    object = pop(0x3187a1);
    world = pop(0x3187a2);
    array = pop(0x3187a3);
    store(0x3187a4, s.fs_base, field);
    release(32);
    finish(0x3187ae, 4);
}

// 3181E0. Query candidate pairs, then either report the range directly
// or collect, process and free individual pair lists in their source order.
inline void UpdateIslands::filter_pairs() {
    auto& [value, field, data, zero, stack, object, world, index] = gp;
    enter_handler(0x3181e0, 0x37f4a0);
    reserve(56);
    push(0x3181f8, zero);
    push(0x3181f9, object);
    push(0x3181fa, world);
    world = field;
    value = read(0x3181fd, world + 0x234);
    push(0x318203, index);
    push(0x318204, value);
    field = sp + 20;
    call(0x318209);
    object = slot(0x31820e, 88);
    value = read(0x318212, object + 12);
    index = object + 12;
    zero = flags.logic(0, 4);
    equal(value, zero);
    save(0x31821c, 80, zero);
    if (!flags.zf) {
        field = read(0x318226, world + 0xc4);
        data = read(0x31822c, field);
        value = sp + 16;
        push(0x318232, value);
        value = index + 16;
        push(0x318236, value);
        call(0x318237, read(0x318237, data + 12), 3);
        value = slot(0x31823a, 20);
        equal(value, zero);
        if (positive()) {
            if (equal(byte(0x318246, object + 64), Byte(zero), 1)) {
                data = slot(0x318322, 16);
                field = read(0x318326, object + 68);
                push(0x318329, value);
                push(0x31832a, data);
                push(0x31832b, zero);
                push(0x31832c, zero);
                call(0x31832d);
            } else {
                field = sp + 56;
                save(0x318253, 36, 0x41d9a0);
                save(0x31825b, 44, field);
                save(0x31825f, 48, zero);
                save(0x318263, 52, 0x80000004);
                save(0x31826b, 40, index);
                value = read(0x31826f, world + 0x138);
                data = sp + 36;
                store(0x318279, value + 36, data);
                value = read(0x31827c, world + 0xd0);
                equal(value, zero);
                store(0x318284, sp + 80, 1, 1);
                value = !flags.zf ? plus(value, 8) : flags.logic(0, 4);
                field = slot(0x318292, 16);
                push(0x318296, value);
                value = slot(0x318297, 24);
                push(0x31829b, value);
                push(0x31829c, field);
                field = read(0x31829d, world + 0x138);
                push(0x3182a3, zero);
                push(0x3182a4, zero);
                call(0x3182a5);
                world = read(0x3182aa, world + 0x138);
                value = world + 0x100;
                store(0x3182b6, world + 36, value);
                value = slot(0x3182b9, 48);
                index = flags.logic(0, 4);
                equal(value, zero);
                if (positive()) {
                    do {
                        data = slot(0x3182c3, 44);
                        field = read(0x3182c7, data + index * 4);
                        value = read(0x3182ca, field + 0x90);
                        push(0x3182d0, value);
                        value = read(0x3182d1, field + 0x8c);
                        world = field + 0x8c;
                        push(0x3182dd, value);
                        push(0x3182de, zero);
                        push(0x3182df, zero);
                        call(0x3182e0);
                        value = read(0x3182e5, world + 8);
                        value = flags.logic(value & 0x7fffffff, 4);
                        // The mask clears SF and OF. Retain the source
                        // comparison and its allocator callback boundary.
                        if (less()) {
                            value = plus(value, value);
                            field = flags.logic(0, 4);
                            equal(value, zero);
                            set_byte(1, flags.zf || less());
                            push(0x3182f8, 8);
                            field = decrement(field);
                            value = flags.logic(value & field, 4);
                            push(0x3182fd, value);
                            push(0x3182fe, world);
                            call(0x3182ff);
                            release(12);
                        }
                        store(0x318307, world + 4, zero);
                        value = slot(0x31830a, 48);
                        index = increment(index);
                        equal(index, value);
                    } while (less());
                }
                field = sp + 36;
                store(0x318317, sp + 80, Byte(zero), 1);
                call(0x31831b);
            }
        }
    }
    field = sp + 16;
    save(0x318336, 80, none);
    call(0x31833e);
    field = slot(0x318343, 72);
    index = pop(0x318347);
    world = pop(0x318348);
    object = pop(0x318349);
    zero = pop(0x31834a);
    store(0x31834b, s.fs_base, field);
    release(68);
    finish(0x318355, 4);
}
} // namespace halo2::native_frame_callbacks

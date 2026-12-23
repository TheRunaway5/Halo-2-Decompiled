#pragma once

namespace halo2::native_frame_world_factory {

template<class State> void Factory<State>::initialize_info() {
    auto &info = gp[0];
    auto &zero = gp[1];
    info = zero;
    zero = flags.logic(0, 4);
    store(0x31fca4, info + 12, zero);
    store(0x31fca7, info + 16, zero);
    store(0x31fcaa, info + 20, 0x80000000);
    store(0x31fcb1, info, zero);
    store(0x31fcb3, info + 4, zero);
    store(0x31fcb6, info + 8, 1, 1);
    finish(0x31fcba);
}

template<class State> template<bool entity> void Factory<State>::default_info() {
    constexpr Word entry = entity ? 0x31fd30 : 0x31fcd0;
    auto &info = gp[6];
    push(entry, info);
    info = gp[1];
    call(entry + 3, entry + 8);
    if constexpr (entity) {
        store(0x31fd38, info + 24, 1, 1);
        store(0x31fd3c, info + 26, 0xffff, 2);
    }
    gp[0] = info;
    constexpr Word tail = entity ? 0x31fd44 : 0x31fcda;
    info = pop(tail);
    finish(tail + 1);
}

// 31B3E0. Build the rigid body defaults atop the entity descriptor.
// Leave the padding intact and publish the identity tensor using the
// original vector writes followed by the three diagonal assignments.
template<class State> void Factory<State>::default_body() {
    auto &value = gp[0];
    auto &info = gp[6];
    auto &zero = s.xmm[0];
    push(0x31b3e0, info);
    info = gp[1];
    call(0x31b3e3, 0x31b3e8);
    zero = _mm_setzero_ps();
    store_vector(0x31b3eb, info + 32, zero);
    store_vector(0x31b3ef, info + 48, zero);
    value = 0x3f800000;
    store(0x31b3f8, info + 60, value);
    for (Word i = 0; i < 5; ++i) store_vector(0x31b3fb + i * 4, info + 64 + i * 16, zero);
    store(0x31b412, info + 96, value);
    store(0x31b415, info + 116, value);
    store(0x31b418, info + 136, value);
    store(0x31b41e, info + 160, value);
    store_vector(0x31b424, info + 144, zero);
    store(0x31b42b, info + 164, 0);
    store(0x31b435, info + 168, 0x3d4ccccd);
    store(0x31b43f, info + 172, 0x3f000000);
    store(0x31b449, info + 176, 0x3ecccccd);
    store(0x31b453, info + 180, 1, 1);
    store(0x31b45a, info + 181, 2, 1);
    value = info;
    info = pop(0x31b463);
    finish(0x31b464);
}

// 31C450. Search in registration order. A miss stores zero after
// popping three registers. A hit shifts each following record one slot
// and publishes the removed value only after the entire shift.
template<class State> void Factory<State>::remove_property() {
    auto &[result, object, index, key, stack, total, end, data] = gp;
    stack = flags.minus(stack, 8, 4);
    push(0x31c453, key);
    push(0x31c454, total);
    push(0x31c455, end);
    end = read(0x31c456, object + 52);
    result = flags.logic(0, 4);
    test(end);
    push(0x31c45d, data);
    bool found = false;
    if (greater()) {
        data = read(0x31c460, object + 48);
        key = read(0x31c463, stack + 32);
        index = data;
        do {
            if (equal(read(0x31c470, index), key)) {
                found = true;
                break;
            }
            result = flags.increment(result, 4, false);
            index = flags.plus(index, 8, 4);
            flags.minus(result, end, 4);
        } while (less());
    }
    if (!found) {
        result = read(0x31c47c, stack + 28);
        data = pop(0x31c480);
        end = pop(0x31c481);
        total = pop(0x31c482);
        store(0x31c483, result, 0);
        key = pop(0x31c489);
        stack = flags.plus(stack, 8, 4);
        return finish(0x31c48d, 8);
    }
    total = read(0x31c490, object + 52);
    index = read(0x31c493, data + result * 8);
    data = read(0x31c496, data + result * 8 + 4);
    total = flags.increment(total, 4, true);
    end = total;
    flags.minus(result, end, 4);
    store(0x31c49f, stack + 16, index);
    store(0x31c4a3, object + 52, total);
    index = result;
    while (less()) {
        result = read(0x31c4b0, object + 48);
        end = read(0x31c4b3, result + 8 + index * 8);
        result += index * 8;
        store(0x31c4ba, result, end);
        end = read(0x31c4bc, result + 12);
        store(0x31c4bf, result + 4, end);
        result = read(0x31c4c2, object + 52);
        index = flags.increment(index, 4, false);
        flags.minus(index, result, 4);
    }
    result = read(0x31c4ca, stack + 28);
    store(0x31c4ce, result, data);
    data = pop(0x31c4d0);
    end = pop(0x31c4d1);
    total = pop(0x31c4d2);
    key = pop(0x31c4d3);
    stack = flags.plus(stack, 8, 4);
    finish(0x31c4d7, 8);
}

// 1D7560. Remove an existing owner before appending the new one
// through the existing World property service.
template<class State> void Factory<State>::set_owner() {
    auto &[index, count, cursor, saved, stack, frame, object, unused] = gp;
    push(0x1d7560, count);
    count = read(0x1d7561, object + 52);
    index = flags.logic(0, 4);
    test(count);
    if (greater()) {
        cursor = read(0x1d756a, object + 48);
        do {
            if (equal(read(0x1d7570, cursor), 0x2001)) {
                push(0x1d7582, 0x2001);
                index = stack + 4;
                push(0x1d758b, index);
                count = object;
                call(0x1d758e, 0x1d7593);
                break;
            }
            index = flags.increment(index, 4, false);
            cursor = flags.plus(cursor, 8, 4);
            flags.minus(index, count, 4);
        } while (less());
    }
    count = read(0x1d7593, stack + 8);
    push(0x1d7597, count);
    push(0x1d7598, 0x2001);
    count = object;
    call(0x1d759f, 0x1d75a4);
    count = pop(0x1d75a4);
    finish(0x1d75a5, 4);
}

// 31C570. Reserve eight bytes per key-value pair. A source descriptor
// may refer to the destination bank, so reread its pointer and count.
template<class State> void Factory<State>::copy_properties() {
    auto &[capacity, object, key, count, stack, frame, info, bank] = gp;
    key = read(0x31c570, object + 40);
    push(0x31c573, count);
    push(0x31c574, info);
    info = read(0x31c575, stack + 12);
    capacity = read(0x31c579, info);
    flags.minus(key, capacity, 4);
    push(0x31c57d, bank);
    if (!flags.zf) store(0x31c580, object + 40, capacity);
    capacity = read(0x31c583, object + 56);
    count = read(0x31c586, info + 16);
    bank = object + 48;
    capacity = flags.logic(capacity & 0x7fffffff, 4);
    flags.minus(capacity, count, 4);
    if (less()) {
        capacity = flags.plus(capacity, capacity, 4);
        flags.minus(count, capacity, 4);
        if (!less()) capacity = count;
        push(0x31c59d, 8);
        push(0x31c59f, capacity);
        push(0x31c5a0, bank);
        call(0x31c5a1, 0x31c5a6);
        stack = flags.plus(stack, 12, 4);
    }
    store(0x31c5a9, bank + 4, count);
    object = read(0x31c5ac, info + 16);
    capacity = flags.logic(0, 4);
    test(object);
    if (greater()) {
        do {
            object = read(0x31c5b5, info + 12);
            key = read(0x31c5b8, object + capacity * 8);
            count = read(0x31c5bb, bank);
            object += capacity * 8;
            object = read(0x31c5c0, object + 4);
            store(0x31c5c3, count + capacity * 8, key);
            store(0x31c5c6, count + capacity * 8 + 4, object);
            object = read(0x31c5ca, info + 16);
            capacity = flags.increment(capacity, 4, false);
            flags.minus(capacity, object, 4);
        } while (less());
    }
    bank = pop(0x31c5d2);
    info = pop(0x31c5d3);
    count = pop(0x31c5d4);
    finish(0x31c5d5, 4);
}

// 31C640. Establish the collidable before retaining its shape, then
// delegate property storage to 31C570 with the same authored descriptor.
template<class State> void Factory<State>::collidable() {
    auto &[value, target, info, unused, stack, frame, object, shape] = gp;
    push(0x31c640, none);
    push(0x31c642, 0x37fa53);
    value = read(0x31c647, s.fs_base);
    push(0x31c64d, value);
    store(0x31c64e, s.fs_base, stack);
    push(0x31c655, target);
    push(0x31c656, object);
    object = target;
    push(0x31c659, shape);
    store(0x31c65a, stack + 8, object);
    store(0x31c65e, object + 6, 1, 2);
    info = read(0x31c664, stack + 28);
    store(0x31c668, object, 0x41d840);
    value = flags.logic(0, 4);
    store(0x31c670, object + 8, value);
    target = signed_byte(0x31c673, info + 8);
    shape = read(0x31c677, info + 4);
    store(0x31c67a, object + 12, shape);
    store(0x31c67d, object + 20, value);
    store(0x31c680, object + 24, value);
    store(0x31c683, object + 16, none);
    store(0x31c68a, object + 28, value);
    store(0x31c68d, object + 36, target);
    store(0x31c690, object + 32, value);
    store(0x31c693, object + 40, value);
    store(0x31c696, object + 44, value);
    store(0x31c699, stack + 20, value);
    store(0x31c69d, object + 48, value);
    store(0x31c6a0, object + 52, value);
    store(0x31c6a3, object + 56, 0x80000000);
    target = read(0x31c6aa, object + 12);
    flags.minus(target, value, 4);
    store(0x31c6af, stack + 20, 1, 1);
    store(0x31c6b4, object + 44, object);
    if (!flags.zf) store(0x31c6b9, target + 6, flags.increment(half(0x31c6b9, target + 6), 2, false), 2);
    push(0x31c6bd, info);
    target = object;
    call(0x31c6c0, 0x31c6c5);
    target = read(0x31c6c5, stack + 12);
    shape = pop(0x31c6c9);
    value = object;
    object = pop(0x31c6cc);
    store(0x31c6cd, s.fs_base, target);
    stack = flags.plus(stack, 16, 4);
    finish(0x31c6d7, 4);
}

template<class State> void Factory<State>::construct_entity() {
    auto &[value, target, material, unused, stack, frame, entity, info] = gp;
    push(0x315f00, entity);
    push(0x315f01, info);
    info = read(0x315f02, stack + 12);
    push(0x315f06, info);
    entity = target;
    call(0x315f09, 0x315f0e);
    store(0x315f0e, entity, 0x41d914);
    store(0x315f14, entity + 76, 0x3f000000);
    store(0x315f1b, entity + 80, 0x3ecccccd);
    store(0x315f22, entity + 104, 0x80000001);
    value = entity + 108;
    store(0x315f2c, entity + 96, value);
    value = flags.logic(0, 4);
    store(0x315f31, entity + 100, value);
    store(0x315f34, entity + 112, value);
    store(0x315f37, entity + 116, value);
    target = 0x80000000;
    store(0x315f3f, entity + 120, target);
    store(0x315f42, entity + 124, value);
    store(0x315f45, entity + 128, value);
    store(0x315f4b, entity + 132, target);
    store(0x315f51, entity + 136, value);
    store(0x315f57, entity + 140, value);
    store(0x315f5d, entity + 144, target);
    store(0x315f63, entity + 148, value);
    store(0x315f69, entity + 152, value);
    store(0x315f6f, entity + 156, target);
    store(0x315f75, entity + 44, entity);
    low(1, byte(0x315f78, info + 24));
    store(0x315f7b, entity + 68, value);
    store(0x315f7e, entity + 64, Byte(value), 1);
    store(0x315f81, entity + 72, Byte(target), 1);
    s.set(2, half(0x315f84, info + 26), 2, 0);
    store(0x315f88, entity + 84, value);
    info = pop(0x315f8b);
    store(0x315f8c, entity + 92, Half(material), 2);
    store(0x315f90, entity + 88, none);
    value = entity;
    entity = pop(0x315f99);
    finish(0x315f9a, 4);
}

} // namespace halo2::native_frame_world_factory

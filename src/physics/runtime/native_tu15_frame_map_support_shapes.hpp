#pragma once

namespace halo2::native_frame_map_support {
// 1806F0. Link fields carry salted handles. Reacquire the pool after the
// first write and tail-call the real datum owner with the original frame.
template<class State> void Frame<State>::retire_render_row() {
    auto &[handle, row, pool, previous, stack, base, link, data] = gp;
    const auto offset = [&](Word datum) { return flags.shift(flags.logic(datum & 0xffff, 4), 6, 4); };
    pool = read(0x1806f0, 0x4f7220);
    push(0x1806f6, link);
    row = flags.logic(handle & 0xffff, 4);
    push(0x1806ff, data);
    data = read(0x180700, pool + 0x44);
    row = flags.shift(row, 6, 4);
    link = read(0x180706, row + data + 0x34);
    row = flags.plus(row, data, 4);
    if (!equal(link, none)) {
        push(0x180711, previous);
        previous = read(0x180712, row + 0x30);
        link = offset(link);
        store(0x18071e, data + link + 0x30, previous);
        previous = pop(0x180722);
    }
    link = read(0x180723, row + 0x30);
    Word tail;
    if (!equal(link, none)) {
        data = read(0x18072b, pool + 0x44);
        row = read(0x18072e, row + 0x34);
        link = offset(link);
        store(0x18073a, data + link + 0x34, row);
        data = pop(0x18073e);
        link = pop(0x18073f);
        tail = 0x180740;
    } else {
        s.set(6, half(0x180745, row + 10), 2, 0);
        if (equal(Half(link), 0xffff, 2)) {
            link = read(0x18074f, 0x4f721c);
            row = read(0x180755, row + 0x34);
            data = pop(0x180758);
            store(0x180759, link + 0x3800, row);
            link = pop(0x18075f);
            tail = 0x180760;
        } else {
            data = Word(std::bit_cast<std::int8_t>(Byte(byte(0x180765, row + 3))));
            row = read(0x180769, row + 0x34);
            link = Word(std::bit_cast<std::int16_t>(Half(link)));
            data = flags.shift(data, 9, 4);
            data = flags.plus(data, link, 4);
            link = read(0x180774, 0x4f721c);
            store(0x18077a, link + data * 4, row);
            data = pop(0x18077d);
            link = pop(0x18077e);
            tail = 0x18077f;
        }
    }
    this->child(s, this->at(tail), 0x16e8a0);
}

// 2F75F0. Allocate the transform agent and create the child for its
// unwrapped shape pair. Preserve the registered exception frame until the
// vtable and child are installed. All methods can change live arguments.
template<class State> void Frame<State>::transform_agent() {
    auto &[value, data, temporary, shape, stack, base, agent, index] = gp;
    auto &row = s.xmm[0];
    push(0x2f75f0, base);
    base = stack;
    stack = flags.logic(stack & ~15u, 4);
    push(0x2f75f6, none);
    push(0x2f75f8, 0x37e8c9);
    value = read(0x2f75fd, s.fs_base);
    push(0x2f7603, value);
    store(0x2f7604, s.fs_base, stack);
    stack = flags.minus(stack, 0x88, 4);
    data = read(0x2f7611, 0x48c938);
    value = read(0x2f7617, data);
    push(0x2f7619, shape);
    push(0x2f761a, agent);
    push(0x2f761b, index);
    push(0x2f761c, 0x1a);
    push(0x2f761e, 16);
    call(0x2f7620, 0x2f7623, read(0x2f7620, value + 0x10));
    agent = value;
    store(0x2f7625, agent + 4, 16, 2);
    store(0x2f762b, stack + 0x1c, agent);
    data = read(0x2f762f, base + 20);
    store(0x2f7632, stack + 0x9c, 0);
    store(0x2f763d, agent + 8, data);
    index = read(0x2f7640, base + 12);
    store(0x2f7643, agent, 0x41cc64);
    value = read(0x2f7649, index + 8);
    row = vector(0x2f764c, value);
    data = read(0x2f764f, index);
    shape = read(0x2f7651, data + 12);
    publish(0x2f7654, stack + 0x30, row);
    row = vector(0x2f7659, value + 0x10);
    publish(0x2f765d, stack + 0x40, row);
    row = vector(0x2f7662, value + 0x20);
    publish(0x2f7666, stack + 0x50, row);
    row = vector(0x2f766b, value + 0x30);
    publish(0x2f766f, stack + 0x60, row);
    row = vector(0x2f7674, value + 0x40);
    data = flags.plus(data, 0x10, 4);
    publish(0x2f767b, stack + 0x70, row);
    row = vector(0x2f7680, value + 0x50);
    push(0x2f7684, data);
    value = flags.plus(value, 0x20, 4);
    push(0x2f7688, value);
    data = stack + 0x58;
    store(0x2f768d, stack + 0xa4, 1, 1);
    publish(0x2f7695, stack + 0x88, row);
    call(0x2f769d, 0x2f76a2);

    data = read(0x2f76a2, base + 16);
    temporary = stack + 0x30;
    store(0x2f76a9, stack + 0x28, temporary);
    temporary = read(0x2f76ad, data);
    store(0x2f76af, stack + 0x2c, index);
    value = read(0x2f76b3, index + 4);
    store(0x2f76b6, stack + 0x24, value);
    store(0x2f76ba, stack + 0x20, shape);
    value = read(0x2f76be, shape);
    data = shape;
    store(0x2f76c2, stack + 0x18, temporary);
    call(0x2f76c6, 0x2f76c9, read(0x2f76c6, value + 20));
    shape = read(0x2f76c9, base + 8);
    data = read(0x2f76cc, shape);
    temporary = read(0x2f76ce, data);
    index = value;
    call(0x2f76d2, 0x2f76d5, read(0x2f76d2, temporary + 20));

    data = read(0x2f76d5, base + 20);
    temporary = read(0x2f76d8, base + 16);
    index = flags.shift(index, 5, 4);
    index = flags.plus(index, value, 4);
    value = read(0x2f76e0, stack + 0x18);
    index = read(0x2f76e4, value + index * 4 + 0x18c);
    push(0x2f76eb, data);
    push(0x2f76ec, temporary);
    value = stack + 0x28;
    push(0x2f76f1, shape);
    push(0x2f76f2, value);
    call(0x2f76f3, 0x2f76f5, index);
    data = read(0x2f76f5, stack + 0xa4);
    stack = flags.plus(stack, 16, 4);
    store(0x2f76ff, agent + 12, value);
    index = pop(0x2f7702);
    store(0x2f7703, agent, 0x41cc84);
    value = agent;
    agent = pop(0x2f770b);
    store(0x2f770c, s.fs_base, data);
    shape = pop(0x2f7713);
    stack = base;
    base = pop(0x2f7716);
    finish(0x2f7717);
}

// 1F7330. Resolve an object shape key into either the referenced collision
// model or an animated physics shape. The buffer is a live caller address.
// A null buffer skips construction but still goes through release and the
// attempted output stores, including any resulting access fault.
template<class State> void Frame<State>::object_shape() {
    auto &[value, key, table, owner, stack, base, shape, part] = gp;
    const auto index = [&](Word datum) { return flags.logic(datum & 0xffff, 4); };
    const auto tag = [&](Word datum) { return flags.shift(index(datum), 4, 4); };
    const auto signed_index = [&](Word pc, Word at) {
        return Word(std::bit_cast<std::int8_t>(Byte(byte(pc, at))));
    };
    push(0x1f7330, base);
    base = stack;
    stack = flags.logic(stack & ~15u, 4);
    stack = flags.minus(stack, 0xc4, 4);
    value = read(0x1f733c, base + 8);
    table = read(0x1f733f, 0x52be70);
    key = value;
    value = index(value);
    value = read(0x1f734c, table + value * 4);
    push(0x1f734f, owner);
    push(0x1f7350, shape);
    table = index(value);
    owner = table * 3;
    table = read(0x1f735c, 0x4ecbd0);
    table = read(0x1f7362, table + 0x44);
    owner = flags.shift(owner, 2, 4);
    table = read(0x1f7368, table + owner + 8);
    shape = read(0x1f736c, table);
    table = read(0x1f736e, 0x4f0414);
    shape = tag(shape);
    shape = read(0x1f737d, shape + table + 8);
    shape = read(0x1f7381, shape + 0x38);
    key = flags.right(key, 16, 4, false);
    key = flags.logic(key & 0x1fff, 4);
    shape = index(shape);
    push(0x1f7393, part);
    part = key;
    shape = flags.shift(shape, 4, 4);
    shape = read(0x1f7399, shape + table + 8);
    part = flags.logic(part & 31, 4);
    part = flags.shift(part, 4, 4);
    part = flags.plus(part, read(0x1f73a3, shape + 0x74), 4);
    key = flags.right(key, 5, 4, true);
    store(0x1f73a9, stack + 0x28, shape);
    shape = read(0x1f73ad, part + 12);
    key = flags.logic(key & 255, 4);
    key = shape + key * 8;
    shape = read(0x1f73b9, base + 8);
    shape = flags.logic(shape & 0xe0000000, 4);
    const bool collision = equal(shape, 0x80000000);
    store(0x1f73c8, stack + 0x2c, key);

    // Both paths drop a temporary reference after construction. A zero
    // count either gets restored for a static shape or calls its destructor.
    const auto drop = [&](Word &row, Word &methods, Word delta) {
        store(0x1f7414 + delta, row + 6, flags.increment(half(0x1f7414 + delta, row + 6), 2, true), 2);
        if (!equal(half(0x1f7418 + delta, row + 6), 0, 2)) return;
        push(0x1f741f + delta, row);
        call(0x1f7420 + delta, 0x1f7425 + delta, 0x283450);
        stack = flags.plus(stack, 4, 4);
        if (test(Byte(value), 1)) {
            store(0x1f742c + delta, row + 6, 1, 2);
        } else {
            methods = read(0x1f7434 + delta, row);
            push(0x1f7436 + delta, 1);
            key = row;
            call(0x1f743a + delta, 0x1f743c + delta, read(0x1f743a + delta, methods));
        }
    };
    auto &first = s.xmm[0];
    auto &second = s.xmm[1];
    const auto scalar = [&](Word site, Word offset) {
        return _mm_set_ss(fp::f(read(site, value + offset)));
    };
    if (collision) {
        value = read(0x1f73d2, stack + 0x28);
        value = read(0x1f73d6, value + 12);
        value = tag(value);
        table = read(0x1f73e1, table + value + 8);
        value = signed_index(0x1f73e5, part + 4);
        table = read(0x1f73e9, table + 0x20);
        shape = value * 3;
        value = signed_index(0x1f73ef, key + 5);
        key = read(0x1f73f3, table + shape * 4 + 8);
        value *= 5;
        shape = read(0x1f73fa, key + value * 4 + 16);
        key = read(0x1f73fe, base + 12);
        shape = flags.plus(shape, 64, 4);
        if (test(key)) {
            push(0x1f7408, shape);
            call(0x1f7409, 0x1f740e);
            part = value;
        } else part = flags.logic(0, 4);
        drop(shape, table, 0);
        value = read(0x1f743c, 0x4ecbd0);
        key = read(0x1f7441, value + 0x44);
        owner = read(0x1f7444, key + owner + 8);
        value = signed_half(0x1f7448, owner + 0x116);
        second = scalar(0x1f744f, owner + 16);
        first = scalar(0x1f7455, owner + 4);
        value = flags.plus(value, owner, 4);
        table = read(0x1f745d, base + 8);
    } else {
        shape = stack + 0x78;
        call(0x1f752b, 0x1f7530);
        value = signed_index(0x1f7530, part + 5);
        key = read(0x1f7534, stack + 0xc0);
        shape = read(0x1f753b, key + 0xc4);
        table = value * 3;
        value = read(0x1f7544, stack + 0x2c);
        value = signed_index(0x1f7548, value + 6);
        table = read(0x1f754c, shape + table * 4 + 8);
        value *= 3;
        value = read(0x1f7553, table + value * 4 + 8);
        shape = signed_half(0x1f7557, value);
        table = read(0x1f755a, key + 0x3c);
        key = read(0x1f755d, base + 12);
        shape = flags.shift(shape * 9, 4, 4);
        shape = flags.plus(shape, table, 4);
        if (test(key)) {
            table = read(0x1f756c, shape + 0x38);
            push(0x1f756f, table);
            call(0x1f7570, 0x1f7575);
            owner = value;
        } else owner = flags.logic(0, 4);
        part = read(0x1f757b, shape + 0x38);
        drop(part, value, 0x16a);
        value = signed_half(0x1f75a6, shape);
        if (equal(value, none)) value = stack + 0x80;
        else {
            key = read(0x1f75b7, stack + 0xc8);
            value = flags.product(value, 0x34);
            value = flags.plus(value, key, 4);
        }
        second = scalar(0x1f75c3, 16);
        first = scalar(0x1f75c8, 4);
        key = read(0x1f75cd, base + 8);
    }

    // Gather the three axes and translation into the padded transform.
    // Keep each scratch write and its exact place between component loads.
    const Word delta = collision ? 0 : 0x170;
    const Word destination = collision ? part : owner;
    const auto write = [&](Word site, Word slot, __m128 lane) {
        store(site + delta, stack + slot, fp::u(_mm_cvtss_f32(lane)));
    };
    write(0x1f7460, 0x40, second);
    second = scalar(0x1f7466 + delta, 0x14);
    write(0x1f746b, 0x44, second);
    second = scalar(0x1f7471 + delta, 0x18);
    write(0x1f7476, 0x48, second);
    second = scalar(0x1f747c + delta, 0x1c);
    write(0x1f7481, 0x50, second);
    second = scalar(0x1f7487 + delta, 0x20);
    write(0x1f748c, 0x30, first);
    first = scalar(0x1f7492 + delta, 8);
    write(0x1f7497, 0x54, second);
    second = scalar(0x1f749d + delta, 0x24);
    write(0x1f74a2, 0x34, first);
    first = scalar(0x1f74a8 + delta, 12);
    write(0x1f74ad, 0x58, second);
    second = scalar(0x1f74b3 + delta, 0x28);
    write(0x1f74b8, 0x38, first);
    first = _mm_setzero_ps();
    write(0x1f74c1, 0x10, second);
    second = scalar(0x1f74c7 + delta, 0x2c);
    write(0x1f74cc, 0x3c, first);
    write(0x1f74d2, 0x4c, first);
    write(0x1f74d8, 0x5c, first);
    write(0x1f74de, 0x1c, first);
    first = vector(0x1f74e4 + delta, stack + 0x30);
    write(0x1f74e9, 0x14, second);
    second = scalar(0x1f74ef + delta, 0x30);
    publish(0x1f74f4 + delta, destination + 16, first);
    first = vector(0x1f74f8 + delta, stack + 0x40);
    publish(0x1f74fd + delta, destination + 32, first);
    first = vector(0x1f7501 + delta, stack + 0x50);
    publish(0x1f7506 + delta, destination + 48, first);
    if (collision) {
        write(0x1f750a, 0x18, second);
        first = vector(0x1f7510, stack + 0x10);
        publish(0x1f7515, destination + 64, first);
        store(0x1f7519, destination + 8, table);
        value = destination;
        part = pop(0x1f751e);
        shape = pop(0x1f751f);
        owner = pop(0x1f7520);
        stack = base;
        base = pop(0x1f7523);
        finish(0x1f7524, 8);
    } else {
        part = pop(0x1f767a);
        store(0x1f767b, stack + 0x14, fp::u(_mm_cvtss_f32(second)));
        first = vector(0x1f7681, stack + 12);
        publish(0x1f7686, destination + 64, first);
        shape = pop(0x1f768a);
        store(0x1f768b, destination + 8, key);
        value = destination;
        owner = pop(0x1f7690);
        stack = base;
        base = pop(0x1f7693);
        finish(0x1f7694, 8);
    }
}
} // namespace halo2::native_frame_map_support

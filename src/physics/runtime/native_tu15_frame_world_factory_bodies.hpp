#pragma once

namespace halo2::native_frame_world_factory {

// 315E50 / 315E90. Contact and collision listeners have the same
// append semantics, including relocation on growth and a fresh count
// after the potentially aliased item store.
template<class State> template<Word entry> void Factory<State>::listener() {
    static_assert(entry == 0x315e50 || entry == 0x315e90);
    constexpr Word field = entry == 0x315e50 ? 0x70 : 0x60;
    auto &[item, size, data, saved, stack, frame, array, other] = gp;
    item = read(entry, size + field + 8);
    push(entry + 3, array);
    array = size + field;
    size = read(entry + 7, array + 4);
    item = flags.logic(item & 0x7fffffff, 4);
    if (equal(size, item)) {
        push(entry + 19, 4);
        push(entry + 21, array);
        call(entry + 22, entry + 27);
        stack = flags.plus(stack, 8, 4);
    }
    size = read(entry + 30, array + 4);
    data = read(entry + 33, array);
    item = read(entry + 35, stack + 8);
    store(entry + 39, data + size * 4, item);
    store(entry + 42, array + 4, flags.increment(read(entry + 42, array + 4), 4, false));
    array = pop(entry + 45);
    finish(entry + 46, 4);
}

// 1D9080 / 1D9100. The two setters stage a four-lane vector with W=0
// in the original aligned frame. Angular updates may be disabled by the
// component. Both use the live island query followed by a virtual setter.
template<class State> template<bool angular> void Factory<State>::velocity() {
    constexpr Word entry = angular ? 0x1d9100 : 0x1d9080;
    auto &[value, source, rows, saved, stack, frame, body, other] = gp;
    auto &lane = s.xmm[0];
    push(entry, frame);
    frame = stack;
    stack = flags.logic(stack & ~15u, 4);
    stack = flags.minus(stack, 28, 4);
    const auto done = [&] {
        constexpr Word site = angular ? 0x1d9184 : 0x1d90f6;
        body = pop(site);
        stack = frame;
        frame = pop(site + 3);
        finish(site + 4, 4);
    };
    if constexpr (angular) {
        push(0x1d9109, body);
        body = read(0x1d910a, frame + 8);
        rows = read(0x1d910d, body + 4);
        rows = flags.right(rows, 1, 4, false);
        if (test(Byte(rows) & 1, 1)) return done();
        rows = read(0x1d9117, body + 0x70);
        value = flags.shift(value * 3, 5, 4);
        value += rows + 0x40;
        rows = read(0x1d9124, value);
        low(2, byte(0x1d9126, rows + 0x40));
        if (test(Byte(rows), 1)) return done();
        lane = scalar(0x1d912d, source);
        store(0x1d9131, stack + 16, sse::bits(lane));
        lane = scalar(0x1d9137, source + 4);
        store(0x1d913c, stack + 20, sse::bits(lane));
        lane = scalar(0x1d9142, source + 8);
        store(0x1d9147, stack + 24, sse::bits(lane));
        lane = _mm_setzero_ps();
        store(0x1d9150, stack + 28, 0);
        body = read(0x1d9156, value);
        value = stack + 15;
        push(0x1d915c, value);
        source = body;
    } else {
        rows = read(0x1d9089, frame + 8);
        rows = read(0x1d908c, rows + 0x70);
        source = flags.shift(source * 3, 5, 4);
        push(0x1d9095, body);
        body = read(0x1d9096, source + rows + 0x40);
        low(1, byte(0x1d909a, body + 0x40));
        if (test(Byte(source), 1)) return done();
        lane = scalar(0x1d90a1, value);
        store(0x1d90a5, stack + 16, sse::bits(lane));
        lane = scalar(0x1d90ab, value + 4);
        store(0x1d90b0, stack + 20, sse::bits(lane));
        lane = scalar(0x1d90b6, value + 8);
        value = stack + 15;
        store(0x1d90bf, stack + 24, sse::bits(lane));
        lane = _mm_setzero_ps();
        push(0x1d90c8, value);
        source = body;
        store(0x1d90cb, stack + 32, 0);
    }
    constexpr Word query = angular ? 0x1d915f : 0x1d90d1;
    call(query, query + 5);
    if (equal(byte(query + 5, value), 0, 1)) {
        value = read(query + 10, body + 0x44);
        if (test(value)) {
            source = body;
            call(query + 19, query + 24);
        }
    }
    source = read(query + 24, body + 0x3c);
    rows = read(query + 27, source);
    value = stack + 16;
    push(query + 33, value);
    call(query + 34, query + 37, read(query + 34, rows + (angular ? 0x54 : 0x50)));
    done();
}

// 1D9AD0. Construct the common bounds first. The first matching 2002
// property in the body is copied into the new gameplay record.
template<class State> void Factory<State>::policy() {
    auto &[index, count, key, saved, stack, frame, record, body] = gp;
    push(0x1d9ad0, body);
    body = index;
    push(0x1d9ad3, body);
    count = record;
    call(0x1d9ad6, 0x1d9adb, 0x31e820);
    index = read(0x1d9adb, stack + 8);
    store(0x1d9adf, record + 0x60, index);
    store(0x1d9ae2, record, 0x461970);
    count = read(0x1d9ae8, body + 0x34);
    index = flags.logic(0, 4);
    test(count);
    if (greater()) {
        body = read(0x1d9af1, body + 0x30);
        key = body;
        do {
            if (equal(read(0x1d9af6, key), 0x2002)) {
                index = read(0x1d9b11, body + 4 + index * 8);
                body = pop(0x1d9b15);
                store(0x1d9b16, record + 0x64, index);
                index = record;
                return finish(0x1d9b1b, 4);
            }
            index = flags.increment(index, 4, false);
            key = flags.plus(key, 8, 4);
            flags.minus(index, count, 4);
        } while (less());
    }
    index = flags.logic(0, 4);
    body = pop(0x1d9b08);
    store(0x1d9b09, record + 0x64, index);
    index = record;
    finish(0x1d9b0e, 4);
}

// 1CC560. The entity budget handler receives the 2001 property, and
// may change the live total. Request activation only for a lone body.
template<class State> void Factory<State>::register_entity() {
    auto &[index, cursor, count, body, stack, frame, properties, handle] = gp;
    flags.minus(read(0x1cc560, 0x48b868), 0x352, 4);
    push(0x1cc56a, body);
    body = read(0x1cc56b, stack + 8);
    if (!less()) {
        count = read(0x1cc571, body + 0x34);
        push(0x1cc574, properties);
        index = flags.logic(0, 4);
        test(count);
        push(0x1cc579, handle);
        bool found = false;
        if (greater()) {
            properties = read(0x1cc57c, body + 0x30);
            cursor = properties;
            do {
                if (equal(read(0x1cc581, cursor), 0x2001)) {
                    index = read(0x1cc5d6, properties + 4 + index * 8);
                    found = true;
                    break;
                }
                index = flags.increment(index, 4, false);
                cursor = flags.plus(cursor, 8, 4);
                flags.minus(index, count, 4);
            } while (less());
        }
        if (!found) index = flags.logic(0, 4);
        handle = index;
        call(0x1cc595, 0x1cc59a, 0x1cdd60);
        handle = pop(0x1cc59a);
        properties = pop(0x1cc59b);
    }
    count = read(0x1cc59c, 0x48b868);
    cursor = read(0x1cc5a2, 0x52be48);
    count = flags.increment(count, 4, false);
    push(0x1cc5a9, body);
    store(0x1cc5aa, 0x48b868, count);
    call(0x1cc5b0, 0x1cc5b5);
    low(0, byte(0x1cc5b5, stack + 12));
    if (test(Byte(index), 1)) {
        index = read(0x1cc5bd, body + 0x44);
        if (equal(read(0x1cc5c0, index + 0x40), 1)) {
            cursor = body;
            call(0x1cc5c8, 0x1cc5cd, 0x315ce0);
        }
    }
    call(0x1cc5cd, 0x1cc5d2);
    body = pop(0x1cc5d2);
    finish(0x1cc5d3, 8);
}

// 319370. Fixed and dynamic entities consume opposite ends of the
// identifier space. Restore the previous world lock before notification.
template<class State> void Factory<State>::add_entity() {
    auto &[id, next, temp, previous, stack, frame, world, body] = gp;
    push(0x319370, previous);
    push(0x319371, world);
    world = next;
    previous = signed_byte(0x319374, world + 0x12c);
    push(0x31937b, body);
    body = read(0x31937c, stack + 16);
    store(0x319380, world + 0x12c, 1, 1);
    low(0, byte(0x319387, body + 0x40));
    if (test(Byte(id), 1)) {
        id = read(0x31938e, world + 0x134);
        next = id - 1;
        store(0x319397, world + 0x134, next);
    } else {
        id = read(0x31939f, world + 0x130);
        temp = id + 1;
        store(0x3193a8, world + 0x130, temp);
    }
    push(0x3193ae, body);
    next = world;
    store(0x3193b1, body + 0x20, id);
    call(0x3193b4, 0x3193b9);
    push(0x3193b9, body);
    next = world;
    call(0x3193bc, 0x3193c1);
    push(0x3193c1, body);
    store(0x3193c2, world + 0x12c, Byte(previous), 1);
    store(0x3193c8, body + 6, flags.increment(half(0x3193c8, body + 6), 2, false), 2);
    push(0x3193cc, world);
    call(0x3193cd, 0x3193d2);
    stack = flags.plus(stack, 8, 4);
    id = body;
    body = pop(0x3193d7);
    world = pop(0x3193d8);
    previous = pop(0x3193d9);
    finish(0x3193da, 4);
}

// 1D97F0. Phantoms enter the world first, then bodies and finally
// constraints. Do not retain a pointer or predicted result across calls.
template<class State> void Factory<State>::activate() {
    auto &[index, world, offset, body, stack, frame, object, component] = gp;
    push(0x1d97f0, frame);
    frame = stack;
    stack = flags.logic(stack & ~15u, 4);
    stack = flags.minus(stack, 36, 4);
    push(0x1d97f9, body);
    push(0x1d97fa, object);
    push(0x1d97fb, component);
    component = world;
    index = read(0x1d97fe, component + 0x9c);
    body = flags.logic(0, 4);
    if (!equal(index, body)) {
        world = read(0x1d980a, 0x52be48);
        push(0x1d9810, index);
        call(0x1d9811, 0x1d9816);
    }
    index = read(0x1d9816, component + 0x98);
    if (!equal(index, body)) {
        world = read(0x1d9820, 0x52be48);
        push(0x1d9826, index);
        call(0x1d9827, 0x1d982c);
    }
    index = read(0x1d982c, component + 8);
    world = read(0x1d982f, 0x4ecbd0);
    offset = read(0x1d9835, world + 0x44);
    index = flags.logic(index & 0xffff, 4);
    index *= 3;
    object = read(0x1d9840, offset + 8 + index * 4);
    flags.minus(read(0x1d9844, component + 0x74), body, 4);
    store(0x1d9847, stack + 24, object);
    store(0x1d984b, stack + 12, body);
    if (greater()) {
        store(0x1d9855, stack + 16, body);
        for (;;) {
            bind_body();
            index = read(0x1d9a61, stack + 12);
            offset = read(0x1d9a65, stack + 16);
            world = read(0x1d9a69, component + 0x74);
            index = flags.increment(index, 4, false);
            offset = flags.plus(offset, 0x60, 4);
            flags.minus(index, world, 4);
            store(0x1d9a72, stack + 12, index);
            store(0x1d9a76, stack + 16, offset);
            if (!less()) break;
            object = read(0x1d985b, stack + 24);
        }
    }
    index = read(0x1d9a80, component + 0x80);
    object = flags.logic(0, 4);
    test(index);
    if (greater()) {
        body = flags.logic(0, 4);
        do {
            index = read(0x1d9a90, component + 0x7c);
            world = read(0x1d9a93, index + body + 8);
            push(0x1d9a97, world);
            world = read(0x1d9a98, 0x52be48);
            call(0x1d9a9e, 0x1d9aa3);
            index = read(0x1d9aa3, component + 0x80);
            object = flags.increment(object, 4, false);
            body = flags.plus(body, 12, 4);
            flags.minus(object, index, 4);
        } while (less());
    }
    offset = read(0x1d9ab1, component + 4);
    offset = flags.logic(offset & ~8u, 4);
    offset = flags.logic(offset | 0x20, 4);
    store(0x1d9aba, component + 4, offset);
    component = pop(0x1d9abd);
    object = pop(0x1d9abe);
    body = pop(0x1d9abf);
    stack = frame;
    frame = pop(0x1d9ac2);
    finish(0x1d9ac3);
}

template<class State> void Factory<State>::bind_body() {
    auto &[result, arg, temp, body, stack, frame, object, component] = gp;
    result = read(0x1d9860, component + 0x70);
    arg = read(0x1d9863, stack + 16);
    body = read(0x1d9867, result + arg + 0x40);
    temp = read(0x1d986b, 0x52d880);
    push(0x1d9871, temp);
    arg = body;
    call(0x1d9874, 0x1d9879);
    if (test(byte(0x1d9879, component + 4) & 1, 1)) {
        low(0, byte(0x1d987f, body + 0x40));
        if (!test(Byte(result), 1)) {
            arg = read(0x1d9886, body + 0x3c);
            result = read(0x1d9889, arg);
            call(0x1d988b, 0x1d988e, read(0x1d988b, result + 0x18));
            if (!equal(result, 6)) {
                result = read(0x1d9893, 0x52d880);
                result = test(result) ? flags.plus(result, 4, 4) : flags.logic(0, 4);
                push(0x1d98a3, result);
                arg = body;
                call(0x1d98a6, 0x1d98ab);
                store(0x1d98ab, body + 0x5c, 0, 2);
            }
        }
    }
    arg = flags.logic(0, 4);
    low(1, byte(0x1d98b3, object + 0xc1));
    arg = flags.logic(arg & 0xffffff01u, 4);
    push(0x1d98bf, arg);
    push(0x1d98c0, body);
    call(0x1d98c1, 0x1d98c6);
    arg = read(0x1d98c6, stack + 12);
    push(0x1d98ca, component);
    result = object + 0x88;
    call(0x1d98d1, 0x1d98d6);
    result = read(0x1d98d6, stack + 12);
    push(0x1d98da, component);
    arg = object + 0x94;
    call(0x1d98e1, 0x1d98e6);
    arg = read(0x1d98e6, 0x48c938);
    temp = read(0x1d98ec, arg);
    push(0x1d98ee, 0x26);
    push(0x1d98f0, 0x70);
    call(0x1d98f2, 0x1d98f5, read(0x1d98f2, temp + 16));
    object = result;
    store(0x1d98f7, object + 4, 0x70, 2);
    result = read(0x1d98fd, component + 8);
    push(0x1d9900, result);
    result = body;
    call(0x1d9903, 0x1d9908);
    object = result;
    result = read(0x1d990a, component + 4);
    result = flags.right(result, 11, 4, false);
    if (test(Byte(result) & 1, 1)) scale_policy();
    exchange_policy();
}

// The scale tag is read only after the allocation and bounds service.
// UCOMISS/LAHF treats an unordered factor as requiring the scale path.
template<class State> void Factory<State>::scale_policy() {
    auto &[tags, scale, index, body, stack, frame, record, component] = gp;
    auto &x = s.xmm;
    tags = read(0x1d9918, component + 8);
    index = read(0x1d991b, 0x4ecbd0);
    tags = flags.logic(tags & 0xffff, 4);
    scale = tags * 3;
    tags = read(0x1d9929, index + 0x44);
    scale = read(0x1d992c, tags + 8 + scale * 4);
    index = read(0x1d9930, scale);
    tags = read(0x1d9932, 0x4f0414);
    x[0] = scalar(0x1d9937, 0x46a0d0);
    for (Word i = 0; i < 3; ++i) {
        index = flags.shift(flags.logic(index & 0xffff, 4), 4, 4);
        scale = read(0x1d9948 + i * 16, tags + index + 8);
        if (i == 0) index = read(0x1d994c, scale + 0x38);
        if (i == 1) index = read(0x1d995c, scale + 0x24);
    }
    x[1] = scalar(0x1d996c, scale + 8);
    different(x[1], x[0]);
    store(0x1d9978, stack + 20, scale);
    if (!flags.pf) {
        x[1] = scalar(0x1d997e, scale + 12);
        if (!different(x[1], x[0])) return;
    }
    scale = stack + 28;
    call(0x1d9990, 0x1d9995, 0x31e430);
    tags = stack + 28;
    push(0x1d9999, tags);
    scale = record;
    call(0x1d999c, 0x1d99a1, 0x31e560);
    tags = read(0x1d99a1, stack + 20);
    for (Word i = 0; i < 4; ++i) {
        const Word site = 0x1d99a5 + 17 * i;
        x[0] = scalar(site, stack + 32 + 4 * i);
        x[0] = sse::scalar(sse::multiply(sse::bits(x[0]), read(site + 6, tags + (i < 2 ? 8 : 12))));
        if (i != 3) store(site + 11, stack + 32 + 4 * i, sse::bits(x[0]));
    }
    scale = stack + 28;
    push(0x1d99e7, scale);
    scale = record;
    store(0x1d99ea, stack + 48, sse::bits(x[0]));
    call(0x1d99f0, 0x1d99f5, 0x31e590);
}

// Retain before releasing. A deferred destruction reinstates ownership.
// The release handler can overwrite the saved record or a vtable slot.
template<class State> void Factory<State>::exchange_policy() {
    auto &[old, arg, temp, body, stack, frame, record, component] = gp;
    if (test(record)) store(0x1d99f9, record + 6, flags.increment(half(0x1d99f9, record + 6), 2, false), 2);
    old = read(0x1d99fd, body + 0x54);
    test(old);
    store(0x1d9a02, stack + 20, old);
    if (!flags.zf) {
        store(0x1d9a08, old + 6, flags.increment(half(0x1d9a08, old + 6), 2, true), 2);
        if (equal(half(0x1d9a0c, old + 6), 0, 2)) {
            push(0x1d9a13, old);
            call(0x1d9a14, 0x1d9a19);
            stack = flags.plus(stack, 4, 4);
            if (test(Byte(old), 1)) {
                temp = read(0x1d9a20, stack + 20);
                store(0x1d9a24, temp + 6, 1, 2);
            } else {
                arg = read(0x1d9a2c, stack + 20);
                old = read(0x1d9a30, arg);
                push(0x1d9a32, 1);
                call(0x1d9a34, 0x1d9a36, read(0x1d9a34, old));
            }
        }
    }
    store(0x1d9a36, body + 0x54, record);
    store(0x1d9a39, record + 6, flags.increment(half(0x1d9a39, record + 6), 2, true), 2);
    if (!equal(half(0x1d9a3d, record + 6), 0, 2)) return;
    push(0x1d9a44, record);
    call(0x1d9a45, 0x1d9a4a);
    stack = flags.plus(stack, 4, 4);
    if (test(Byte(old), 1)) store(0x1d9a51, record + 6, 1, 2);
    else {
        temp = read(0x1d9a59, record);
        push(0x1d9a5b, 1);
        arg = record;
        call(0x1d9a5f, 0x1d9a61, read(0x1d9a5f, temp));
    }
}

} // namespace halo2::native_frame_world_factory

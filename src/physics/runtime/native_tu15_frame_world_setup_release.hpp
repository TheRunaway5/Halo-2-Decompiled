#pragma once

namespace halo2::native_frame_world_setup {

// 325AF0. Body detachment can replace either endpoint. Reload each
// endpoint before the reference decrement and deferred-delete query.
template<class State> void Setup<State>::release_endpoints() {
    auto &[value, target, temp, saved, stack, frame, object, body] = gp;
    push(0x325af0, none);
    push(0x325af2, 0x37ff2f);
    value = read(0x325af7, s.fs_base);
    push(0x325afd, value);
    store(0x325afe, s.fs_base, stack);
    stack = flags.minus(stack, 8, 4);
    push(0x325b08, object);
    object = target;
    push(0x325b0b, body);
    store(0x325b0c, stack + 12, object);
    store(0x325b10, object, 0x41f410);
    store(0x325b16, object + 8, 0x41f400);
    target = read(0x325b1d, object + 12);
    test(target);
    store(0x325b22, stack + 24, 1);
    const auto release = [&](Word site, Word offset, Word &methods) {
        push(site, object);
        call(site + 1, site + 6);
        body = read(site + 6, object + offset);
        store(site + 9, body + 6, flags.increment(half(site + 9, body + 6), 2, true), 2);
        if (!equal(half(site + 13, body + 6), 0, 2)) return;
        push(site + 20, body);
        call(site + 21, site + 26);
        stack = flags.plus(stack, 4, 4);
        if (test(Byte(value), 1)) store(site + 33, body + 6, 1, 2);
        else {
            methods = read(site + 41, body);
            push(site + 43, 1);
            target = body;
            call(site + 47, site + 49, read(site + 47, methods));
        }
    };
    if (!flags.zf) release(0x325b2c, 12, value);
    target = read(0x325b5d, object + 16);
    if (test(target)) release(0x325b64, 16, temp);
    target = object;
    store(0x325b97, object + 8, 0x41f3f0);
    store(0x325b9e, stack + 24, none);
    call(0x325ba6, 0x325bab);
    target = read(0x325bab, stack + 16);
    body = pop(0x325baf);
    object = pop(0x325bb0);
    store(0x325bb1, s.fs_base, target);
    stack = flags.plus(stack, 20, 4);
    finish(0x325bbb);
}

// 31F660. Capacity is checked separately at each callback boundary.
// A negative capacity marks borrowed storage.
template<class State> void Setup<State>::release_buffers() {
    auto &[bytes, target, data, saved, stack, frame, object, methods] = gp;
    push(0x31f660, none);
    push(0x31f662, 0x37fcde);
    bytes = read(0x31f667, s.fs_base);
    push(0x31f66d, bytes);
    store(0x31f66e, s.fs_base, stack);
    push(0x31f675, target);
    push(0x31f676, object);
    object = target;
    push(0x31f679, methods);
    store(0x31f67a, stack + 8, object);
    bytes = read(0x31f67e, object + 152);
    test(bytes);
    store(0x31f686, stack + 20, 2);
    if (!flags.sf) {
        data = read(0x31f690, object + 144);
        target = read(0x31f696, 0x48c938);
        methods = read(0x31f69c, target);
        bytes = flags.logic(bytes & 0x7fffffff, 4);
        bytes = flags.product(bytes, 28);
        push(0x31f6a6, 18);
        push(0x31f6a8, bytes);
        push(0x31f6a9, data);
        call(0x31f6aa, 0x31f6ad, read(0x31f6aa, methods + 20));
    }
    bytes = read(0x31f6ad, object + 60);
    test(bytes);
    store(0x31f6b2, stack + 20, 1, 1);
    if (!flags.sf) {
        data = read(0x31f6b9, object + 52);
        target = read(0x31f6bc, 0x48c938);
        methods = read(0x31f6c2, target);
        bytes = flags.logic(bytes & 0x7fffffff, 4);
        push(0x31f6c9, 18);
        bytes = flags.shift(bytes, 5, 4);
        push(0x31f6ce, bytes);
        push(0x31f6cf, data);
        call(0x31f6d0, 0x31f6d3, read(0x31f6d0, methods + 20));
    }
    bytes = read(0x31f6d3, object + 40);
    test(bytes);
    store(0x31f6d8, stack + 20, 0, 1);
    if (!flags.sf) {
        data = read(0x31f6df, object + 32);
        target = read(0x31f6e2, 0x48c938);
        methods = read(0x31f6e8, target);
        push(0x31f6ea, 18);
        bytes = flags.logic(bytes & 0x7fffffff, 4);
        push(0x31f6f1, bytes);
        push(0x31f6f2, data);
        call(0x31f6f3, 0x31f6f6, read(0x31f6f3, methods + 20));
    }
    target = object;
    store(0x31f6f8, stack + 20, none);
    call(0x31f700, 0x31f705);
    target = read(0x31f705, stack + 12);
    methods = pop(0x31f709);
    object = pop(0x31f70a);
    store(0x31f70b, s.fs_base, target);
    stack = flags.plus(stack, 16, 4);
    finish(0x31f715);
}

template<class State> void Setup<State>::release_wrapper() {
    auto &[value, target, temp, saved, stack, frame, object, unused] = gp;
    push(0x3231b0, none);
    push(0x3231b2, 0x37fe93);
    value = read(0x3231b7, s.fs_base);
    push(0x3231bd, value);
    store(0x3231be, s.fs_base, stack);
    stack = flags.minus(stack, 8, 4);
    push(0x3231c8, object);
    object = target;
    store(0x3231cb, stack + 8, object);
    store(0x3231cf, object, 0x41f124);
    value = read(0x3231d5, object + 164);
    test(value);
    store(0x3231dd, stack + 20, 1);
    if (!flags.zf) {
        value = object + 16;
        push(0x3231ea, value);
        target = stack + 11;
        push(0x3231ef, target);
        target = read(0x3231f0, object + 8);
        call(0x3231f3, 0x3231f8);
    }
    target = object + 16;
    store(0x3231fb, stack + 20, 0, 1);
    call(0x323200, 0x323205);
    target = read(0x323205, stack + 12);
    store(0x323209, object, 0x45edf0);
    object = pop(0x32320f);
    store(0x323210, s.fs_base, target);
    stack = flags.plus(stack, 20, 4);
    finish(0x32321a);
}

template<class State> void Setup<State>::release_optional() {
    if (test(gp[1])) {
        gp[0] = read(0x323224, gp[1]);
        push(0x323226, 1);
        call(0x323228, 0x32322a, read(0x323228, gp[0]));
    }
    finish(0x32322a);
}

template<class State> void Setup<State>::release_agents() {
    auto &[value, target, methods, end, stack, frame, row, object] = gp;
    push(0x2f3100, end);
    push(0x2f3101, row);
    push(0x2f3102, object);
    object = target;
    row = read(0x2f3105, object + 12);
    value = read(0x2f3108, object + 16);
    value *= 3;
    target = row;
    end = target + value * 4;
    while (!equal(row, end)) {
        value = read(0x2f3117, row + 8);
        if (test(value)) {
            target = value;
            methods = read(0x2f3120, target);
            call(0x2f3122, 0x2f3125, read(0x2f3122, methods + 20));
        }
        row = flags.plus(row, 12, 4);
    }
    value = read(0x2f312c, object);
    push(0x2f312e, 1);
    target = object;
    call(0x2f3132, 0x2f3134, read(0x2f3132, value));
    object = pop(0x2f3134);
    row = pop(0x2f3135);
    end = pop(0x2f3136);
    finish(0x2f3137);
}

template<class State> void Setup<State>::release_agent() {
    auto &[bytes, target, methods, saved, stack, frame, object, unused] = gp;
    push(0x2f3580, none);
    push(0x2f3582, 0x37e628);
    bytes = read(0x2f3587, s.fs_base);
    push(0x2f358d, bytes);
    store(0x2f358e, s.fs_base, stack);
    push(0x2f3595, target);
    push(0x2f3596, object);
    object = target;
    store(0x2f3599, stack + 4, object);
    store(0x2f359d, object, 0x41cb58);
    bytes = read(0x2f35a3, object + 20);
    test(bytes);
    store(0x2f35a8, stack + 16, 0);
    if (!flags.sf) {
        target = read(0x2f35b2, 0x48c938);
        methods = read(0x2f35b8, target);
        bytes = flags.logic(bytes & 0x7fffffff, 4);
        bytes *= 3;
        push(0x2f35c2, 18);
        bytes = flags.shift(bytes, 2, 4);
        push(0x2f35c7, bytes);
        bytes = read(0x2f35c8, object + 12);
        push(0x2f35cb, bytes);
        call(0x2f35cc, 0x2f35cf, read(0x2f35cc, methods + 20));
    }
    target = read(0x2f35cf, stack + 8);
    store(0x2f35d3, object, 0x45edf0);
    object = pop(0x2f35d9);
    store(0x2f35da, s.fs_base, target);
    stack = flags.plus(stack, 16, 4);
    finish(0x2f35e4);
}

template<class State> template<Word entry> void Setup<State>::destroy() {
    static_assert(entry == 0x3232b0 || entry == 0x3051a0);
    auto &[value, target, size, saved, stack, frame, object, unused] = gp;
    push(entry, object);
    object = target;
    call(entry + 3, entry + 8);
    if (test(byte(entry + 8, stack + 8) & 1, 1)) {
        size = half(entry + 15, object + 4);
        target = read(entry + 19, 0x48c938);
        value = read(entry + 25, target);
        push(entry + 27, entry == 0x3232b0 ? 0x1d : 0x1a);
        push(entry + 29, size);
        push(entry + 30, object);
        call(entry + 31, entry + 34, read(entry + 31, value + 20));
    }
    value = object;
    object = pop(entry + 36);
    finish(entry + 37, 4);
}

template<class State> void Setup<State>::merge_islands() {
    auto &[pairs, a, b, other, stack, index, island, world] = gp;
    push(0x319750, index);
    push(0x319751, world);
    world = a;
    pairs = read(0x319754, world + 36);
    index = flags.logic(0, 4);
    flags.minus(pairs, index, 4);
    if (!greater()) {
        store(0x3197a6, world + 36, index);
        world = pop(0x3197a9);
        index = pop(0x3197aa);
        return finish(0x3197ab);
    }
    push(0x31975d, other);
    push(0x31975e, island);
    do {
        pairs = read(0x319760, world + 32);
        a = read(0x319763, pairs + index * 8);
        b = read(0x319766, pairs + index * 8 + 4);
        island = read(0x31976a, a + 68);
        other = read(0x31976d, b + 68);
        equal(island, other);
        pairs += index * 8;
        if (!flags.zf) {
            push(0x319777, island);
            call(0x319778, 0x31977d, 0x282bc0);
            stack = flags.plus(stack, 4, 4);
            push(0x319780, other);
            push(0x319781, island);
            a = world;
            call(0x319784, 0x319789, 0x3190d0);
            push(0x319789, island);
            call(0x31978a, 0x31978f, 0x282be0);
            stack = flags.plus(stack, 4, 4);
        }
        pairs = read(0x319792, world + 36);
        index = flags.increment(index, 4, false);
        flags.minus(index, pairs, 4);
    } while (less());
    island = pop(0x31979a);
    other = pop(0x31979b);
    store(0x31979c, world + 36, 0);
    world = pop(0x3197a3);
    index = pop(0x3197a4);
    finish(0x3197a5);
}

template<class State> void Setup<State>::remove_constraint() {
    auto &[value, target, data, saved, stack, frame, constraint, world] = gp;
    push(0x3198a0, constraint);
    push(0x3198a1, world);
    world = target;
    if (equal(byte(0x3198a4, world + 300), 1, 1)) {
        value = read(0x3198ad, world + 248);
        target = read(0x3198b3, world + 244);
        constraint = world + 240;
        value = flags.logic(value & 0x7fffffff, 4);
        if (equal(target, value)) grow(0x3198c8, constraint, 4);
        target = read(0x3198d3, constraint + 4);
        data = read(0x3198d6, constraint);
        value = read(0x3198d8, stack + 16);
        store(0x3198dc, data + target * 4, value);
        store(0x3198df, constraint + 4, flags.increment(read(0x3198df, constraint + 4), 4, false));
        store(0x3198e2, value + 6, flags.increment(half(0x3198e2, value + 6), 2, false), 2);
        value = read(0x3198e6, stack + 12);
        world = pop(0x3198ea);
        store(0x3198eb, value, 0, 1);
        constraint = pop(0x3198ee);
        return finish(0x3198ef, 8);
    }
    value = read(0x3198f2, world + 36);
    test(value);
    if (greater()) {
        target = world;
        call(0x3198fb, 0x319900);
    }
    constraint = read(0x319900, stack + 16);
    push(0x319904, constraint);
    target = world;
    call(0x319907, 0x31990c, 0x3181e0);
    push(0x31990c, constraint);
    push(0x31990d, world);
    call(0x31990e, 0x319913, 0x322210);
    push(0x319913, constraint);
    call(0x319914, 0x319919, 0x31fde0);
    stack = flags.plus(stack, 12, 4);
    push(0x31991c, constraint);
    target = world;
    call(0x31991f, 0x319924, 0x318360);
    store(0x319924, constraint + 6, flags.increment(half(0x319924, constraint + 6), 2, true), 2);
    if (equal(half(0x319928, constraint + 6), 0, 2)) {
        push(0x31992f, constraint);
        call(0x319930, 0x319935);
        stack = flags.plus(stack, 4, 4);
        if (test(Byte(value), 1)) {
            value = read(0x31993c, stack + 12);
            store(0x319940, constraint + 6, 1, 2);
            world = pop(0x319946);
            store(0x319947, value, 1, 1);
            constraint = pop(0x31994a);
            return finish(0x31994b, 8);
        }
        value = read(0x31994e, constraint);
        push(0x319950, 1);
        target = constraint;
        call(0x319954, 0x319956, read(0x319954, value));
    }
    value = read(0x319956, stack + 12);
    world = pop(0x31995a);
    store(0x31995b, value, 1, 1);
    constraint = pop(0x31995e);
    finish(0x31995f, 8);
}

template<class State> void Setup<State>::allocated() {
    auto &[sum, heap, count, saved, stack, frame, first, last] = gp;
    const auto measure = [&](Word site, Word &base) {
        base = read(site, heap + 28);
        heap = read(site + 3, heap + 24);
        heap = base + heap - 4;
        do {
            sum = flags.plus(sum, read(site + 10, heap), 4);
            heap = flags.minus(heap, 8, 4);
            count = flags.increment(count, 4, true);
        } while (!flags.zf);
    };
    heap = read(0x149b90, 0x486070);
    push(0x149b96, first);
    first = flags.logic(0, 4);
    if (test(heap)) {
        count = read(0x149b9d, heap + 32);
        sum = flags.logic(0, 4);
        test(count);
        if (greater()) measure(0x149ba6, first);
        first = sum;
    }
    heap = read(0x149bba, 0x486074);
    sum = flags.logic(0, 4);
    if (test(heap)) {
        count = read(0x149bc6, heap + 32);
        test(count);
        if (greater()) {
            push(0x149bcd, last);
            measure(0x149bce, last);
            last = pop(0x149be0);
        }
    }
    sum = flags.plus(sum, first, 4);
    first = pop(0x149be3);
    finish(0x149be4);
}
} // namespace halo2::native_frame_world_setup

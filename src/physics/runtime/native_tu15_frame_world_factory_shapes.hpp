#pragma once

namespace halo2::native_frame_world_factory {

// 1F2C70. Bind a serialized phmo tag, or rebuild just its runtime
// headers for an already bound tag. Keep both passes in the original
// block order. The child lookup may update the model or switch observers.
template<class State> void Factory<State>::shapes() {
    auto &[result, index, mode, body, stack, model, offset, row] = gp;
    low(2, byte(0x1f2c70, stack + 4));
    index = read(0x1f2c74, 0x4f0414);
    stack = flags.minus(stack, 32, 4);
    push(0x1f2c7d, body);
    push(0x1f2c7e, model);
    result = flags.shift(flags.logic(result & 0xffff, 4), 4, 4);
    test(Byte(mode), 1);
    model = read(0x1f2c89, result + index + 8);
    push(0x1f2c8d, offset);
    push(0x1f2c8e, row);
    if (flags.zf) {
        result = read(0x1f2c91, model + 0x38);
        body = flags.logic(0, 4);
        test(result);
        if (greater()) {
            store(0x1f2c9a, stack + 20, body);
            do {
                offset = read(0x1f2ca0, stack + 20);
                row = read(0x1f2ca4, model + 0x3c);
                row = flags.plus(row, offset, 4);
                offset = read(0x1f2ca9, row + 0x38);
                store(0x1f2cac, stack + 32, offset);
                index = read(0x1f2cb0, stack + 34);
                mode = model;
                call(0x1f2cb6, 0x1f2cbb, 0x1f31e0);
                index = read(0x1f2cbb, stack + 20);
                store(0x1f2cbf, row + 0x38, result);
                result = read(0x1f2cc2, model + 0x38);
                body = flags.increment(body, 4, false);
                index = flags.plus(index, 0x90, 4);
                flags.minus(body, result, 4);
                store(0x1f2cce, stack + 20, index);
            } while (less());
            low(2, byte(0x1f2cd4, stack + 52));
        }
    }
    primitives();
    polyhedra();
    lists();
    mopps();
    phantoms();
    row = pop(0x1f31d2);
    offset = pop(0x1f31d3);
    model = pop(0x1f31d4);
    body = pop(0x1f31d5);
    stack = flags.plus(stack, 32, 4);
    finish(0x1f31d9, 4);
}

// The nested transform shape of a sphere or box retains its existing
// child on refresh. Box refresh also has a distinct inner reference flag.
template<class State> void Factory<State>::primitives() {
    auto &[row, inner, mode, zero, stack, model, offset, index] = gp;
    row = read(0x1f2cd8, model + 0x48);
    zero = flags.logic(0, 4);
    index = flags.logic(0, 4);
    flags.minus(row, zero, 4);
    if (greater()) {
        offset = flags.logic(0, 4);
        do {
            row = read(0x1f2ce5, model + 0x4c);
            row = flags.plus(row, offset, 4);
            test(Byte(mode), 1);
            inner = row + 0x20;
            if (!flags.zf) {
                if (!equal(inner, zero)) shape_header(0x1f2cf5, inner, zero, 0x4614d8);
                row = flags.plus(row, 0x30, 4);
                equal(row, zero);
            } else {
                if (!equal(inner, zero)) shape_header(0x1f2d11, inner, row, 0x4614d8);
                row = flags.plus(row, 0x30, 4);
                if (!equal(row, zero)) store(0x1f2d27, row + 12, inner);
            }
            if (!flags.zf) shape_header(0x1f2d2a, row, zero, 0x4614b0);
            row = read(0x1f2d39, model + 0x48);
            index = flags.increment(index, 4, false);
            offset = flags.plus(offset, 0x80, 4);
            flags.minus(index, row, 4);
        } while (less());
    }

    // Multisphere, pill and triangle have the same two header paths.
    const auto simple = [&](Word site, Word block, Word stride, Word methods) {
        row = read(site, model + block);
        index = flags.logic(0, 4);
        flags.minus(row, zero, 4);
        if (!greater()) return;
        offset = flags.logic(0, 4);
        do {
            row = read(site + 11, model + block + 4);
            row = flags.plus(row, offset, 4);
            if (test(Byte(mode), 1)) {
                row = flags.plus(row, 0x20, 4);
                if (!equal(row, zero)) shape_header(site + 27, row, zero, methods);
            } else {
                inner = row + 0x20;
                if (!equal(inner, zero)) shape_header(site + 51, inner, row, methods);
            }
            row = read(site + 66, model + block);
            index = flags.increment(index, 4, false);
            offset = flags.plus(offset, stride, 4);
            flags.minus(index, row, 4);
        } while (less());
    };
    simple(0x1f2d47, 0x50, 0xb0, 0x462060);
    simple(0x1f2d97, 0x58, 0x50, 0x461518);

    row = read(0x1f2de4, model + 0x60);
    index = flags.logic(0, 4);
    flags.minus(row, zero, 4);
    if (greater()) {
        offset = flags.logic(0, 4);
        mode = 1;
        do {
            row = read(0x1f2df4, model + 0x64);
            low(1, byte(0x1f2df7, stack + 52));
            row = flags.plus(row, offset, 4);
            test(Byte(inner), 1);
            inner = row + 0x20;
            if (!flags.zf) {
                if (!equal(inner, zero)) {
                    store(0x1f2e08, inner + 6, Half(mode), 2);
                    store(0x1f2e0c, inner + 8, zero);
                    store(0x1f2e0f, inner, 0x462090);
                }
                row = flags.plus(row, 0x40, 4);
                equal(row, zero);
            } else {
                if (!equal(inner, zero)) shape_header(0x1f2e22, inner, row, 0x462090);
                row = flags.plus(row, 0x40, 4);
                if (!equal(row, zero)) store(0x1f2e38, row + 12, inner);
            }
            if (!flags.zf) shape_header(0x1f2e3b, row, zero, 0x4614b0);
            row = read(0x1f2e4a, model + 0x60);
            index = flags.increment(index, 4, false);
            offset = flags.plus(offset, 0x90, 4);
            flags.minus(index, row, 4);
        } while (less());
        low(2, byte(0x1f2e58, stack + 52));
    }
    simple(0x1f2e5c, 0x68, 0x60, 0x462020);
}

// 1F2EA9. Up to three four-vertex records live inline. Larger hulls
// consume the shared bank in order, independently of their plane counts.
template<class State> void Factory<State>::polyhedra() {
    auto &[shape, data, row, small, stack, model, vertices, planes] = gp;
    shape = read(0x1f2ea9, model + 0x70);
    vertices = flags.logic(0, 4);
    planes = flags.logic(0, 4);
    flags.minus(shape, small, 4);
    store(0x1f2eb2, stack + 20, vertices);
    store(0x1f2eb6, stack + 28, small);
    if (!greater()) return;
    store(0x1f2ec0, stack + 24, small);
    do {
        shape = read(0x1f2ec4, stack + 24);
        row = read(0x1f2ec8, model + 0x74);
        low(1, byte(0x1f2ecb, stack + 52));
        row = flags.plus(row, shape, 4);
        test(Byte(data), 1);
        shape = row + 0x20;
        if (!flags.zf) {
            if (!equal(shape, small)) shape_header(0x1f2edc, shape, small, 0x461fe0);
        } else {
            data = read(0x1f2eed, shape + 0x38);
            data = flags.logic(data & 0x7fffffff, 4);
            small = 3;
            flags.minus(small, data, 4);
            low(3, flags.borrow(Byte(small), Byte(small), 1));
            low(3, flags.increment(Byte(small), 1, false));
            if (!flags.zf) vertices = shape + 0x40;
            else {
                data = read(0x1f2f08, model + 0x7c);
                vertices = flags.shift(vertices * 3, 4, 4);
                vertices = flags.plus(vertices, data, 4);
            }
            data = flags.shift(planes, 4, 4);
            data = flags.plus(data, read(0x1f2f18, model + 0x84), 4);
            test(Byte(small), 1);
            store(0x1f2f20, shape + 8, row);
            store(0x1f2f23, shape + 0x30, vertices);
            store(0x1f2f26, shape + 0xd4, data);
            store(0x1f2f2c, shape, 0x461fe0);
            store(0x1f2f32, shape + 6, 0x80, 2);
            data = !flags.zf ? flags.logic(0, 4) : read(0x1f2f3e, shape + 0x34);
            row = read(0x1f2f41, stack + 20);
            row = flags.plus(row, data, 4);
            planes = flags.plus(planes, read(0x1f2f47, shape + 0xd8), 4);
            store(0x1f2f4d, stack + 20, row);
            vertices = row;
            small = flags.logic(0, 4);
        }
        shape = read(0x1f2f55, stack + 28);
        row = read(0x1f2f59, stack + 24);
        data = read(0x1f2f5d, model + 0x70);
        shape = flags.increment(shape, 4, false);
        row = flags.plus(row, 0x100, 4);
        flags.minus(shape, data, 4);
        store(0x1f2f69, stack + 28, shape);
        store(0x1f2f6d, stack + 24, row);
    } while (less());
    low(2, byte(0x1f2f77, stack + 52));
}

// 1F2F7B. A list's child count is virtual and may change on each
// lookup. Resolve the selector first, then clear only its filter word.
template<class State> void Factory<State>::lists() {
    auto &[count, children, temp, index, stack, model, offset, list] = gp;
    flags.minus(read(0x1f2f7b, model + 0x90), index, 4);
    store(0x1f2f81, stack + 24, index);
    store(0x1f2f85, stack + 32, index);
    if (!greater()) return;
    store(0x1f2f8f, stack + 28, index);
    do {
        list = read(0x1f2f93, model + 0x94);
        list = flags.plus(list, read(0x1f2f99, stack + 28), 4);
        if (test(Byte(temp), 1)) {
            if (!equal(list, index)) shape_header(0x1f2fa9, list, index, 0x461f98);
        } else {
            temp = read(0x1f2fbd, list + 20);
            temp = flags.logic(temp & 0x7fffffff, 4);
            count = 4;
            flags.minus(count, temp, 4);
            low(0, flags.borrow(Byte(count), Byte(count), 1));
            low(0, flags.increment(Byte(count), 1, false));
            store(0x1f2fd1, stack + 19, Byte(count), 1);
            if (!flags.zf) children = list + 24;
            else {
                temp = read(0x1f2fdc, model + 0x9c);
                count = read(0x1f2fe2, stack + 24);
                children = temp + count * 8;
            }
            temp = children;
            index = flags.logic(0, 4);
            store(0x1f2fed, stack + 20, children);
            store(0x1f2ff1, list + 8, index);
            store(0x1f2ff4, list + 12, temp);
            children = list;
            store(0x1f2ff9, list, 0x461f98);
            store(0x1f2fff, list + 6, 0x80, 2);
            call(0x1f3005, 0x1f300b, read(0x1f3005, 0x461fc0));
            test(count);
            if (greater()) {
                do {
                    count = read(0x1f3010, stack + 20);
                    offset = read(0x1f3014, count + index * 8);
                    store(0x1f3017, stack + 40, offset);
                    children = read(0x1f301b, stack + 42);
                    temp = model;
                    call(0x1f3021, 0x1f3026, 0x1f31e0);
                    children = read(0x1f3026, stack + 20);
                    store(0x1f302a, children + index * 8, count);
                    store(0x1f302d, children + index * 8 + 4, 0);
                    temp = read(0x1f3035, list);
                    children = list;
                    index = flags.increment(index, 4, false);
                    call(0x1f303a, 0x1f303d, read(0x1f303a, temp + 40));
                    flags.minus(index, count, 4);
                } while (less());
            }
            low(0, byte(0x1f3041, stack + 19));
            list = test(Byte(count), 1) ? flags.logic(0, 4) : read(0x1f304d, list + 16);
            count = read(0x1f3050, stack + 24);
            low(2, byte(0x1f3054, stack + 52));
            count = flags.plus(count, list, 4);
            store(0x1f305a, stack + 24, count);
            index = flags.logic(0, 4);
        }
        count = read(0x1f3060, stack + 32);
        offset = read(0x1f3064, stack + 28);
        children = read(0x1f3068, model + 0x90);
        count = flags.increment(count, 4, false);
        offset = flags.plus(offset, 0x38, 4);
        flags.minus(count, children, 4);
        store(0x1f3074, stack + 32, count);
        store(0x1f3078, stack + 28, offset);
    } while (less());
}

// Each MOPP refers to a list by signed index. The code block length
// includes its header, and the next block is aligned separately.
template<class State> void Factory<State>::mopps() {
    auto &[shape, list, code, index, stack, model, consumed, offset] = gp;
    shape = read(0x1f3082, model + 0xa0);
    list = flags.logic(0, 4);
    consumed = flags.logic(0, 4);
    index = flags.logic(0, 4);
    flags.minus(shape, list, 4);
    if (!greater()) return;
    offset = flags.logic(0, 4);
    do {
        shape = read(0x1f30a0, model + 0xa4);
        shape = flags.plus(shape, offset, 4);
        if (test(Byte(code), 1)) {
            if (!equal(shape, list)) shape_header(0x1f30b0, shape, list, 0x461f30);
        } else {
            list = read(0x1f30c1, shape + 12);
            code = read(0x1f30c4, model + 0x94);
            store(0x1f30ca, stack + 32, list);
            list = flags.right(list, 16, 4, true);
            list = flags.product(list, 0x38);
            list = flags.plus(list, code, 4);
            code = read(0x1f30d6, model + 0xac);
            code = flags.plus(code, consumed, 4);
            store(0x1f30de, shape + 16, code);
            store(0x1f30e1, shape + 12, list);
            store(0x1f30e4, shape + 8, 0);
            store(0x1f30eb, shape, 0x461f30);
            store(0x1f30f1, shape + 6, 0x80, 2);
            code = read(0x1f30f7, code + 32);
            code = flags.plus(code, 15, 4);
            code = flags.logic(code & ~15u, 4);
            consumed = flags.plus(consumed, code, 4);
            low(2, byte(0x1f3102, stack + 52));
            list = flags.logic(0, 4);
        }
        shape = read(0x1f3108, model + 0xa0);
        index = flags.increment(index, 4, false);
        offset = flags.plus(offset, 20, 4);
        flags.minus(index, shape, 4);
    } while (less());
}

// Preserve the authored inner user datum across the child selector.
// Refresh clears it and retains the existing shape links.
template<class State> void Factory<State>::phantoms() {
    auto &[value, data, temp, inner, stack, model, offset, outer] = gp;
    flags.minus(read(0x1f3116, model + 0x108), data, 4);
    store(0x1f311c, stack + 32, data);
    if (!greater()) return;
    store(0x1f3126, stack + 28, data);
    data = 0x80;
    value = flags.logic(0, 4);
    do {
        outer = read(0x1f3131, model + 0x10c);
        offset = read(0x1f3137, stack + 28);
        low(2, byte(0x1f313b, stack + 52));
        outer = flags.plus(outer, offset, 4);
        test(Byte(temp), 1);
        inner = outer + 20;
        if (!flags.zf) {
            if (!equal(outer, value)) {
                store(0x1f314c, outer + 8, value);
                store(0x1f314f, outer, 0x461e98);
                store(0x1f3155, outer + 6, Half(data), 2);
            }
            if (!equal(inner, value)) {
                store(0x1f315d, inner + 8, value);
                store(0x1f3160, inner + 6, Half(data), 2);
                store(0x1f31aa, inner, 0x461f64);
            }
        } else {
            offset = read(0x1f3166, outer + 12);
            value = read(0x1f3169, inner + 8);
            store(0x1f316c, stack + 40, offset);
            data = read(0x1f3170, stack + 42);
            temp = model;
            store(0x1f3176, stack + 24, value);
            call(0x1f317a, 0x1f317f, 0x1f31e0);
            data = read(0x1f317f, stack + 24);
            store(0x1f3183, outer + 12, value);
            value = 0x80;
            store(0x1f318b, outer + 6, Half(value), 2);
            store(0x1f318f, outer + 8, 0);
            store(0x1f3196, outer + 16, inner);
            store(0x1f3199, outer, 0x461e98);
            store(0x1f319f, inner + 8, data);
            store(0x1f31a2, inner + 6, Half(value), 2);
            data = value;
            value = flags.logic(0, 4);
            store(0x1f31aa, inner, 0x461f64);
        }
        temp = read(0x1f31b0, stack + 32);
        outer = read(0x1f31b4, stack + 28);
        offset = read(0x1f31b8, model + 0x108);
        temp = flags.increment(temp, 4, false);
        outer = flags.plus(outer, 32, 4);
        flags.minus(temp, offset, 4);
        store(0x1f31c4, stack + 32, temp);
        store(0x1f31c8, stack + 28, outer);
    } while (less());
}

} // namespace halo2::native_frame_world_factory

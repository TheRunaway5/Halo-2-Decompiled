#pragma once

namespace halo2::native_frame_world_setup {

// 122B60. Compare the unrounded extended length against the Xbox
// threshold. The reciprocal uses the rounded stack spill instead.
template<class State> void Setup<State>::normalize() {
    auto &[point, fallback, value, unused, stack, frame, a, b] = gp;
    auto &fpu = s.fp;
    auto &x = s.xmm;
    push(0x122b60, fallback);
    const auto load = [&](Word pc, Word address) { return fp::ext(fp::f(read(pc, address))); };
    fpu.push(load(0x122b61, point + 8));
    fpu.push(load(0x122b64, point + 4));
    fpu.push(load(0x122b67, point));
    at(0x122b69);
    fpu.push(fpu.st(0));
    fpu.st(0) = fp::mul(fpu.st(0), fpu.st(1));
    for (Word i = 0; i < 2; ++i) {
        at(0x122b6d + i * 6);
        fpu.push(fpu.st(2 + i));
        fpu.st(0) = fp::mul(fpu.st(0), fpu.st(3 + i));
        fpu.st(1) = fp::add(fpu.st(1), fpu.st(0));
        fpu.pop();
    }
    fpu.st(0) = fp::root(fpu.st(0));
    fpu.st(3) = fpu.st(0);
    fpu.pop();
    fpu.pop();
    fpu.pop();
    store(0x122b81, stack, fp::u(fp::spill(fpu.st(0))));
    fpu.st(0) = std::fabs(fpu.st(0));
    fpu.push(load(0x122b86, 0x46a0ec));
    s.compare_and_pop(fpu.st(1));
    fpu.pop();
    if (!flags.cf && !flags.zf) {
        value = read(0x122bc8, fallback);
        x[0] = _mm_setzero_ps();
        store(0x122bcd, point, value);
        value = read(0x122bcf, fallback + 4);
        store(0x122bd2, point + 4, value);
        fallback = read(0x122bd5, fallback + 8);
        store(0x122bd8, point + 8, fallback);
        fallback = pop(0x122bdb);
        return finish(0x122bdc);
    }
    x[1] = scalar(0x122b92, 0x46a0d0);
    x[0] = scalar(0x122b9a, stack);
    x[2] = scalar(0x122b9f, point);
    x[1] = sse::scalar(sse::divide(sse::bits(x[1]), sse::bits(x[0])));
    x[2] = multiply(x[2], x[1]);
    store(0x122bab, point, sse::bits(x[2]));
    x[2] = x[1];
    x[2] = multiply(x[2], scalar(0x122bb2, point + 4));
    x[1] = multiply(x[1], scalar(0x122bb7, point + 8));
    store(0x122bbc, point + 4, sse::bits(x[2]));
    store(0x122bc1, point + 8, sse::bits(x[1]));
    fallback = pop(0x122bc6);
    finish(0x122bc7);
}

// 22EDE0. Compare squared speeds without taking a square root.
// Missing second bodies, equal speeds and unordered values return false.
template<class State> void Setup<State>::faster() {
    auto &[result, other, table, saved, stack, frame, objects, index] = gp;
    auto &x = s.xmm;
    push(0x22ede0, index);
    index = result;
    low(0, flags.logic(0, 1));
    if (!equal(other, none)) {
        result = read(0x22edee, 0x52be5c);
        table = read(0x22edf3, result + 68);
        result = read(0x22edf6, 0x4ecbd0);
        other = flags.logic(other & 0xffff, 4);
        other = flags.shift(5 * other, 5, 4);
        push(0x22ee07, objects);
        objects = read(0x22ee08, result + 68);
        result = read(0x22ee0b, table + other + 8);
        index = flags.logic(index & 0xffff, 4);
        result = flags.logic(result & 0xffff, 4);
        other = flags.shift(index * 5, 5, 4);
        other = read(0x22ee22, other + table + 8);
        result *= 3;
        result = read(0x22ee29, objects + result * 4 + 8);
        x[2] = scalar(0x22ee2d, result + 136);
        x[1] = scalar(0x22ee35, result + 140);
        x[0] = scalar(0x22ee3d, result + 144);
        result = flags.plus(result, 136, 4);
        other = flags.logic(other & 0xffff, 4);
        x[6] = multiply(x[2], x[2]);
        x[2] = multiply(x[1], x[1]);
        table = other * 3;
        other = read(0x22ee61, objects + table * 4 + 8);
        x[4] = scalar(0x22ee65, other + 140);
        x[5] = scalar(0x22ee6d, other + 136);
        x[3] = scalar(0x22ee75, other + 144);
        x[1] = multiply(x[0], x[0]);
        other = flags.plus(other, 136, 4);
        x[6] = add(add(x[6], x[2]), x[1]);
        x[0] = multiply(x[5], x[5]);
        x[1] = multiply(x[4], x[4]);
        x[0] = add(x[0], x[1]);
        x[1] = multiply(x[3], x[3]);
        x[0] = add(x[0], x[1]);
        flags.scalar_compare(x[6], x[0], false);
        objects = pop(0x22eeb2);
        if (!flags.cf && !flags.zf) {
            low(0, 1);
            index = pop(0x22eeb7);
            return finish(0x22eeb8);
        }
        low(0, flags.logic(0, 1));
    }
    index = pop(0x22eebb);
    finish(0x22eebc);
}

// 22E1B0. Contact processing belongs to the Phantom services. The last
// lock release may invoke all three, including both output arguments.
template<class State> void Setup<State>::release_record() {
    auto &[value, target, temp, row, stack, frame, datum, unused] = gp;
    stack = flags.minus(stack, 8, 4);
    push(0x22e1b3, row);
    row = value;
    target = 1;
    if (equal(half(0x22e1bb, row + 8), 1, 2)) {
        low(0, byte(0x22e1c1, row + 16));
        const auto active = Word(std::int32_t(std::bit_cast<std::int8_t>(Byte(value))));
        if (equal(Byte(value), 1, 1)) target = active;
        value = active;
        if (equal(target, value)) {
            target = stack + 4;
            push(0x22e1d8, target);
            temp = stack + 12;
            push(0x22e1dd, temp);
            push(0x22e1de, datum);
            push(0x22e1df, row);
            call(0x22e1e0, 0x22e1e5, 0x22e390);
            s.xmm[0] = scalar(0x22e1e5, row + 20);
            target = row;
            call(0x22e1ec, 0x22e1f1, 0x22fe30);
            value = read(0x22e1f1, stack + 4);
            target = read(0x22e1f5, stack + 8);
            push(0x22e1f9, value);
            push(0x22e1fa, target);
            push(0x22e1fb, datum);
            call(0x22e1fc, 0x22e201, 0x22fea0);
        }
    }
    store(0x22e201, row + 8, flags.increment(half(0x22e201, row + 8), 2, true), 2);
    row = pop(0x22e205);
    stack = flags.plus(stack, 8, 4);
    finish(0x22e209);
}

// 22EBA0. The first component either supplies a point directly or
// requires local coordinates, with a second transform for a body pair.
template<class State> void Setup<State>::constraint_points() {
    auto &[value, target, table, saved, stack, frame, transform, row] = gp;
    stack = flags.minus(stack, 104, 4);
    push(0x22eba3, transform);
    push(0x22eba4, row);
    row = value;
    value = read(0x22eba7, row + 36);
    value = flags.logic(value & 0xffff, 4);
    target = 5 * value;
    value = read(0x22ebb2, 0x52be5c);
    table = read(0x22ebb7, value + 68);
    value = read(0x22ebba, stack + 116);
    target = flags.shift(target, 5, 4);
    target = flags.plus(target, table, 4);
    transform = stack + 60;
    call(0x22ebc7, 0x22ebcc);
    if (!equal(half(0x22ebcc, row + 156), none, 2)) {
        target = read(0x22ebd6, stack + 100);
        table = read(0x22ebda, stack + 104);
        value = read(0x22ebde, stack + 108);
        row = flags.plus(row, 104, 4);
        store(0x22ebe5, row, target);
        store(0x22ebe7, row + 4, table);
        store(0x22ebea, row + 8, value);
        row = pop(0x22ebed);
        transform = pop(0x22ebee);
        stack = flags.plus(stack, 104, 4);
        return finish(0x22ebf2, 8);
    }
    value = stack + 8;
    target = stack + 60;
    call(0x22ebfd, 0x22ec02);
    transform_point<false>();
    value = read(0x22ecd2, row + 40);
    if (!equal(value, none)) {
        table = read(0x22ecde, 0x52be5c);
        transform = read(0x22ece4, table + 68);
        value = flags.logic(value & 0xffff, 4);
        target = 5 * value;
        value = read(0x22ecef, stack + 120);
        target = flags.shift(target, 5, 4);
        target = flags.plus(target, transform, 4);
        transform = stack + 60;
        call(0x22ecfc, 0x22ed01);
        value = stack + 8;
        target = transform;
        call(0x22ed07, 0x22ed0c);
        transform_point<true>();
    }
    row = pop(0x22edd6);
    transform = pop(0x22edd7);
    stack = flags.plus(stack, 104, 4);
    finish(0x22eddb, 8);
}

// An anchor is a three-row dot product in Z,Y,X order followed by
// translation. Scale is on the left for point one and right for point
// two. The second Y coefficient is prefetched before publishing X.
template<class State> template<bool second> void Setup<State>::transform_point() {
    auto &x = s.xmm;
    const Word stack = gp[4], row = gp[7];
    auto &out = x[second ? 3 : 0];
    auto &px = x[second ? 0 : 1];
    auto &py = x[second ? 1 : 2];
    auto &pz = x[second ? 2 : 3];
    auto &term = x[4];
    constexpr Word start = second ? 0x22ed0c : 0x22ec02;
    out = scalar(start, stack + 8);
    flags.scalar_compare(out, scalar(start + 6, 0x46a0d0), true);
    px = scalar(start + 13, row + 104);
    py = scalar(start + 18, row + 108);
    pz = scalar(start + 23, row + 112);
    s.set(0, flags.bits() | 2u, 1, 8);
    flags.logic((gp[0] >> 8) & 0x44, 1);
    if (flags.pf) {
        if constexpr (second) {
            px = multiply(px, out);
            py = multiply(py, out);
            pz = multiply(pz, out);
        } else {
            px = multiply(out, px);
            term = multiply(out, py);
            out = multiply(out, pz);
            py = term;
            pz = out;
        }
    }
    constexpr Word first = second ? 0x22ed3a : 0x22ec3f;
    constexpr Word next = second ? 0x22ed74 : 0x22ec76;
    constexpr Word last = second ? 0x22eda2 : 0x22eca1;
    constexpr Word offset = second ? 128 : 116;
    out = scalar(first, stack + 36);
    term = scalar(first + 6, stack + 24);
    out = multiply(out, pz);
    term = multiply(term, py);
    out = add(out, term);
    term = scalar(first + 24, stack + 12);
    term = multiply(term, px);
    out = add(out, term);
    out = add(out, scalar(first + 38, stack + 48));
    term = scalar(first + 44, stack + 28);
    store(first + 50, row + offset, sse::bits(out));
    out = scalar(next, stack + 40);
    out = multiply(out, pz);
    term = multiply(term, py);
    out = add(out, term);
    term = scalar(next + 18, stack + 16);
    term = multiply(term, px);
    out = add(out, term);
    out = add(out, scalar(next + 32, stack + 52));
    store(next + 38, row + offset + 4, sse::bits(out));
    out = scalar(last, stack + 44);
    out = multiply(out, pz);
    pz = scalar(last + 10, stack + 32);
    pz = multiply(pz, py);
    py = scalar(last + 20, stack + 20);
    out = add(out, pz);
    py = multiply(py, px);
    out = add(out, py);
    out = add(out, scalar(last + 38, stack + 56));
    store(last + 44, row + offset + 8, sse::bits(out));
}

// 22CEA0. Preserve the minimum of both model interaction bytes. Only
// unbound descriptors enter the two-point path and release the new lock.
template<class State> void Setup<State>::constraint_record() {
    auto &[value, components, objects, tags, stack, input, model, row] = gp;
    auto &x = s.xmm;
    objects = read(0x22cea0, 0x52d68c);
    push(0x22cea6, tags);
    push(0x22cea7, input);
    input = read(0x22cea8, stack + 12);
    push(0x22ceac, model);
    push(0x22cead, row);
    call(0x22ceae, 0x22ceb3);
    tags = read(0x22ceb3, objects + 68);
    objects = read(0x22ceb6, 0x4ecbd0);
    store(0x22cebc, stack + 20, value);
    value = flags.logic(value & 0xffff, 4);
    objects = read(0x22cec5, objects + 68);
    row = 5 * value;
    value = read(0x22cecb, 0x52be5c);
    components = read(0x22ced0, value + 68);
    value = read(0x22ced3, input + 4);
    value = flags.logic(value & 0xffff, 4);
    value = flags.shift(5 * value, 5, 4);
    value = read(0x22cee1, components + value + 8);
    value = flags.logic(value & 0xffff, 4);
    value *= 3;
    value = read(0x22ceed, objects + value * 4 + 8);
    value = read(0x22cef1, value);
    row = flags.shift(row, 5, 4);
    value = flags.logic(value & 0xffff, 4);
    row = flags.plus(row, tags, 4);
    tags = read(0x22cefd, 0x4f0414);
    value = flags.shift(value, 4, 4);
    model = read(0x22cf06, value + tags + 8);
    value = read(0x22cf0a, input + 16);
    if (!equal(value, none)) {
        value = flags.logic(value & 0xffff, 4);
        value = flags.shift(5 * value, 5, 4);
        value = read(0x22cf1d, components + value + 8);
        value = flags.logic(value & 0xffff, 4);
        components = value * 3;
        objects = read(0x22cf29, objects + components * 4 + 8);
        value = read(0x22cf2d, objects);
        value = flags.logic(value & 0xffff, 4);
        value = flags.shift(value, 4, 4);
        tags = read(0x22cf37, tags + value + 8);
        low(0, byte(0x22cf3b, model + 26));
        low(1, byte(0x22cf3e, tags + 26));
        flags.minus(Byte(value), Byte(components), 1);
        if (!flags.cf && !flags.zf) low(0, components);
        store(0x22cf47, row + 11, Byte(value), 1);
    } else {
        low(1, byte(0x22cf4c, model + 26));
        store(0x22cf4f, row + 11, Byte(components), 1);
    }
    objects = read(0x22cf52, stack + 24);
    model = input + 28;
    push(0x22cf59, objects);
    tags = model;
    store(0x22cf5c, row + 2, 0, 1);
    call(0x22cf60, 0x22cf65);
    low(0, byte(0x22cf65, stack + 24));
    store(0x22cf69, row + 12, Byte(value), 1);
    x[3] = _mm_setzero_ps();
    store(0x22cf6f, row + 4, sse::bits(x[0]));
    store(0x22cf74, row + 8, 0, 2);
    store(0x22cf7a, row + 10, 0, 1);
    components = read(0x22cf7e, input + 4);
    store(0x22cf81, row + 36, components);
    objects = read(0x22cf84, input + 16);
    store(0x22cf87, row + 40, objects);
    low(0, byte(0x22cf8a, input + 52));
    store(0x22cf8d, row + 13, Byte(value), 1);
    low(1, byte(0x22cf90, input + 56));
    store(0x22cf93, row + 14, Byte(components), 1);
    store(0x22cf96, row + 15, 0, 1);
    s.set(2, half(0x22cf9a, input + 12), 2, 0);
    store(0x22cf9e, row + 44, Half(objects), 2);
    s.set(0, half(0x22cfa2, input + 24), 2, 0);
    store(0x22cfa6, row + 46, Half(value), 2);
    tags = flags.logic(none, 4);
    low(0, 127);
    store(0x22cfaf, row + 28, 127, 1);
    store(0x22cfb2, row + 30, 127, 1);
    store(0x22cfb5, row + 32, 127, 1);
    for (Word i = 0; i < 4; ++i)
        store(0x22cfb8 + 3 * i, row + 48 + 4 * i, tags);
    store(0x22cfc4, row + 29, 255, 1);
    store(0x22cfc7, row + 16, 0, 1);
    store(0x22cfcb, row + 17, 0, 1);
    store(0x22cfcf, row + 20, 0);
    store(0x22cfd4, row + 24, 0);
    store(0x22cfd9, row + 31, 255, 1);
    components = input + 40;
    objects = read(0x22cfdf, components);
    value = row + 92;
    store(0x22cfe4, value, objects);
    objects = read(0x22cfe6, components + 4);
    store(0x22cfe9, value + 4, objects);
    components = read(0x22cfec, components + 8);
    store(0x22cfef, value + 8, components);
    components = read(0x22cff2, 0x474d10);
    value = row + 92;
    call(0x22cffb, 0x22d000);
    objects = read(0x22d000, model);
    store(0x22d002, row + 104, objects);
    value = read(0x22d005, model + 4);
    store(0x22d008, row + 108, value);
    components = read(0x22d00b, model + 8);
    store(0x22d00e, row + 112, components);
    store(0x22d011, row + 72, sse::bits(x[3]));
    store(0x22d016, row + 76, sse::bits(x[3]));
    store(0x22d01b, row + 3, Byte(tags), 1);
    store(0x22d01e, row + 140, sse::bits(x[3]));
    store(0x22d026, row + 144, 0, 1);
    store(0x22d02d, row + 145, 0, 1);
    objects = read(0x22d034, input + 58);
    store(0x22d037, row + 156, objects);
    store(0x22d03d, row + 148, tags);
    store(0x22d043, row + 152, sse::bits(x[3]));
    components = read(0x22d04b, input + 16);
    value = read(0x22d04e, input + 4);
    call(0x22d051, 0x22d056);
    const bool reversed = test(Byte(value), 1);
    low(0, byte(0x22d058, row + 2));
    low(0, flags.logic(reversed ? Byte(value) | 2 : Byte(value) & 0xfd, 1));
    store(0x22d063, row + 2, Byte(value), 1);
    if (equal(read(0x22d066, input + 52), tags)) {
        store(0x22d06b, row + 8, flags.increment(half(0x22d06b, row + 8), 2, false), 2);
        value = read(0x22d06f, input + 20);
        components = read(0x22d072, input + 8);
        push(0x22d075, value);
        push(0x22d076, components);
        value = row;
        call(0x22d079, 0x22d07e);
        model = read(0x22d07e, stack + 20);
        value = row;
        call(0x22d084, 0x22d089);
        row = pop(0x22d089);
        value = model;
        model = pop(0x22d08c);
        input = pop(0x22d08d);
        tags = pop(0x22d08e);
        return finish(0x22d08f, 8);
    }
    value = read(0x22d092, stack + 20);
    row = pop(0x22d096);
    model = pop(0x22d097);
    input = pop(0x22d098);
    tags = pop(0x22d099);
    finish(0x22d09a, 8);
}
} // namespace halo2::native_frame_world_setup

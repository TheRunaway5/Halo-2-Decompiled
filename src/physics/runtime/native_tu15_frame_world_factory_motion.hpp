#pragma once

namespace halo2::native_frame_world_factory {

// 37C5D0. Form three basis rows from XYZW with the original x87
// evaluation order. The doubled Z and several products round to single
// precision before reuse. Each spill also updates C1 before the store.
template<class State> void Factory<State>::rotation(Spill spill) {
    auto &q = gp[0];
    auto &out = gp[1];
    auto &stack = gp[4];
    auto &fpu = s.fp;
    const auto value = [&](Word pc, Word address) { return fp::ext(fp::f(read(pc, address))); };
    const auto save = [&](Word pc, Word address) {
        store(pc, address, spill(fpu.st(0), fpu.status));
        fpu.pop();
    };
    const auto times = [&](Word pc, Word index) {
        fpu.st(0) = fp::mul(fpu.st(0), value(pc, q + index));
    };
    const auto diagonal = [&](Word pc, Word right, Word offset) {
        fpu.st(0) = fp::add(fpu.st(0), value(pc, stack + right));
        fpu.st(0) = fp::sub(value(pc + 4, 0x46a0d0), fpu.st(0));
        save(pc + 10, out + offset);
    };

    stack = flags.minus(stack, 28, 4);
    q = read(0x37c5d3, stack + 32);
    for (Word i = 0; i < 3; ++i) {
        constexpr Word site[]{0x37c5d7, 0x37c5db, 0x37c5e0};
        fpu.push(value(site[i], q + 4 * i));
        fpu.st(0) = fp::add(fpu.st(0), fpu.st(0));
    }
    save(0x37c5e5, stack + 32); // 2z reuses the argument slot
    fpu.push(fpu.st(1));
    times(0x37c5eb, 0);
    save(0x37c5ed, stack + 24); // 2xx
    fpu.push(fpu.st(0));
    times(0x37c5f3, 0);
    save(0x37c5f5, stack);      // 2xy
    fpu.push(value(0x37c5f8, stack + 32));
    times(0x37c5fc, 0);
    save(0x37c5fe, stack + 8);  // 2xz
    fpu.push(fpu.st(0));
    times(0x37c604, 4);
    save(0x37c607, stack + 20); // 2yy
    fpu.push(value(0x37c60b, stack + 32));
    times(0x37c60f, 4);
    save(0x37c612, stack + 12); // 2yz
    fpu.push(value(0x37c616, stack + 32));
    times(0x37c61a, 8);
    save(0x37c61d, stack + 4);  // 2zz
    std::swap(fpu.st(0), fpu.st(1));
    times(0x37c623, 12);
    save(0x37c626, stack + 16); // 2xw
    times(0x37c62a, 12);
    fpu.push(value(0x37c62d, stack + 32));
    times(0x37c631, 12);
    q = flags.logic(0, 4);

    fpu.push(value(0x37c636, stack + 4));
    diagonal(0x37c63a, 20, 0);
    fpu.push(value(0x37c646, stack));
    fpu.st(0) = fp::add(fpu.st(0), fpu.st(1));
    save(0x37c64b, out + 4);
    fpu.push(value(0x37c64e, stack + 8));
    fpu.st(0) = fp::sub(fpu.st(0), fpu.st(2));
    save(0x37c654, out + 8);
    store(0x37c657, out + 12, q);

    fpu.push(value(0x37c65a, stack));
    fpu.st(0) = fp::sub(fpu.st(0), fpu.st(1));
    save(0x37c65f, out + 16);
    fpu.pop();
    fpu.push(value(0x37c664, stack + 4));
    diagonal(0x37c668, 24, 20);
    fpu.push(value(0x37c675, stack + 16));
    fpu.st(0) = fp::add(fpu.st(0), value(0x37c679, stack + 12));
    save(0x37c67d, out + 24);
    store(0x37c680, out + 28, q);

    fpu.st(0) = fp::add(fpu.st(0), value(0x37c683, stack + 8));
    save(0x37c687, out + 32);
    fpu.push(value(0x37c68a, stack + 12));
    fpu.st(0) = fp::sub(fpu.st(0), value(0x37c68e, stack + 16));
    save(0x37c692, out + 36);
    fpu.push(value(0x37c695, stack + 20));
    diagonal(0x37c699, 24, 40);
    store(0x37c6a6, out + 44, q);
    stack = flags.plus(stack, 28, 4);
    finish(0x37c6ac, 4);
}

// 31B570. Reload the authored position for all three copies, including
// the last one before loading the quaternion. W is cleared only at the
// original two stores. Keep the original vector memory service, which
// splits each vector write into two observed 64-bit stores.
template<class State> void Factory<State>::motion() {
    auto &[point, source, temp, saved, stack, frame, object, zero] = gp;
    auto &x = s.xmm[0];
    push(0x31b570, frame);
    frame = stack;
    stack = flags.logic(stack & ~15u, 4);
    push(0x31b576, none);
    push(0x31b578, 0x37f8e8);
    point = read(0x31b57d, s.fs_base);
    push(0x31b583, point);
    store(0x31b584, s.fs_base, stack);
    stack = flags.minus(stack, 12, 4);
    push(0x31b58e, object);
    push(0x31b58f, zero);
    object = source;
    zero = flags.logic(0, 4);
    store(0x31b594, stack + 12, object);
    store(0x31b598, object + 8, zero);
    point = read(0x31b59b, frame + 8);
    x = _mm_setzero_ps();
    store(0x31b5a1, object, 0x41e3d8);
    store_vector(0x31b5a7, object + 64, x);
    store_vector(0x31b5ab, object + 80, x);
    store(0x31b5af, object + 12, 0x3f800000);
    store(0x31b5b6, object + 20, zero);
    store(0x31b5b9, object + 24, zero);
    store_vector(0x31b5bc, object + 32, x);
    x = vector(0x31b5c0, point);
    store_vector(0x31b5c3, object + 96, x);
    store(0x31b5c7, object + 108, zero);
    x = vector(0x31b5ca, point);
    store_vector(0x31b5cd, object + 112, x);
    x = vector(0x31b5d1, point);
    point = read(0x31b5d4, frame + 12);
    store_vector(0x31b5d7, object + 176, x);
    x = vector(0x31b5de, point);
    push(0x31b5e1, point);
    source = object + 128;
    store(0x31b5e8, stack + 32, zero);
    store_vector(0x31b5ec, object + 48, x);
    call(0x31b5f0, 0x31b5f5);
    source = read(0x31b5f5, stack + 20);
    store(0x31b5f9, object + 124, zero);
    zero = pop(0x31b5fc);
    point = object;
    store(0x31b5ff, s.fs_base, source);
    object = pop(0x31b606);
    stack = frame;
    frame = pop(0x31b609);
    finish(0x31b60a, 8);
}

// 3234F0 / 324810. A fixed motion extends a keyframed motion. Both
// constructors reset the property through the same service.
template<class State> template<Word entry> void Factory<State>::static_motion() {
    static_assert(entry == 0x3234f0 || entry == 0x324810);
    constexpr bool fixed = entry == 0x324810;
    auto &[value, target, temp, saved, stack, frame, object, unused] = gp;
    push(entry, none);
    push(entry + 2, fixed ? 0x37fee8 : 0x37fec8);
    value = read(entry + 7, s.fs_base);
    push(entry + 13, value);
    store(entry + 14, s.fs_base, stack);
    push(entry + 21, target);
    value = read(entry + 22, stack + 24);
    push(entry + 26, object);
    object = target;
    target = read(entry + 29, stack + 24);
    push(entry + 33, value);
    push(entry + 34, target);
    target = object;
    store(entry + 37, stack + 12, object);
    call(entry + 41, entry + 46);
    value = flags.logic(0, 4);
    push(entry + 48, value);
    target = object;
    store(entry + 51, stack + 20, value);
    store(entry + 55, object, fixed ? 0x41f260 : 0x41f1e0);
    if constexpr (!fixed) store(0x32352d, object + 192, value);
    constexpr Word tail = fixed ? 0x32484d : 0x323533;
    store(tail, object + 16, value);
    call(tail + 3, tail + 8);
    target = read(tail + 8, stack + 8);
    store(tail + 12, object + 124, 0x3f800000);
    value = object;
    object = pop(tail + 21);
    store(tail + 22, s.fs_base, target);
    stack = flags.plus(stack, 16, 4);
    finish(tail + 32, 8);
}

template<class State> template<Word entry> void Factory<State>::motion_derived() {
    static_assert(entry == 0x31b930 || entry == 0x31b9c0 || entry == 0x3249c0);
    auto &[value, target, temp, saved, stack, frame, object, unused] = gp;
    value = read(entry, stack + 8);
    push(entry + 4, object);
    object = target;
    target = read(entry + 7, stack + 8);
    push(entry + 11, value);
    push(entry + 12, target);
    target = object;
    call(entry + 15, entry + 20);
    if constexpr (entry == 0x31b930) {
        value = flags.logic(0, 4);
        store(0x31b946, object, 0x41e458);
        for (Word i = 0; i < 16; ++i) store(0x31b94c + i * 6, object + 192 + 4 * i, value);
    } else store(entry + 20, object, entry == 0x31b9c0 ? 0x41e4d8 : 0x41f2e0);
    value = object;
    constexpr Word tail = entry == 0x31b930 ? 0x31b9ae : entry + 28;
    object = pop(tail);
    finish(tail + 1, 8);
}

template<class State> void Factory<State>::dynamic_motion() {
    auto &[value, target, temp, saved, stack, frame, object, unused] = gp;
    push(0x324e90, frame);
    frame = stack;
    stack = flags.logic(stack & ~15u, 4);
    stack = flags.minus(stack, 12, 4);
    value = read(0x324e99, frame + 12);
    push(0x324e9c, object);
    object = target;
    target = read(0x324e9f, frame + 8);
    push(0x324ea2, value);
    push(0x324ea3, target);
    target = object;
    call(0x324ea6, 0x324eab);
    value = 0x3f800000;
    store(0x324eb0, object, 0x41f360);
    for (Word i = 0; i < 4; ++i) store(0x324eb6 + 6 * i, object + 224 + 4 * i, value);
    s.xmm[0] = _mm_setzero_ps();
    store_vector(0x324ed1, object + 240, s.xmm[0]);
    store_vector(0x324ed8, object + 256, s.xmm[0]);
    store_vector(0x324edf, object + 192, s.xmm[0]);
    store_vector(0x324ee6, object + 208, s.xmm[0]);
    store(0x324eed, object + 16, 0xbf800000);
    value = object;
    object = pop(0x324ef6);
    stack = frame;
    frame = pop(0x324ef9);
    finish(0x324efa, 8);
}

} // namespace halo2::native_frame_world_factory

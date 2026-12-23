#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"

namespace halo2::native_frame_map_support {

// 50680 initializes a single 80-byte block. The nine integer draws and two
// scaled draws all use the shared stream. Every seed load follows the last
// output store, which may itself alias the stream or notify an observer.
template<class State>
inline void Frame<State>::seed_block() {
    auto& seed = gp[0];
    auto& value = gp[1];
    auto& block = gp[2];
    auto& stack = gp[4];
    auto& next = gp[7];
    push(0x50680, value);
    push(0x50681, next);
    seed = flags.logic(0, 4);
    value = 20;
    next = block;
    // A direct window completes all 20 writes with the same store serial.
    // Otherwise report every committed iteration, including the last.
    this->at(0x5068b);
    if (!this->remapped && !this->delta)
        native_frame_stores::clear_words<0x5068b, 20>(s, next, value);
    while (value) {
        physics_step_detail::w(s.memory, s.observe, 0x5068b, next, 4, seed);
        next += s.other_flags & 1024u ? Word(-4) : 4u;
        --value;
        if (s.services.instruction) s.services.instruction(0x5068b);
    }
    if (!this->admit()) throw Resume{0x5068d};
    seed = read(0x5068d, 0x4f3cd8);
    const auto draw = [&](Word pc) {
        value = read(pc, seed + 4);
        value = flags.product(value, 0x19660d);
        value = flags.plus(value, 0x3c6ef35f, 4);
        store(pc + 15, seed + 4, value);
        value = flags.right(value, 16, 4, false);
    };
    draw(0x50692);
    store(0x506a7, block, value);
    for (Word i = 0; i < 8; ++i) {
        draw(0x506a9 + 24 * i);
        store(0x506be + 24 * i, block + 4 * (i + 1), value);
    }
    for (Word i = 0; i < 2; ++i) {
        const Word pc = 0x50769 + 48 * i;
        draw(pc);
        test(value);
        store(pc + 23, stack + 4, value);
        s.fp.push(static_cast<long double>(fp::si(read(pc + 27, stack + 4))));
        // The preceding logical shift bounds each sample to 0..65535.
        // Preserve the signed-correction branch if the source flags change.
        if (less()) s.fp.st(0) = fp::add(s.fp.st(0), extended(pc + 33, 0x46a0c8));
        s.fp.st(0) = fp::mul(s.fp.st(0), extended(pc + 39, 0x46a160));
        if (i) next = pop(0x507c6);
        store(i ? 0x507c7 : 0x50796, block + 72 + i * 4, fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
    }
    value = pop(0x507ca);
    finish(0x507cb);
}

// C5B00 handles both the attachment lookup and a new allocation. Keep the
// live timestamp in XMM5 across services, since they may return a new value.
template<class State>
inline void Frame<State>::attach_effect() {
    auto& stack = gp[4];
    push(0xc5b00, gp[1]);
    push(0xc5b01, gp[5]);
    gp[5] = read(0xc5b02, 0x4ecbec);
    test(gp[5]);
    store(0xc5b0a, stack + 4, none);
    if (!flags.zf) {
        s.set(0, byte(0xc5b18, gp[5] + 0x29), 1, 0);
        if (test(Byte(gp[0]), 1)) {
            push(0xc5b23, gp[3]);
            gp[3] = read(0xc5b24, stack + 16);
            if (!equal(gp[3], none)) {
                push(0xc5b31, gp[7]);
                gp[7] = read(0xc5b32, stack + 24);
                if (!equal(gp[7], none)) {
                    const bool scanned = resolve_effect();
                    if (scanned) {
                        gp[0] = read(0xc5c54, stack + 16);
                        gp[6] = pop(0xc5c58);
                        gp[7] = pop(0xc5c59);
                        gp[3] = pop(0xc5c5a);
                        gp[5] = pop(0xc5c5b);
                        gp[1] = pop(0xc5c5c);
                        finish(0xc5c5d, 8);
                        return;
                    }
                    gp[6] = pop(0xc5ce4);
                }
                gp[7] = pop(0xc5ce5);
            }
            gp[3] = pop(0xc5ce6);
        }
    }
    gp[0] = read(0xc5ce7, stack + 4);
    gp[5] = pop(0xc5ceb);
    gp[1] = pop(0xc5cec);
    finish(0xc5ced, 8);
}

template<class State>
inline bool Frame<State>::resolve_effect() {
    auto& x = s.xmm;
    auto& value = gp[0];
    auto& table = gp[1];
    auto& index = gp[2];
    auto& handle = gp[3];
    auto& stack = gp[4];
    auto& pool = gp[5];
    auto& definition = gp[6];
    auto& object = gp[7];
    value = read(0xc5b3f, 0x51df54);
    test(value);
    x[0] = _mm_setzero_ps();
    if (!flags.zf && !equal(byte(0xc5b4b, value), 0, 1)) {
        x[5] = _mm_cvtsi32_ss(x[5], fp::si(read(0xc5b50, value + 8)));
        x[5] = _mm_mul_ss(x[5], sse::scalar(read(0xc5b55, value + 4)));
    } else x[5] = x[0];
    table = read(0xc5b5f, 0x4f0414);
    value = flags.shift(flags.logic(handle & 0xffff, 4), 4, 4);
    push(0xc5b6f, definition);
    definition = read(0xc5b70, value + table + 8);
    if (!equal(half(0xc5b74, definition + 2), 2, 2)) {
        allocate_effect();
        return false;
    }
    value = flags.logic(object & 0xffff, 4);
    index = value * 3;
    value = read(0xc5b89, 0x4ecbd0);
    table = read(0xc5b8e, value + 0x44);
    value = table + index * 4;
    if (!equal(byte(0xc5b94, value + 3), 5, 1)) return false;
    index = read(0xc5b9e, value + 8);
    definition = read(0xc5ba1, index + 0xc8);
    table = definition;
    call(0xc5ba9, 0xc5bae, 0xbcfb0);
    store(0xc5bae, stack + 24, value);
    push(0xc5bb2, none);
    value = definition;
    call(0xc5bb6, 0xc5bbb, 0xbcdf0);
    if (!test(value)) return false;
    index = flags.logic(0, 4);
    table = pool;
    call(0xc5bc7, 0xc5bcc, 0x16ea60);
    handle = flags.logic(none, 4);
    if (!equal(value, none)) {
        table = read(0xc5bd4, pool + 0x24);
        index = read(0xc5bd7, pool + 0x44);
        table = flags.product(table, value);
        handle = signed_half(0xc5bdd, table + index);
        handle = flags.logic(flags.shift(handle, 16, 4) | value, 4);
    }
    if (equal(handle, none)) return false;
    do {
        definition = read(0xc5bf0, pool + 0x44);
        table = read(0xc5bf3, 0x4f0414);
        object = flags.product(flags.logic(handle & 0xffff, 4), 0x110);
        value = read(0xc5c07, object + definition + 8);
        object = flags.plus(object, definition, 4);
        value = flags.shift(flags.logic(value & 0xffff, 4), 4, 4);
        index = read(0xc5c15, value + table + 8);
        if (equal(half(0xc5c19, index + 2), 1, 2)) {
            value = read(0xc5c20, object + 12);
            table = read(0xc5c23, stack + 24);
            push(0xc5c27, value);
            push(0xc5c28, table);
            call(0xc5c29, 0xc5c2e, 0xc62b0);
            if (!equal(value, none)) {
                value = read(0xc5c33, stack + 28);
                definition = object + 0x14;
                call(0xc5c3a, 0xc5c3f, 0xbbe00);
                store(0xc5c3f, object + 4, sse::bits(x[5]));
            }
        }
        value = handle;
        definition = pool;
        call(0xc5c48, 0xc5c4d, 0x16ea20);
        handle = value;
    } while (!equal(handle, none));
    return true;
}

template<class State>
inline void Frame<State>::allocate_effect() {
    auto& x = s.xmm;
    auto& value = gp[0];
    auto& count = gp[1];
    auto& data = gp[2];
    auto& definition = gp[6];
    auto& index = gp[7];
    value = read(0xc5c60, definition + 4);
    if (!test(value)) return;
    data = gp[5];
    call(0xc5c69, 0xc5c6e, 0x16e6a0);
    equal(value, none);
    store(0xc5c71, gp[4] + 16, value);
    if (flags.zf) return;
    data = read(0xc5c77, gp[5] + 0x44);
    x[1] = sse::scalar(read(0xc5c7a, 0x46a0dc));
    value = flags.product(flags.logic(value & 0xffff, 4), 0x110);
    value = flags.plus(value, data, 4);
    s.set(2, byte(0xc5c8f, value + 2), 1, 0);
    s.set(2, flags.logic(data & 0xfd, 1), 1, 0);
    s.set(2, flags.logic(Byte(data) | 1, 1), 1, 0);
    store(0xc5c98, value + 2, Byte(data), 1);
    if (!equal(half(0xc5c9b, definition + 2), 0, 2)) x[1] = x[0];
    store(0xc5ca5, value + 4, sse::bits(x[1]));
    store(0xc5caa, value + 3, 0, 1);
    if (!equal(half(0xc5cae, definition + 2), 0, 2))
        x[0] = sse::scalar(read(0xc5cb5, 0x46a0d0));
    store(0xc5cbd, value + 12, index);
    store(0xc5cc0, value + 16, sse::bits(x[0]));
    store(0xc5cc5, value + 8, gp[3]);
    count = read(0xc5cc8, definition + 0x68);
    index = flags.logic(0, 4);
    test(count);
    if (!greater()) return;
    data = value + 0x20;
    do {
        call(0xc5cd4, 0xc5cd9);
        value = read(0xc5cd9, definition + 0x68);
        index = flags.increment(index, 4, false);
        data = flags.plus(data, 0x50, 4);
        equal(index, value);
    } while (less());
}

} // namespace halo2::native_frame_map_support

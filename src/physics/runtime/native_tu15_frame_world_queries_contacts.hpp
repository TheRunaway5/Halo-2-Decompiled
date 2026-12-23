#pragma once

#include "physics/runtime/native_tu15_frame_world_queries_boundary.hpp"

namespace halo2::native_frame_world_queries {

// 1CE1E0. Follow shape wrappers to the owner sentinel. Its predecessor
// carries the returned handle. A plain terminal shape yields NONE.
template<class State> void Queries<State>::owner_handle() {
    auto &[result, next, shape, b, stack, frame, source, tag] = gp;
    next = read(0x1ce1e0, shape + 12);
    result = flags.logic(none, 4);
    if (test(next)) {
        push(0x1ce1ea, tag);
        do {
            tag = read(0x1ce1f0, next);
            if (equal(read(0x1ce1f2, tag + 8), 0xcabcabb0)) break;
            shape = next;
            next = read(0x1ce1fd, shape + 12);
        } while (test(next));
        tag = pop(0x1ce204);
    }
    next = read(0x1ce205, shape + 12);
    if (test(next)) result = read(0x1ce20c, shape + 4);
    finish(0x1ce20f);
}

// 1D7B60. Resolve the body through the component and object tables.
// Only a unit with the response bit can suppress the first coefficient.
template<class State> void Queries<State>::material() {
    auto &[body, table, data, b, stack, frame, result, source] = gp;
    table = read(0x1d7b60, 0x52be5c);
    data = read(0x1d7b66, table + 0x44);
    table = read(0x1d7b69, 0x4ecbd0);
    body = flags.logic(body & 0xffffu, 4);
    body = flags.shift(body * 5u, 5, 4);
    body = read(0x1d7b7a, data + body + 8);
    data = read(0x1d7b7e, table + 0x44);
    body = flags.logic(body & 0xffffu, 4) * 3u;
    s.set(1, read<Byte>(0x1d7b89, data + body * 4u + 3), 1, 0);
    body = data + body * 4u;
    data = flags.shift(1, Byte(table), 4);
    bool suppress = false;
    if (test(data & 2u, 1)) {
        body = read(0x1d7b9c, body + 8);
        table = read(0x1d7b9f, body);
        data = read(0x1d7ba1, 0x4f0414);
        table = flags.logic(table & 0xffffu, 4);
        table = flags.shift(table, 4, 4);
        table = read(0x1d7bb0, data + table + 8);
        data = read(0x1d7bb4, table + 0x1ec);
        data = flags.right(data, 19, 4, false);
        if (test(data & 1u, 1)) {
            suppress = !equal(read(0x1d7bc2, body + 0x248), none);
            if (!suppress) {
                body = read(0x1d7bcb, body + 0x134);
                body = flags.right(body, 1, 4, false);
                suppress = test(body & 1u, 1);
            }
        }
    }
    s.xmm[0] = suppress ? _mm_setzero_ps() : sse::scalar(read(0x1d7be6, source + 0x3c));
    store(suppress ? 0x1d7bda : 0x1d7beb, result + 8, sse::bits(s.xmm[0]));
    table = read(suppress ? 0x1d7bdf : 0x1d7bf0, source + 0x40);
    store(suppress ? 0x1d7be2 : 0x1d7bf3, result + 12, table);
    finish(suppress ? 0x1d7be5 : 0x1d7bf6);
}

template<class State> void Queries<State>::shape_query() {
    auto &[method, shape, argument, b, stack, frame, source, dest] = gp;
    argument = read(0x281530, stack + 12);
    shape = read(0x281534, shape + 8);
    method = read(0x281537, shape);
    push(0x281539, argument);
    argument = read(0x28153a, stack + 12);
    push(0x28153e, argument);
    call(0x28153f, 0x281542, read(0x28153f, method + 12));
    shape = read(0x281542, stack + 4);
    store(0x281546, shape, Byte(method), 1);
    method = shape;
    finish(0x28154a, 12);
}

// 1D7FC0. The two material lookups may edit their output and the next
// body's wrapper chain. Use their live stack slots for the geometric mean,
// and preserve the separate single-precision spill before comparing.
template<class State> void Queries<State>::impact() {
    auto &[shape, node, body, output, stack, event, side, pair] = gp;
    stack = flags.minus(stack, 12, 4);
    push(0x1d7fc3, event);
    event = read(0x1d7fc4, stack + 20);
    push(0x1d7fc8, side);
    side = flags.logic(0, 4);
    push(0x1d7fcb, output);
    do {
        body = test(side) ? read(0x1d7fd9, pair + 12) : read(0x1d7fd4, pair + 8);
        node = read(0x1d7fdc, body + 12);
        shape = body;
        while (test(node)) {
            shape = node;
            node = read(0x1d7fe7, shape + 12);
        }
        shape = equal(read(0x1d7fee, shape + 24), 1)
            ? read(0x1d7ff4, shape + 32) : flags.logic(0, 4);
        node = stack + 28;
        push(0x1d7fff, node);
        node = stack + 16;
        push(0x1d8004, node);
        node = read(0x1d8005, body);
        output = stack + 24 + side * 4u;
        call(0x1d800b, 0x1d8010);
        side = flags.increment(side, 4, false);
        flags.minus(side, 2, 4);
    } while (flags.sf != flags.of);

    auto &x = s.fp;
    const auto load_float = [&](Word pc, Word address) { return fp::ext(fp::f(read(pc, address))); };
    x.push(load_float(0x1d8016, stack + 16));
    node = read(0x1d801a, 0x51df54);
    x.st(0) = fp::mul(x.st(0), load_float(0x1d8020, stack + 20));
    output = pop(0x1d8024);
    at(0x1d8025);
    x.st(0) = fp::root(x.st(0));
    x.st(0) = fp::mul(x.st(0), load_float(0x1d8027, stack + 28));
    at(0x1d802b);
    store(0x1d802b, stack + 28, fp::u(fp::spill(x.st(0))));
    x.pop();
    x.push(load_float(0x1d802f, event + 20));
    x.push(load_float(0x1d8032, stack + 28));
    at(0x1d8036);
    s.compare_and_pop(x.st(1));
    x.pop();
    bool replace = !flags.cf && !flags.zf;
    if (!replace) {
        body = static_cast<Word>(static_cast<std::int16_t>(read<Half>(0x1d803c, node + 2)));
        shape = read(0x1d8040, node + 8);
        at(0x1d8043);
        s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], fp::si(body));
        const auto elapsed = sse::multiply(sse::bits(s.xmm[0]), read(0x1d8047, 0x46a238));
        s.xmm[0] = _mm_move_ss(s.xmm[0], sse::scalar(elapsed));
        store(0x1d804f, stack + 24, elapsed);
        x.push(load_float(0x1d8055, stack + 24));
        at(0x1d8059);
        store(0x1d8059, stack + 8, fp::integer_spill(x.st(0)));
        x.pop();
        side = read(0x1d805d, event + 16);
        body = read(0x1d8060, stack + 8);
        shape = flags.minus(shape, side, 4);
        flags.minus(shape, body, 4);
        replace = flags.sf == flags.of;
    }
    if (replace) {
        s.xmm[0] = sse::scalar(read(0x1d806a, stack + 28));
        store(0x1d8070, event + 20, sse::bits(s.xmm[0]));
        shape = read(0x1d8075, node + 8);
        side = pop(0x1d8078);
        store(0x1d8079, event + 16, shape);
        event = pop(0x1d807c);
    } else {
        node = read(0x1d8083, node + 8);
        side = pop(0x1d8086);
        store(0x1d8087, event + 16, node);
        event = pop(0x1d808a);
    }
    stack = flags.plus(stack, 12, 4);
    finish(replace ? 0x1d8080 : 0x1d808e, 8);
}

template<class State> void Queries<State>::invalidate() {
    auto &[record, contact, input, b, stack, frame, source, dest] = gp;
    input = read(0x316510, stack + 4);
    record = read(0x316514, input + 20);
    s.fp.push(fp::ext(fp::f(read(0x316517, record + 12))));
    s.fp.comparison(fp::ext(fp::f(read(0x31651a, contact + 8))), 1);
    s.set(0, s.fp.word(), 2, 0);
    flags.logic((record >> 8) & 5u, 1);
    if (!flags.pf) {
        store(0x316524, contact + 4, 0);
        store(0x31652b, input + 32, 1);
    }
    finish(0x316532, 4);
}

// Both indexed lookups use a 16-bit source key and a byte-sized remap.
// The point and property tables have independent bases and strides.
template<class State> void Queries<State>::point() {
    auto &[index, owner, entries, b, stack, frame, source, dest] = gp;
    index = read<Half>(0x323020, stack + 4);
    entries = read(0x323025, owner + 0x30);
    index = read<Byte>(0x323028, entries + index);
    entries = read(0x32302c, owner + 0x44);
    index = flags.shift(index, 5, 4);
    index = flags.plus(index, entries, 4);
    finish(0x323034, 4);
}

template<class State> void Queries<State>::property() {
    auto &[index, owner, entries, b, stack, frame, source, dest] = gp;
    index = read<Half>(0x323040, stack + 4);
    entries = read(0x323045, owner + 0x30);
    index = read<Byte>(0x323048, entries + index);
    entries = read(0x32304c, owner + 0xa0);
    index = flags.product(index, 28);
    index = flags.plus(index, entries, 4);
    finish(0x323057, 4);
}

} // namespace halo2::native_frame_world_queries

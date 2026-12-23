#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include <cstdlib>

namespace halo2::native_contact_creation {
using namespace native_tu15_contact;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_CONTACT_CREATION") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

enum class List { body, world, constraint };

// 31FE70, 322440 and 322360 have the same backwards notification and
// stable compaction. The list may be edited or moved by every callback.
// Reload the backing storage after each callback.
template<List kind, class State, class Dispatch>
void notify(State &s, Dispatch dispatch) {
    constexpr bool world = kind == List::world;
    constexpr bool constraint = kind == List::constraint;
    constexpr Word listeners = world ? 0xb4u : 0x60u;
    constexpr Word count = listeners + 4;
    Frame<State, 0x3b90u> frame{s};
    auto &[base, listener, cursor, event, sp, bp, owner, index] = s.gp;
    auto &flags = s.flags;
    constexpr Word entry = constraint ? 0x322360u : world ? 0x322440u : 0x31fe70u;
    frame.push(entry, event);
    if constexpr (!constraint) event = frame.read(entry + 1, sp + 12);
    frame.push(entry + (constraint ? 1 : 5), owner);
    owner = frame.read(entry + (constraint ? 2 : 6), sp + 12);
    frame.push(entry + (constraint ? 6 : 10), index);
    if constexpr (!constraint) frame.store(entry + 11, event + 16, 4, world ? 0u : owner);
    index = frame.read(constraint ? 0x322367u : world ? 0x322452u : 0x31fe7eu, owner + count);
    const auto decrement = [&](Word pc, Word &value) {
        frame.at(pc); value = flags.increment(value, 4, true);
        frame.at(pc + 1);
        return !flags.sf;
    };
    if (decrement(constraint ? 0x32236au : world ? 0x322458u : 0x31fe81u, index)) {
        if constexpr (constraint) event = frame.read(0x32236du, sp + 20);
        if constexpr (world) frame.at(0x32245bu);
        constexpr Word walk = constraint ? 0x322371u : world ? 0x322460u : 0x31fe84u;
        constexpr Word slot = walk + (world ? 6 : 3);
        do {
            base = frame.read(walk, owner + listeners);
            listener = frame.read(slot, base + 4 * index);
            frame.at(slot + 3); flags.logic(listener, 4);
            frame.at(slot + 5);
            if (!flags.zf) {
                cursor = frame.read(slot + 7, listener);
                frame.push(slot + 9, event);
                frame.indirect(slot + 10, slot + (constraint ? 13 : 12), cursor + (constraint ? 8 : 0), dispatch);
            }
        } while (decrement(slot + (constraint ? 13 : 12), index));
    }
    constexpr Word reload = constraint ? 0x322384u : world ? 0x322475u : 0x31fe96u;
    constexpr Word stride = world ? 6 : 3;
    cursor = frame.read(reload, owner + count);
    if (decrement(reload + stride, cursor)) {
        frame.at(reload + stride + 3);
        constexpr Word scan = constraint ? 0x322390u : world ? 0x322480u : 0x31fea0u;
        constexpr Word empty = scan + stride;
        constexpr Word shorten = empty + 6 + stride;
        constexpr Word move = constraint ? 0x3223b0u : world ? 0x3224a1u : 0x31fec0u;
        constexpr Word shift = move + stride;
        do {
            base = frame.read(scan, owner + listeners);
            flags.minus(frame.read(empty, base + cursor * 4), 0, 4);
            frame.at(empty + 4);
            if (flags.zf) {
                event = frame.read(empty + 6, owner + count);
                frame.at(shorten); event = flags.increment(event, 4, true);
                frame.at(shorten + 1); listener = event;
                frame.at(shorten + 3); flags.minus(cursor, listener, 4);
                frame.store(shorten + 5, owner + count, 4, event);
                frame.at(shorten + 5 + stride); base = cursor;
                frame.at(shorten + 7 + stride);
                if (flags.sf != flags.of) {
                    if constexpr (!world) frame.at(shorten + 9 + stride);
                    do {
                        listener = frame.read(move, owner + listeners);
                        index = frame.read(shift, listener + base * 4 + 4);
                        frame.at(shift + 4); listener += base * 4;
                        frame.store(shift + 7, listener, 4, index);
                        listener = frame.read(shift + 9, owner + count);
                        frame.at(shift + 9 + stride); base = flags.increment(base, 4, false);
                        frame.at(shift + 10 + stride); flags.minus(base, listener, 4);
                        frame.at(shift + 12 + stride);
                    } while (flags.sf != flags.of);
                }
            }
        } while (decrement(shift + 14 + stride, cursor));
    }
    constexpr Word leave = constraint ? 0x3223c7u : world ? 0x3224beu : 0x31fed7u;
    frame.pop(leave, 7); frame.pop(leave + 1, 6); frame.pop(leave + 2, 3);
    frame.finish(leave + 3, 0);
}

// Actual 322D20. Keep the original stack event alive across the listener
// chain. The padding at +2 and the word at +0x10 have no template value.
template<class State, class Dispatch>
struct Creation : Frame<State, 0x3b70u> {
    using Base = Frame<State, 0x3b70u>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::pc;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::call;
    using Base::indirect;
    Dispatch dispatch;
    Word &a = gp[0], &c = gp[1], &d = gp[2], &manager = gp[3];
    Word &sp = gp[4], &bp = gp[5], &point = gp[6], &other = gp[7];

    void fp_at(Word site) { at(site); s.require_x87(); }
    auto operand(Word site, Word address) {
        fp_at(site);
        return ext(f(r(s.memory, address, 4)));
    }
    void load(Word site, Word address) { s.fp.push(operand(site, address)); }
    void product(Word site, Word address) {
        const auto factor = operand(site, address);
        s.fp.st(0) = mul(s.fp.st(0), factor);
    }
    void sum(Word site, Word address) {
        const auto term = operand(site, address);
        s.fp.st(0) = add(s.fp.st(0), term);
    }
    void publish(Word site, Word address, bool remove = true) {
        fp_at(site);
        w(s.memory, s.observe, pc(site), address, 4, u(spill(s.fp.st(0))));
        if (remove) s.fp.pop();
    }
    void vector(Word site, unsigned index, Word address) {
        at(site); s.xmm[index] = v(s.memory, address);
    }

    void follow(Word site, Word &parent, Word next) {
        at(site);
        if (flags.zf) return;
        if (next != site + 2) at(site + 2);
        do {
            at(next); a = parent;
            parent = read(next + 2, a + 12);
            at(next + 5); flags.logic(parent, 4);
            at(next + 7);
        } while (!flags.zf);
    }

    void begin() {
        push(0x322d20u, bp);
        at(0x322d21u); bp = sp;
        at(0x322d23u); sp = flags.logic(sp & ~15u, 4);
        at(0x322d26u); sp = flags.minus(sp, 0x74u, 4);
        push(0x322d29u, manager);
        at(0x322d2au); manager = c;
        d = read(0x322d2cu, manager + 0xa4u);
        at(0x322d32u); flags.minus(d, 250, 4);
        push(0x322d38u, point);
        push(0x322d39u, other);
        store(0x322d3au, sp + 0x28, 4, manager);
        at(0x322d3eu);
    }
    void allocate_point() {
        a = read(0x322d44u, bp + 8);
        c = read(0x322d47u, a + 12);
        at(0x322d4au); flags.logic(c, 4);
        follow(0x322d4cu, c, 0x322d50u);
        other = read(0x322d59u, bp + 12);
        point = read(0x322d5cu, a + 32);
        c = read(0x322d5fu, other + 12);
        at(0x322d62u); flags.logic(c, 4);
        store(0x322d64u, sp + 0x2c, 4, point);
        at(0x322d68u); a = other;
        follow(0x322d6au, c, 0x322d70u);
        at(0x322d79u); flags.logic(d, 4);
        a = read(0x322d7bu, a + 32);
        store(0x322d7eu, sp + 0x1c, 4, a);
        at(0x322d82u);
        if (flags.zf) {
            at(0x322d84u); c = manager + 16;
            push(0x322d87u, c);
            c = read(0x322d88u, manager + 8);
            call(0x322d8bu, 0x322d90u, 0x317350u, dispatch);
        }
        at(0x322d90u); d = sp + 0x18;
        push(0x322d94u, d);
        at(0x322d95u); a = sp + 0x28;
        push(0x322d99u, a);
        at(0x322d9au); c = manager + 16;
        call(0x322d9du, 0x322da2u, 0x325f80u, dispatch);
    }

    void relative_velocity() {
        c = read(0x322da2u, point + 0x3c);
        point = read(0x322da5u, bp + 20);
        d = read(0x322da8u, c);
        at(0x322daau); manager = a; // BX holds the new contact index.
        at(0x322dacu); a = sp + 0x30;
        push(0x322db0u, a);
        push(0x322db1u, point);
        indirect(0x322db2u, 0x322db5u, d + 0x58, dispatch);
        c = read(0x322db5u, sp + 0x1c);
        c = read(0x322db9u, c + 0x3c);
        d = read(0x322dbcu, c);
        at(0x322dbeu); a = sp + 0x40;
        push(0x322dc2u, a);
        push(0x322dc3u, point);
        indirect(0x322dc4u, 0x322dc7u, d + 0x58, dispatch);
        auto &x = s.xmm;
        vector(0x322dc7u, 0, sp + 0x30);
        vector(0x322dccu, 2, sp + 0x40);
        vector(0x322dd1u, 1, point + 16);
        a = read(0x322dd5u, bp + 8);
        at(0x322dd8u); x[2] = _mm_sub_ps(x[2], x[0]);
        at(0x322ddbu); x[0] = x[2];
        at(0x322ddeu); x[0] = _mm_mul_ps(x[0], x[1]);
        at(0x322de1u); x[1] = x[0];
        at(0x322de4u); x[1] = _mm_shuffle_ps(x[1], x[0], 85);
        at(0x322de8u); x[2] = x[0];
        at(0x322debu); c = sp + 32;
        at(0x322defu); x[1] = _mm_add_ss(x[1], x[0]);
        at(0x322df3u); x[2] = _mm_shuffle_ps(x[2], x[0], 170);
        at(0x322df7u); x[2] = _mm_add_ss(x[2], x[1]);
        store(0x322dfbu, c, 4, u(_mm_cvtss_f32(x[2])));
    }

    void material_and_point() {
        c = read(0x322dffu, a + 12);
        at(0x322e02u); flags.logic(c, 4);
        follow(0x322e04u, c, 0x322e06u);
        c = read(0x322e0fu, a + 32);
        d = read(0x322e12u, other + 12);
        at(0x322e15u); c = flags.plus(c, 0x48, 4);
        at(0x322e18u); flags.logic(d, 4);
        at(0x322e1au); a = other;
        follow(0x322e1cu, d, 0x322e20u);
        a = read(0x322e29u, a + 32);
        load(0x322e2cu, a + 0x4c);
        at(0x322e2fu); a = flags.plus(a, 0x48, 4);
        product(0x322e32u, c + 4);
        d = read(0x322e35u, sp + 0x18);
        store(0x322e39u, sp + 0x5c, 2, manager & 65535);
        store(0x322e3eu, sp + 0x68, 4, other);
        fp_at(0x322e42u); s.fp.st(0) = root(s.fp.st(0));
        store(0x322e44u, sp + 0x7c, 4, 0);
        publish(0x322e4cu, d + 8);
        load(0x322e4fu, a + 8);
        a = read(0x322e52u, sp + 0x18);
        product(0x322e56u, c + 8);
        c = read(0x322e59u, bp + 8);
        store(0x322e5cu, sp + 0x64, 4, c);
        fp_at(0x322e60u); s.fp.st(0) = root(s.fp.st(0));
        publish(0x322e62u, a + 12);
        a = read(0x322e65u, sp + 0x24);
        load(0x322e69u, point + 12);
        vector(0x322e6cu, 0, point);
        at(0x322e6fu); vw(s.memory, s.observe, pc(0x322e6fu), a, s.xmm[0]);
        vector(0x322e72u, 0, point + 16);
        at(0x322e76u); vw(s.memory, s.observe, pc(0x322e76u), a + 16, s.xmm[0]);
        publish(0x322e7au, a + 12);
    }

    bool accepted() {
        d = read(0x322e7du, sp + 0x24);
        c = read(0x322e81u, sp + 0x18);
        a = read(0x322e85u, sp + 0x28);
        store(0x322e89u, sp + 0x70, 4, d);
        d = read(0x322e8du, sp + 0x20);
        store(0x322e91u, sp + 0x74, 4, c);
        at(0x322e95u); c = sp + 0x5c;
        store(0x322e99u, sp + 0x78, 4, d);
        d = read(0x322e9du, a + 8);
        push(0x322ea0u, c);
        push(0x322ea1u, d);
        store(0x322ea2u, sp + 0x68, 4, a);
        call(0x322ea6u, 0x322eabu, 0x322440u, dispatch);
        other = read(0x322eabu, sp + 0x34);
        a = read(0x322eafu, other + 0x64);
        at(0x322eb2u); sp = flags.plus(sp, 8, 4);
        at(0x322eb5u); flags.logic(a, 4);
        at(0x322eb7u);
        if (!flags.zf) {
            at(0x322eb9u); a = sp + 0x5c;
            push(0x322ebdu, a);
            push(0x322ebeu, other);
            call(0x322ebfu, 0x322ec4u, 0x31fe70u, dispatch);
            at(0x322ec4u); sp = flags.plus(sp, 8, 4);
        }
        c = read(0x322ec7u, sp + 0x1c);
        a = read(0x322ecbu, c + 0x64);
        at(0x322eceu); flags.logic(a, 4);
        at(0x322ed0u);
        if (!flags.zf) {
            at(0x322ed2u); d = sp + 0x5c;
            push(0x322ed6u, d);
            push(0x322ed7u, c);
            call(0x322ed8u, 0x322eddu, 0x31fe70u, dispatch);
            c = read(0x322eddu, sp + 0x24);
            at(0x322ee1u); sp = flags.plus(sp, 8, 4);
        }
        flags.minus(read(0x322ee4u, sp + 0x7c), 1, 4);
        at(0x322ee9u);
        if (!flags.zf) return true;
        c = read(0x322eebu, sp + 0x28);
        a = read(0x322eefu, c);
        push(0x322ef1u, manager);
        indirect(0x322ef2u, 0x322ef5u, a + 8, dispatch);
        return false;
    }

    void complete() {
        a = read(0x322f02u, sp + 0x18);
        load(0x322f06u, a + 12);
        d = read(0x322f09u, bp + 16);
        product(0x322f0cu, d + 0x30);
        product(0x322f0fu, sp + 0x20);
        product(0x322f13u, 0x46a35cu);
        publish(0x322f19u, a + 4, false);
        a = read(0x322f1cu, sp + 0x18);
        sum(0x322f20u, point + 12);
        publish(0x322f23u, a + 0x14);
        c = read(0x322f26u, c + 0x3c);
        d = read(0x322f29u, other + 0x3c);
        load(0x322f2cu, c + 0x2c);
        sum(0x322f2fu, d + 0x2c);
        a = read(0x322f32u, sp + 0x18);
        pop(0x322f36u, 7); pop(0x322f37u, 6);
        sum(0x322f38u, 0x41f118u);
        const auto numerator = operand(0x322f3eu, 0x46a0d0u);
        s.fp.st(0) = divide(numerator, s.fp.st(0));
        load(0x322f44u, a + 12);
        sum(0x322f47u, 0x46a0d0u);
        fp_at(0x322f4du); s.fp.st(1) = mul(s.fp.st(1), s.fp.st(0)); s.fp.pop();
        product(0x322f4fu, sp + 0x18);
        product(0x322f53u, 0x46a16cu);
        publish(0x322f59u, a);
        at(0x322f5bu); s.set(0, manager, 2, 0);
        pop(0x322f5eu, 3);
        at(0x322f5fu); sp = bp;
        pop(0x322f61u, 5);
        finish(0x322f62u, 16);
    }
    void run() {
        begin();
        if (flags.zf || flags.sf != flags.of) {
            allocate_point();
            relative_velocity();
            material_and_point();
            if (accepted()) return complete();
        }
        at(0x322ef5u); s.set(0, flags.logic(0xffffu, 2), 2, 0);
        pop(0x322ef9u, 7); pop(0x322efau, 6); pop(0x322efbu, 3);
        at(0x322efcu); sp = bp;
        pop(0x322efeu, 5);
        finish(0x322effu, 16);
    }
};

template<class State, class Dispatch>
void create(State &s, Dispatch dispatch) {
    Creation<State, Dispatch>{{s}, dispatch}.run();
}
} // namespace halo2::native_contact_creation

#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include <cstdlib>

namespace halo2::native_contact_slots {
using namespace native_tu15_contact;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_CONTACT_SLOTS") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// TU1.5 contact manager, 325D90 / 325F20 / 325F80. A 32-byte point
// and a 28-byte property row are separate allocations. The byte index
// contains holes (FF), and releasing a row renumbers the surviving indices.
template<class State> struct Slots : Frame<State, 0x3b70u> {
    using Base = Frame<State, 0x3b70u>;
    using Base::s;
    using Base::gp;
    using Base::indirect;
    using Base::pc;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    Word &a = gp[0], &c = gp[1], &d = gp[2], &b = gp[3];
    Word &sp = gp[4], &bp = gp[5], &si = gp[6], &di = gp[7];

    // REP MOVSD executes the instruction callback on entry and again
    // after each completed word. Preserve DF, visible partial copies and
    // overlap even when the source and destination share a backing.
    void copy_row(Word site) {
        at(site);
        while (c) {
            const Word value = r(s.memory, si, 4);
            w(s.memory, s.observe, pc(site), di, 4, value);
            const Word delta = s.other_flags & 0x400 ? -4u : 4u;
            si += delta; di += delta; --c;
            at(site);
        }
    }
    void close_gap() {
        at(0x325de6); a = si;
        at(0x325de8); d = bp;
        at(0x325dea); a = flags.product(a, 28);
        at(0x325ded); d = flags.minus(d, si, 4);
        push(0x325def, di);
        do {
            c = read(0x325df0, b + 0x90);
            at(0x325df6); di = a + c;
            at(0x325df9); si = di + 28;
            at(0x325dfc); c = 7;
            at(0x325e01); a = flags.plus(a, 28, 4);
            at(0x325e04); d = flags.increment(d, 4, true);
            copy_row(0x325e05);
            at(0x325e07);
        } while (!flags.zf);
        si = read(0x325e09, sp + 0x24);
        at(0x325e0d); a = flags.logic(0, 4);
        pop(0x325e0f, 7);
    }
    void renumber() {
        a = read(0x325e29, b + 0x24);
        at(0x325e2c); a = flags.increment(a, 4, true);
        at(0x325e2d); if (flags.sf) return;
        at(0x325e2f);
        do {
            d = read(0x325e30, b + 0x20);
            s.set(1, read(0x325e33, d + a, 1), 1, 0);
            at(0x325e36); d = flags.plus(d, a, 4);
            at(0x325e38); flags.minus(c & 255u, 255, 1);
            at(0x325e3b);
            if (!flags.zf) {
                at(0x325e3d); c &= 255u;
                at(0x325e40); flags.minus(c, si, 4);
                at(0x325e42);
                if (!flags.zf && flags.sf == flags.of) {
                    at(0x325e44);
                    w(s.memory, s.observe, pc(0x325e44), d, 1, flags.increment(r(s.memory, d, 1), 1, true));
                }
            }
            at(0x325e46); a = flags.increment(a, 4, true);
            at(0x325e47);
        } while (!flags.sf);
    }
    template<class Dispatch> void erase(Dispatch &dispatch) {
        at(0x325d90); sp = flags.minus(sp, 16, 4);
        a = read(0x325d93, sp + 20, 2);
        push(0x325d98, b);
        at(0x325d99); b = c;
        c = read(0x325d9b, b + 32);
        at(0x325d9e); a = flags.plus(a, c, 4);
        push(0x325da0, bp);
        push(0x325da1, si);
        si = read(0x325da2, a, 1);
        store(0x325da5, a, 1, 255);
        bp = read(0x325da8, b + 0x94);
        at(0x325dae); a = flags.logic(0, 4);
        at(0x325db0); flags.minus(bp, 2, 4);
        store(0x325db3, sp + 32, 4, si);
        store(0x325db7, sp + 12, 4, a);
        store(0x325dbb, sp + 16, 4, a);
        store(0x325dbf, sp + 20, 4, a);
        store(0x325dc3, sp + 24, 4, a);
        at(0x325dc7);
        if (flags.zf) {
            store(0x325dc9, sp + 20, 4, 4);
            store(0x325dd1, sp + 16, 4, 32);
            store(0x325dd9, sp + 24, 4, 1);
        }
        at(0x325de1); bp = flags.increment(bp, 4, true);
        at(0x325de2); flags.minus(si, bp, 4);
        at(0x325de4); if (flags.sf != flags.of) close_gap();
        c = read(0x325e10, b + 0x90);
        at(0x325e16); d = si;
        at(0x325e18); d = flags.product(d, 28);
        store(0x325e1b, c + d + 24, 2, a & 0xffffu);
        store(0x325e20, b + 0x94, 4, bp);
        at(0x325e26);
        w(s.memory, s.observe, pc(0x325e26), b + 0x38, 4, flags.increment(r(s.memory, b + 0x38, 4), 4, true));
        renumber();
        a = read(0x325e49, sp + 16);
        c = read(0x325e4d, sp + 20);
        bp = read(0x325e51, sp + 24);
        at(0x325e55); a = flags.plus(a, 48, 4);
        at(0x325e58); c = flags.plus(c, 4, 4);
        store(0x325e5b, sp + 16, 4, a);
        store(0x325e5f, sp + 20, 4, c);
        c = read(0x325e63, b + 20);
        at(0x325e66); a = sp + 12;
        at(0x325e6a); bp = flags.increment(bp, 4, false);
        push(0x325e6b, a);
        store(0x325e6c, sp + 28, 4, bp);
        d = read(0x325e70, c);
        push(0x325e72, b);
        indirect(0x325e73, 0x325e76, d + 12, dispatch);
        a = read(0x325e76, b + 0x50);
        pop(0x325e79, 6);
        at(0x325e7a); a = flags.logic(a | 5u, 4);
        pop(0x325e7d, 5);
        store(0x325e7e, b + 0x50, 4, a);
        pop(0x325e81, 3);
        at(0x325e82); sp = flags.plus(sp, 16, 4);
        finish(0x325e85, 4);
    }

    template<class Grow> void index(Grow &grow) {
        push(0x325f20, si);
        at(0x325f21); si = c;
        d = read(0x325f23, si + 4);
        at(0x325f26); a = d - 1;
        at(0x325f29); flags.logic(a, 4);
        at(0x325f2b);
        if (flags.sf == flags.of) {
            c = read(0x325f2d, si);
            at(0x325f2f);
            do {
                flags.minus(read(0x325f30, c + a, 1), 255, 1);
                at(0x325f34);
                if (flags.zf) {
                    s.set(2, read(0x325f6c, sp + 8, 1), 1, 0);
                    pop(0x325f70, 6);
                    store(0x325f71, c + a, 1, d & 255u);
                    finish(0x325f74, 4);
                    return;
                }
                at(0x325f36); a = flags.increment(a, 4, true);
                at(0x325f37);
            } while (!flags.sf);
        }
        a = read(0x325f39, si + 8);
        at(0x325f3c); a = flags.logic(a & 0x7fffffffu, 4);
        at(0x325f41); flags.minus(d, a, 4);
        at(0x325f43);
        if (flags.zf) {
            push(0x325f45, 1);
            push(0x325f47, si);
            push(0x325f48, 0x325f4d); grow(s);
            at(0x325f4d); sp = flags.plus(sp, 8, 4);
        }
        d = read(0x325f50, si + 4);
        c = read(0x325f53, si);
        s.set(0, read(0x325f55, sp + 8, 1), 1, 0);
        store(0x325f59, c + d, 1, a & 255u);
        a = read(0x325f5c, si + 4);
        at(0x325f5f); a = flags.increment(a, 4, false);
        store(0x325f60, si + 4, 4, a);
        at(0x325f63); si = a;
        at(0x325f65); a = si - 1;
        pop(0x325f68, 6);
        finish(0x325f69, 4);
    }
    // Make room for a property at the contact index, moving rows from
    // the end first. EDX is the point count saved before either growth.
    void open_gap() {
        at(0x326074); a = si;
        at(0x326076); a = flags.product(a, 28);
        at(0x326079); c = di + 28;
        at(0x32607c); di = flags.minus(di, c, 4);
        at(0x32607e); a = flags.plus(a, c, 4);
        at(0x326080); si = flags.increment(si, 4, false);
        store(0x326081, sp + 24, 4, di);
        store(0x326085, sp + 16, 4, si);
        at(0x326089);
        for (;;) {
            at(0x326090); si = di + a;
            at(0x326093); di = a;
            at(0x326095); c = 7;
            copy_row(0x32609a);
            c = read(0x32609c, sp + 16);
            at(0x3260a0); a = flags.minus(a, 28, 4);
            at(0x3260a3); c = flags.increment(c, 4, true);
            store(0x3260a4, sp + 16, 4, c);
            at(0x3260a8); if (flags.zf) break;
            di = read(0x32608b, sp + 24);
            at(0x32608f);
        }
        c = read(0x3260aa, sp + 20);
        a = read(0x3260ae, sp + 28);
    }
    template<class Dispatch, class Grow, class Publish>
    void insert(Dispatch &dispatch, Grow &grow, Publish &publish) {
        at(0x325f80); sp = flags.minus(sp, 36, 4);
        push(0x325f83, b);
        push(0x325f84, bp);
        at(0x325f85); b = c;
        a = read(0x325f87, b + 0x94);
        push(0x325f8d, si);
        push(0x325f8e, di);
        at(0x325f8f); di = 3 * a;
        at(0x325f92); di = flags.shift(di, 4, 4);
        at(0x325f95); di = flags.plus(di, 0xb0, 4);
        at(0x325f9b); d = flags.logic(0, 4);
        at(0x325f9d); c = flags.logic(0, 4);
        at(0x325f9f); si = flags.logic(0, 4);
        at(0x325fa1); flags.minus(a, 1, 4);
        store(0x325fa4, sp + 36, 4, di);
        at(0x325fa8);
        if (flags.zf) {
            at(0x325faa); c = 4;
            at(0x325faf); d = 32;
            at(0x325fb4); si = a;
        }
        at(0x325fb6); d = flags.plus(d, 48, 4);
        at(0x325fb9); c = flags.plus(c, 4, 4);
        store(0x325fbc, sp + 40, 4, d);
        store(0x325fc0, sp + 44, 4, c);
        c = read(0x325fc4, b + 20);
        at(0x325fc7); d = sp + 36;
        at(0x325fcb); si = flags.increment(si, 4, false);
        push(0x325fcc, d);
        store(0x325fcd, sp + 52, 4, si);
        a = read(0x325fd1, c);
        push(0x325fd3, b);
        indirect(0x325fd4, 0x325fd7, a + 8, dispatch);
        at(0x325fd7);
        w(s.memory, s.observe, pc(0x325fd7), b + 0x50, 4, flags.logic(r(s.memory, b + 0x50, 4) | 6u, 4));
        si = read(0x325fdb, b + 0x38);
        a = read(0x325fde, b + 0x3c);
        d = read(0x325fe1, b + 0x38);
        at(0x325fe4); di = b + 0x34;
        at(0x325fe7); bp = si + 1;
        at(0x325fea); a = flags.logic(a & 0x7fffffffu, 4);
        at(0x325fef); flags.minus(a, bp, 4);
        store(0x325ff1, sp + 16, 4, d);
        at(0x325ff5);
        if (flags.sf != flags.of) {
            at(0x325ff7); a = flags.plus(a, a, 4);
            at(0x325ff9); flags.minus(bp, a, 4);
            at(0x325ffb);
            if (flags.sf == flags.of) { at(0x325ffd); a = bp; }
            push(0x325fff, 32);
            push(0x326001, a);
            push(0x326002, di);
            push(0x326003, 0x326008); grow(s);
            d = read(0x326008, sp + 28);
            at(0x32600c); sp = flags.plus(sp, 12, 4);
        }
        store(0x32600f, di + 4, 4, bp);
        bp = read(0x326012, di);
        a = read(0x326014, b + 0x94);
        at(0x32601a); si = flags.shift(si, 5, 4);
        at(0x32601d); si = flags.plus(si, bp, 4);
        at(0x32601f); bp = b + 0x90;
        at(0x326025); c = a + 1;
        at(0x326028); a = flags.minus(a, d, 4);
        store(0x32602a, sp + 24, 4, a);
        a = read(0x32602e, bp + 8);
        at(0x326031); a = flags.logic(a & 0x7fffffffu, 4);
        at(0x326036); flags.minus(a, c, 4);
        store(0x326038, sp + 32, 4, si);
        store(0x32603c, sp + 20, 4, c);
        at(0x326040);
        if (flags.sf != flags.of) {
            at(0x326042); a = flags.plus(a, a, 4);
            at(0x326044); flags.minus(c, a, 4);
            at(0x326046);
            if (flags.sf == flags.of) { at(0x326048); a = c; }
            push(0x32604a, 28);
            push(0x32604c, a);
            push(0x32604d, bp);
            push(0x32604e, 0x326053); grow(s);
            d = read(0x326053, sp + 28);
            c = read(0x326057, sp + 32);
            at(0x32605b); sp = flags.plus(sp, 12, 4);
        }
        si = read(0x32605e, bp);
        at(0x326061); a = d;
        at(0x326063); a = flags.product(a, 28);
        at(0x326066); di = si + a;
        si = read(0x326069, sp + 24);
        at(0x32606d); si = flags.increment(si, 4, true);
        store(0x32606e, sp + 28, 4, a);
        at(0x326072);
        if (!flags.sf) open_gap();
        store(0x3260b2, bp + 4, 4, c);
        bp = read(0x3260b5, bp);
        at(0x3260b8); bp = flags.plus(bp, a, 4);
        at(0x3260ba); a = flags.logic(0, 4);
        at(0x3260bc); flags.minus(d, a, 4);
        store(0x3260be, bp, 4, a);
        store(0x3260c1, bp + 4, 4, a);
        store(0x3260c4, bp + 24, 2, a & 0xffffu);
        at(0x3260c8);
        if (!flags.zf && flags.sf == flags.of) {
            flags.minus(read(0x3260ca, bp - 4, 2), a & 0xffffu, 2);
            at(0x3260ce);
            if (flags.zf) store(0x3260d0, bp + 24, 2, 1);
        }
        a = read(0x3260d6, sp + 56);
        c = read(0x3260da, sp + 32);
        store(0x3260de, a, 4, c);
        a = read(0x3260e0, sp + 60);
        push(0x3260e4, d);
        at(0x3260e5); c = b + 32;
        store(0x3260e8, a, 4, bp);
        push(0x3260ea, 0x3260ef); publish(s);
        pop(0x3260ef, 7);
        pop(0x3260f0, 6);
        pop(0x3260f1, 5);
        pop(0x3260f2, 3);
        at(0x3260f3); sp = flags.plus(sp, 36, 4);
        finish(0x3260f6, 8);
    }
};
} // namespace halo2::native_contact_slots

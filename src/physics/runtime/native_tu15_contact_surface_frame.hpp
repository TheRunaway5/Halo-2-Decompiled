#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include <cstdlib>

namespace halo2::native_contact_surface {
using namespace native_tu15_contact;

inline bool admitted(SourcePhysicsContactImage image) {
    static const bool reference = std::getenv("HALO2_REFERENCE_CONTACT_SURFACE") != nullptr;
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

// TU1.5 185A00. Shape material, explicit surface and object-derived material
// take different output paths. Preserve fault order even when arguments alias.
template<class State> struct Surface : Frame<State, 0x1400u> {
    using Base = Frame<State, 0x1400u>;
    using Base::s;
    using Base::gp;
    using Base::indirect;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    Word &a = gp[0], &c = gp[1], &d = gp[2], &b = gp[3];
    Word &sp = gp[4], &bp = gp[5], &si = gp[6], &di = gp[7];
    decltype(WorldState::xmm) &x = s.xmm;

    template<class Lookup> void material(Lookup &lookup) {
        at(0x185a25); a = sp + 0x14;
        at(0x185a29); d = si;
        push(0x185a2b, 0x185a30); lookup(s);
        s.set(0, read(0x185a30, a, 2), 2, 0);
        at(0x185a33); di = flags.logic(0, 4);
        at(0x185a35); flags.minus(a & 0xffffu, 0xffffu, 2);
        at(0x185a39);
        if (!flags.zf) {
            at(0x185a3b); flags.logic(a & 0xffffu, 2);
            at(0x185a3e);
            if (flags.sf == flags.of) {
                c = read(0x185a40, 0x4ecc1c);
                d = read(0x185a46, c + 0x150);
                at(0x185a4c); a &= 0xffffu; // The signed AX test excluded negative indices.
                at(0x185a4f); flags.minus(a, d, 4);
                at(0x185a51);
                if (flags.sf != flags.of) {
                    d = read(0x185a53, c + 0x154);
                    at(0x185a59); a = flags.product(a, 0xb4);
                    at(0x185a5f); a = flags.plus(a, d, 4);
                    at(0x185a61); di = a;
                }
            }
        }
        // The second lookup supplies the returned index, even on a miss.
        at(0x185a63); a = sp + 0x0e;
        at(0x185a67); d = si;
        push(0x185a69, 0x185a6e); lookup(s);
        s.set(0, read(0x185a6e, a, 2), 2, 0);
        c = read(0x185a71, sp + 0x18);
        store(0x185a75, c, 2, a & 0xffffu);
        d = read(0x185a78, di + 0x1c);
        store(0x185a7b, bp, 4, d);
        a = read(0x185a7e, di + 0x20);
        pop(0x185a81, 7);
        pop(0x185a82, 6);
        store(0x185a83, b, 4, a);
        pop(0x185a85, 5);
        pop(0x185a86, 1);
        finish(0x185a87, 8);
    }

    bool explicit_surface() {
        a = read(0x185a8a, si + 8);
        at(0x185a8d); flags.logic(a, 4);
        at(0x185a8f); if (flags.zf) return false;
        at(0x185a91); flags.minus(a, 1, 4);
        at(0x185a94);
        if (flags.sf != flags.of) {
            at(0x185a96); c = 1;
            at(0x185a9b);
        } else {
            at(0x185a9d); flags.minus(a, 16, 4);
            at(0x185aa0); c = 16;
            at(0x185aa5);
            if (flags.zf || flags.sf != flags.of) {
                at(0x185aa7); c = a;
            }
        }
        at(0x185aa9); flags.minus(c, a, 4);
        at(0x185aab); if (flags.zf) return false;
        s.set(1, read(0x185aad, a + 6, 2), 2, 0);
        d = read(0x185ab1, sp + 0x18);
        store(0x185ab5, d, 2, c & 0xffffu);
        c = read(0x185ab8, a + 12);
        store(0x185abb, bp, 4, c);
        d = read(0x185abe, a + 16);
        pop(0x185ac1, 7);
        pop(0x185ac2, 6);
        store(0x185ac3, b, 4, d);
        pop(0x185ac5, 5);
        pop(0x185ac6, 1);
        finish(0x185ac7, 8);
        return true;
    }

    template<Word Offset, Word Field> void object_surface() {
        a = read(0x185b18 + Offset, a + 8);
        c = read(0x185b1b + Offset, a);
        s.set(0, read(0x185b1d + Offset, a + 0x10a, 1), 1, 0);
        d = read(0x185b23 + Offset, 0x4f0414);
        at(0x185b29 + Offset); c = flags.logic(c & 0xffffu, 4);
        at(0x185b2f + Offset); c = flags.shift(c, 4, 4);
        c = read(0x185b32 + Offset, c + d + 8);
        d = read(0x185b36 + Offset, di + 0x4c);
        at(0x185b39 + Offset); s.set(0, flags.right(a & 0xffu, 2, 1, false), 1, 0);
        at(0x185b3c + Offset); s.set(0, flags.logic(a & 1u, 1), 1, 0);
        store(0x185b3e + Offset, sp + 0x14, 1, a & 0xffu);
        store(0x185b42 + Offset, bp, 4, d);
        a = read(0x185b45 + Offset, di + 0x50);
        store(0x185b48 + Offset, b, 4, a);
        at(0x185b4a + Offset); a = c + Field + 2;
        at(0x185b50 + Offset);
        if (flags.zf) {
            at(0x185b52 + Offset); a = c + Field;
        }
        s.set(1, read(0x185b58 + Offset, a, 2), 2, 0);
        d = read(0x185b5b + Offset, sp + 0x18);
        pop(0x185b5f + Offset, 7);
        pop(0x185b60 + Offset, 6);
        store(0x185b61 + Offset, d, 2, c & 0xffffu);
        pop(0x185b64 + Offset, 5);
        pop(0x185b65 + Offset, 1);
        finish(0x185b66 + Offset, 8);
    }

    template<class Dispatch, class Lookup, class Owner>
    void resolve(Dispatch &dispatch, Lookup &lookup, Owner &owner) {
        push(0x185a00, c);
        push(0x185a01, bp);
        bp = read(0x185a02, sp + 12);
        push(0x185a06, si);
        push(0x185a07, di);
        at(0x185a08); si = c;
        at(0x185a0a); di = a;
        a = read(0x185a0c, si);
        indirect(0x185a0e, 0x185a11, a + 0x14, dispatch);
        at(0x185a11); flags.minus(a, 0x17, 4);
        at(0x185a14);
        if (flags.zf) si = read(0x185a16, si + 0x30);
        d = read(0x185a19, si);
        at(0x185a1b); c = si;
        indirect(0x185a1d, 0x185a20, d + 0x14, dispatch);
        at(0x185a20); flags.minus(a, 0x18, 4);
        at(0x185a23); if (flags.zf) return material(lookup);
        if (explicit_surface()) return;
        at(0x185aca); flags.logic(di, 4);
        at(0x185acc);
        if (!flags.zf) {
            at(0x185ad2); c = di;
            push(0x185ad4, 0x185ad9); owner(s);
            at(0x185ad9); flags.minus(a, ~0u, 4);
            at(0x185adc);
            if (flags.zf) {
                s.set(2, read(0x185bce, 0x55d728, 2), 2, 0);
                a = read(0x185bd5, sp + 0x18);
                store(0x185bd9, a, 2, d & 0xffffu);
                return defaults();
            }
            d = read(0x185ae2, 0x52be5c);
            c = read(0x185ae8, d + 0x44);
            at(0x185aeb); a = flags.logic(a & 0xffffu, 4);
            at(0x185af0); a *= 5;
            at(0x185af3); a = flags.shift(a, 5, 4);
            at(0x185af6); a = flags.plus(a, c, 4);
            a = read(0x185af8, a + 8);
            c = read(0x185afb, 0x4ecbd0);
            d = read(0x185b01, c + 0x44);
            at(0x185b04); a = flags.logic(a & 0xffffu, 4);
            at(0x185b09); a *= 3;
            c = read(0x185b0c, d + a * 4 + 3, 1);
            at(0x185b11); flags.logic(c, 4);
            at(0x185b13); a = d + a * 4;
            at(0x185b16); if (flags.zf) return object_surface<0, 0x280>();
            at(0x185b69); flags.minus(c, 12, 4);
            at(0x185b6c); if (flags.zf) return object_surface<0x56, 0xf0>();
        }
        s.set(0, read(0x185bbf, 0x55d728, 2), 2, 0);
        c = read(0x185bc5, sp + 0x18);
        store(0x185bc9, c, 2, a & 0xffffu);
        at(0x185bcc);
        defaults();
    }

    void defaults() {
        x[0] = _mm_set_ss(f(read(0x185bdc, 0x46a0d0)));
        pop(0x185be4, 7);
        store(0x185be5, bp, 4, u(_mm_cvtss_f32(x[0])));
        at(0x185bea); x[0] = _mm_xor_ps(x[0], x[0]);
        pop(0x185bed, 6);
        store(0x185bee, b, 4, u(_mm_cvtss_f32(x[0])));
        pop(0x185bf2, 5);
        pop(0x185bf3, 1);
        finish(0x185bf4, 8);
    }
};

// TU1.5 282080. Resolve both parent chains before the eligibility tests.
// Shape type calls are observable and must be repeated after selection.
template<class State> struct DispatchContact : Frame<State, 0x3a70u> {
    using Base = Frame<State, 0x3a70u>;
    using Base::s;
    using Base::gp;
    using Base::indirect;
    using Base::at;
    using Base::push;
    using Base::pop;
    using Base::read;
    using Base::store;
    using Base::finish;
    using Base::flags;
    Word &a = gp[0], &c = gp[1], &d = gp[2], &b = gp[3];
    Word &sp = gp[4], &bp = gp[5], &si = gp[6], &di = gp[7];
    decltype(WorldState::xmm) &x = s.xmm;

    void parents() {
        d = read(0x282086, bp + 8);
        at(0x282089); c = d;
        a = read(0x28208b, c + 12);
        at(0x28208e); flags.logic(a, 4);
        push(0x282090, si);
        push(0x282091, di);
        at(0x282092);
        while (!flags.zf) {
            at(0x282094); c = a;
            a = read(0x282096, c + 12);
            at(0x282099); flags.logic(a, 4);
            at(0x28209b);
        }
        a = read(0x28209d, c + 0x18);
        at(0x2820a0); si = 1;
        at(0x2820a5); flags.minus(a, si, 4);
        at(0x2820a7);
        if (flags.zf) {
            b = read(0x2820a9, c + 0x20);
            at(0x2820ac);
        } else {
            at(0x2820ae); b = flags.logic(0, 4);
        }
        c = read(0x2820b0, bp + 12);
        a = read(0x2820b3, c + 12);
        at(0x2820b6); flags.logic(a, 4);
        at(0x2820b8);
        if (!flags.zf) {
            at(0x2820ba);
            do {
                at(0x2820c0); c = a;
                a = read(0x2820c2, c + 12);
                at(0x2820c5); flags.logic(a, 4);
                at(0x2820c7);
            } while (!flags.zf);
        }
        flags.minus(read(0x2820c9, c + 0x18), si, 4);
        at(0x2820cc);
        if (flags.zf) {
            di = read(0x2820ce, c + 0x20);
            at(0x2820d1);
        } else {
            at(0x2820d3); di = flags.logic(0, 4);
        }
    }

    template<class Dispatch, class Owner>
    bool eligible(Dispatch &dispatch, Owner &owner) {
        at(0x2820d5); flags.logic(b, 4);
        at(0x2820d7); if (flags.zf) return false;
        at(0x2820dd); flags.logic(di, 4);
        at(0x2820df); if (flags.zf) return false;
        flags.minus(read(0x2820e5, b + 0x48, 1), 1, 1);
        at(0x2820e9); if (!flags.zf) return false;
        flags.minus(read(0x2820ef, di + 0x48, 1), 1, 1);
        at(0x2820f3); if (!flags.zf) return false;
        c = read(0x2820f9, d);
        a = read(0x2820fb, c);
        indirect(0x2820fd, 0x282100, a + 0x14, dispatch);
        at(0x282100); flags.minus(a, 0x18, 4);
        at(0x282103);
        if (!flags.zf) {
            c = read(0x282105, bp + 12);
            c = read(0x282108, c);
            d = read(0x28210a, c);
            indirect(0x28210c, 0x28210f, d + 0x14, dispatch);
            at(0x28210f); flags.minus(a, 0x18, 4);
            at(0x282112); if (!flags.zf) return false;
        }
        a = read(0x282118, bp + 8);
        c = read(0x28211b, a);
        d = read(0x28211d, c);
        indirect(0x28211f, 0x282122, d + 0x14, dispatch);
        at(0x282122); flags.minus(a, 0x18, 4);
        at(0x282125); s.set(0, !flags.zf, 1, 0);
        at(0x282128); flags.logic(a & 0xffu, 1);
        at(0x28212a);
        if (!flags.zf) {
            c = read(0x28212c, bp + 12);
            si = read(0x28212f, c);
            at(0x282131);
        } else {
            d = read(0x282133, bp + 8);
            si = read(0x282136, d);
        }
        at(0x282138); flags.logic(a & 0xffu, 1);
        at(0x28213a); c = b;
        at(0x28213c); if (flags.zf) c = di;
        push(0x28213f, 0x282144); owner(s);
        c = read(0x282144, 0x52be5c);
        d = read(0x28214a, c + 0x44);
        at(0x28214d); a = flags.logic(a & 0xffffu, 4);
        at(0x282152); a *= 5;
        at(0x282155); a = flags.shift(a, 5, 4);
        a = read(0x282158, a + d + 4);
        at(0x28215c); a = flags.right(a, 18, 4, false);
        at(0x28215f); flags.logic(a & 1u, 1);
        at(0x282161); if (!flags.zf) return false;
        flags.logic(read(0x282163, si + 0x1a, 1) & 0x20, 1);
        at(0x282167); if (flags.zf) return false;
        s.set(0, read(0x282169, si + 0x1b, 1), 1, 0);
        at(0x28216c); flags.logic(a & 0xffu, 1);
        at(0x28216e); return !flags.zf;
    }

    template<class Dispatch, class Owner, class Notify>
    void process(Dispatch &dispatch, Owner &owner, Notify &notify) {
        push(0x282080, b);
        push(0x282081, bp);
        bp = read(0x282082, sp + 12);
        parents();
        if (eligible(dispatch, owner)) {
            flags.logic(read(0x282170, 0x56e6d0, 1) & 1u, 1);
            at(0x282177);
            if (flags.zf) {
                a = read(0x282179, 0x56e6d0);
                at(0x28217e); x[0] = _mm_xor_ps(x[0], x[0]);
                at(0x282181); a = flags.logic(a | 1u, 4);
                store(0x282184, 0x56e6d0, 4, a);
                for (Word i = 0; i != 4; ++i)
                    store(0x282189 + 8 * i, 0x56e6c0 + 4 * i, 4, u(_mm_cvtss_f32(x[0])));
            }
            c = read(0x2821a9, bp + 16);
            d = read(0x2821ac, bp + 4);
            push(0x2821af, 0x56e6c0);
            push(0x2821b4, c);
            push(0x2821b5, d);
            push(0x2821b6, 0x2821bb); notify(s);
            at(0x2821bb); sp = flags.plus(sp, 12, 4);
        }
        pop(0x2821be, 7);
        pop(0x2821bf, 6);
        pop(0x2821c0, 5);
        pop(0x2821c1, 3);
        finish(0x2821c2, 4);
    }
};
} // namespace halo2::native_contact_surface

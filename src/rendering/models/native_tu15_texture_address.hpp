#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"

namespace halo2::native_model_bitmap {

// TU1.5 407CA0. The eight arguments are the texture, face, level, and
// pointers for the base address, row pitch, slice size and two layout words.
// The original reuses the first two argument slots for the running base
// and remaining levels. Keep their writes and subsequent reads observable.
template<class State> struct TextureAddress : Frame<State,0> {
    using Base=Frame<State,0>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;

    bool above() const { return !flags.cf && !flags.zf; }
    bool greater() const { return !flags.zf && flags.sf==flags.of; }

    void decrement(Word site,Word offset) {
        // A single DEC publishes its PC once, including on a denied write.
        const Word value=flags.increment(read(site,gp[esp]+offset),4,true);
        w(s.memory,s.observe,site,gp[esp]+offset,4,value);
    }

    // With an explicit size, the pitch is stored in 64-byte units and
    // both pitch and height are one less than their decoded values.
    void linear() {
        gp[edi]=read(0x407e8f,gp[esp]+0x44);
        register_block(s,[&](auto step) {
            step(0x407e93); gp[eax]=gp[ecx];
            step(0x407e95); gp[eax]=flags.right(gp[eax],24,4,false);
            step(0x407e98); gp[ecx]=flags.right(gp[ecx],12,4,false);
            step(0x407e9b); gp[eax]=flags.increment(gp[eax],4,false);
            step(0x407e9c); gp[ecx]=flags.logic(gp[ecx]&0xfff,4);
            step(0x407ea2); gp[eax]=flags.shift(gp[eax],6,4);
            step(0x407ea5); gp[ecx]=flags.increment(gp[ecx],4,false);
            step(0x407ea6); gp[ecx]=flags.product(gp[ecx],gp[eax]);
            step(0x407ea9); gp[edx]=gp[ecx];
        });
        gp[ecx]=read(0x407eab,gp[ebp]+12);
        store(0x407eae,gp[edi],4,gp[ecx]);
        gp[ecx]=read(0x407eb0,gp[ebp]+16);
        gp[edi]=read(0x407eb3,gp[esp]+0x48);
        store(0x407eb7,gp[edi],4,gp[ecx]);
    }

    // Width, height and depth are base-two exponents. The three block
    // formats (12, 14, 15) clamp the first two to at least two for sizing.
    void dimensions() {
        gp[eax]=read(0x407cd4,gp[ebp]+12);
        gp[esi]=read(0x407cd7,gp[ebp]+13,1);
        register_block(s,[&](auto step) {
            step(0x407cdb); gp[edx]=gp[eax];
            step(0x407cdd); gp[edi]=gp[eax];
            step(0x407cdf); gp[edx]=flags.right(gp[edx],20,4,false);
            step(0x407ce2); gp[edi]=flags.right(gp[edi],24,4,false);
            step(0x407ce5); gp[edx]=flags.logic(gp[edx]&15,4);
            step(0x407ce8); gp[edi]=flags.logic(gp[edi]&15,4);
            step(0x407ceb); gp[eax]=flags.right(gp[eax],28,4,false);
            step(0x407cee); s.set(ecx,flags.logic(0,1),1);
            step(0x407cf0); flags.minus(gp[esi],12,4);
            step(0x407cf3);
            bool block=flags.zf;
            if (!block) {
                step(0x407cf5); flags.minus(gp[esi],13,4);
                step(0x407cf8);
                if (greater()) {
                    step(0x407cfa); flags.minus(gp[esi],15,4);
                    step(0x407cfd); block=!greater();
                }
            }
            if (block) { step(0x407cff); s.set(ecx,1,1); }
            step(0x407d01); s.set(ecx,flags.minus(0,gp[ecx]&255,1),1);
        });
        push(0x407d03,gp[ebx]);
        at(0x407d04); gp[ecx]=flags.borrow(gp[ecx],gp[ecx],4);
        at(0x407d06); gp[ecx]=flags.logic(gp[ecx]&2,4);
        at(0x407d09); gp[ebx]=gp[ecx];
        gp[ecx]=read(0x407d0b,gp[esp]+0x34);
        at(0x407d0f); flags.logic(gp[ecx],4);
        store(0x407d11,gp[esp]+0x28,4,gp[ebx]);
    }

    // The face stride sums the 2D footprint of each stored mip. ECX
    // carries the next height through the back edge. Depth is decremented
    // in its spill slot even though this sum only uses width and height.
    void face_chain() {
        store(0x407d3b,gp[esp]+0x24,4,gp[ecx]);
        at(0x407d3f); gp[ecx]=gp[edi];
        do {
            at(0x407d41); flags.minus(gp[esi],gp[ebx],4);
            store(0x407d43,gp[esp]+0x20,4,gp[esi]);
            at(0x407d47);
            if (!above()) store(0x407d49,gp[esp]+0x20,4,gp[ebx]);
            at(0x407d4d); flags.minus(gp[ecx],gp[ebx],4);
            at(0x407d4f);
            if (!above()) { at(0x407d51); gp[ecx]=gp[ebx]; }
            gp[ebx]=read(0x407d53,gp[esp]+0x20);
            at(0x407d57); gp[ecx]=flags.plus(gp[ecx],gp[ebx],4);
            at(0x407d59); gp[ebx]=1;
            at(0x407d5e); gp[ebx]=flags.shift(gp[ebx],gp[ecx]&255,4);
            gp[ecx]=read(0x407d60,gp[esp]+0x1c);
            gp[ebx]=flags.product(gp[ebx],read(0x407d64,gp[esp]+0x10));
            at(0x407d69); gp[ebx]=flags.right(gp[ebx],3,4,false);
            at(0x407d6c); gp[ecx]=flags.plus(gp[ecx],gp[ebx],4);
            at(0x407d6e); flags.logic(gp[esi],4);
            store(0x407d70,gp[esp]+0x1c,4,gp[ecx]);
            at(0x407d74);
            if (above()) { at(0x407d76); gp[esi]=flags.increment(gp[esi],4,true); }
            gp[ecx]=read(0x407d77,gp[esp]+0x14);
            at(0x407d7b); flags.logic(gp[ecx],4);
            at(0x407d7d);
            if (above()) {
                at(0x407d7f); gp[ecx]=flags.increment(gp[ecx],4,true);
                store(0x407d80,gp[esp]+0x14,4,gp[ecx]);
            }
            gp[ebx]=read(0x407d84,gp[esp]+0x18);
            at(0x407d88); flags.logic(gp[ebx],4);
            at(0x407d8a);
            if (above()) {
                at(0x407d8c); gp[ebx]=flags.increment(gp[ebx],4,true);
                store(0x407d8d,gp[esp]+0x18,4,gp[ebx]);
            }
            decrement(0x407d91,0x24);
            gp[ebx]=read(0x407d95,gp[esp]+0x28);
            at(0x407d99);
        } while (!flags.zf);
    }

    void skip_faces() {
        at(0x407d1b); gp[ecx]=flags.logic(0,4);
        s.set(ecx,read(0x407d1d,gp[ebp]+14,1),1);
        at(0x407d20); gp[esi]=gp[edx];
        store(0x407d22,gp[esp]+0x14,4,gp[edi]);
        store(0x407d26,gp[esp]+0x18,4,gp[eax]);
        store(0x407d2a,gp[esp]+0x1c,4,0);
        at(0x407d32); gp[ecx]=flags.logic(gp[ecx]&15,4);
        store(0x407d35,gp[esp]+0x24,4,gp[ecx]);
        at(0x407d39);
        if (!flags.zf) face_chain();
        gp[ecx]=read(0x407d9b,gp[esp]+0x1c);
        gp[esi]=read(0x407d9f,gp[esp]+0x30);
        at(0x407da3); gp[ecx]=flags.plus(gp[ecx],127,4);
        at(0x407da6); gp[ecx]=flags.logic(gp[ecx]&0xffffff80u,4);
        gp[ecx]=flags.product(gp[ecx],read(0x407da9,gp[esp]+0x34));
        at(0x407dae); gp[esi]=flags.plus(gp[esi],gp[ecx],4);
        store(0x407db0,gp[esp]+0x30,4,gp[esi]);
    }

    // A level offset includes every slice. Saturate each exponent at
    // zero, while clamping only the physical block footprint for sizing.
    void skip_levels() {
        store(0x407dbc,gp[esp]+0x34,4,gp[ecx]);
        do {
            register_block(s,[&](auto step) {
                step(0x407dc0); flags.minus(gp[edx],gp[ebx],4);
                step(0x407dc2); gp[esi]=gp[edx];
                step(0x407dc4);
                if (!above()) { step(0x407dc6); gp[esi]=gp[ebx]; }
                step(0x407dc8); flags.minus(gp[edi],gp[ebx],4);
                step(0x407dca); gp[ecx]=gp[edi];
                step(0x407dcc);
                if (!above()) { step(0x407dce); gp[ecx]=gp[ebx]; }
                step(0x407dd0); gp[ecx]=flags.plus(gp[ecx],gp[esi],4);
                step(0x407dd2); gp[ecx]=flags.plus(gp[ecx],gp[eax],4);
                step(0x407dd4); gp[esi]=1;
                step(0x407dd9); gp[esi]=flags.shift(gp[esi],gp[ecx]&255,4);
            });
            gp[ecx]=read(0x407ddb,gp[esp]+0x30);
            gp[esi]=flags.product(gp[esi],read(0x407ddf,gp[esp]+0x10));
            at(0x407de4); gp[esi]=flags.right(gp[esi],3,4,false);
            at(0x407de7); gp[ecx]=flags.plus(gp[ecx],gp[esi],4);
            at(0x407de9); flags.logic(gp[edx],4);
            store(0x407deb,gp[esp]+0x30,4,gp[ecx]);
            register_block(s,[&](auto step) {
                step(0x407def);
                if (above()) { step(0x407df1); gp[edx]=flags.increment(gp[edx],4,true); }
                step(0x407df2); flags.logic(gp[edi],4);
                step(0x407df4);
                if (above()) { step(0x407df6); gp[edi]=flags.increment(gp[edi],4,true); }
                step(0x407df7); flags.logic(gp[eax],4);
                step(0x407df9);
                if (above()) { step(0x407dfb); gp[eax]=flags.increment(gp[eax],4,true); }
            });
            decrement(0x407dfc,0x34);
            at(0x407e00);
        } while (!flags.zf);
    }

    // Pack the reduced logical exponents before clamping the dimensions
    // used for the row pitch and slice size.
    void level_layout() {
        gp[ecx]=read(0x407e02,gp[ebp]+12);
        register_block(s,[&](auto step) {
            step(0x407e05); gp[eax]=flags.shift(gp[eax],4,4);
            step(0x407e08); gp[eax]=flags.logic(gp[eax]|gp[edi],4);
            step(0x407e0a); gp[eax]=flags.shift(gp[eax],4,4);
            step(0x407e0d); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
            step(0x407e0f); gp[eax]=flags.shift(gp[eax],20,4);
            step(0x407e12); gp[ecx]=flags.logic(gp[ecx]&0xfffff,4);
            step(0x407e18); gp[eax]=flags.logic(gp[eax]|gp[ecx],4);
            step(0x407e1a); flags.minus(gp[edx],gp[ebx],4);
            step(0x407e1c); gp[esi]=gp[eax];
            step(0x407e1e);
            if (!above()) { step(0x407e20); gp[edx]=gp[ebx]; }
            step(0x407e22); flags.minus(gp[edi],gp[ebx],4);
            step(0x407e24);
            if (!above()) { step(0x407e26); gp[edi]=gp[ebx]; }
        });
    }

    void width(Word site) {
        at(site); gp[eax]=1;
        at(site+5); gp[ecx]=gp[edx];
        at(site+7); gp[eax]=flags.shift(gp[eax],gp[ecx]&255,4);
    }

    void row_pitch() {
        gp[eax]=read(0x407e28,gp[ebp]+13,1);
        at(0x407e2c); flags.minus(gp[eax],12,4);
        pop(0x407e2f,ebx);
        at(0x407e30);
        if (flags.zf) {
            width(0x407e5d);
            at(0x407e66); gp[eax]=flags.shift(gp[eax],1,4);
            return;
        }
        at(0x407e32); flags.minus(gp[eax],13,4);
        at(0x407e35);
        if (greater()) {
            at(0x407e37); flags.minus(gp[eax],15,4);
            at(0x407e3a);
            if (!greater()) {
                width(0x407e3c);
                at(0x407e45); gp[eax]=flags.shift(gp[eax],2,4);
                at(0x407e48);
                return;
            }
        }
        width(0x407e4a);
        gp[eax]=flags.product(gp[eax],read(0x407e53,gp[esp]+12));
        at(0x407e58); gp[eax]=flags.right(gp[eax],3,4,false);
        at(0x407e5b);
    }

    void mipmapped() {
        dimensions();
        at(0x407d15);
        if (!flags.zf) skip_faces();
        gp[ecx]=read(0x407db4,gp[esp]+0x38);
        at(0x407db8); flags.logic(gp[ecx],4);
        at(0x407dba);
        if (!flags.zf) skip_levels();
        level_layout();
        row_pitch();
        at(0x407e68); gp[ecx]=gp[edi]+gp[edx];
        at(0x407e6b); gp[edx]=1;
        at(0x407e70); gp[edx]=flags.shift(gp[edx],gp[ecx]&255,4);
        gp[ecx]=read(0x407e72,gp[esp]+0x44);
        store(0x407e76,gp[ecx],4,gp[esi]);
        gp[esi]=read(0x407e78,gp[esp]+0x48);
        gp[edx]=flags.product(gp[edx],read(0x407e7c,gp[esp]+12));
        gp[ecx]=read(0x407e81,gp[ebp]+16);
        store(0x407e84,gp[esi],4,gp[ecx]);
        gp[esi]=read(0x407e86,gp[esp]+0x2c);
        at(0x407e8a); gp[edx]=flags.right(gp[edx],3,4,false);
        at(0x407e8d);
    }

    void address() {
        at(0x407ca0); gp[esp]=flags.minus(gp[esp],0x1c,4);
        push(0x407ca3,gp[ebp]);
        gp[ebp]=read(0x407ca4,gp[esp]+0x24);
        gp[eax]=read(0x407ca8,gp[ebp]+13,1);
        gp[eax]=read(0x407cac,0x40db30+gp[eax],1);
        gp[ecx]=read(0x407cb3,gp[ebp]+16);
        push(0x407cb6,gp[esi]);
        gp[esi]=read(0x407cb7,gp[ebp]+4);
        at(0x407cba); gp[esi]=flags.logic(gp[esi]|0x80000000u,4);
        at(0x407cc0); gp[eax]=flags.logic(gp[eax]&0x3c,4);
        at(0x407cc3); flags.logic(gp[ecx],4);
        push(0x407cc5,gp[edi]);
        store(0x407cc6,gp[esp]+0x2c,4,gp[esi]);
        store(0x407cca,gp[esp]+12,4,gp[eax]);
        at(0x407cce);
        if (flags.zf) mipmapped();
        else linear();

        // Outputs can overlap the descriptor, the other argument slots,
        // and even the saved registers. Load each pointer at its use.
        gp[ecx]=read(0x407eb9,gp[esp]+0x38);
        store(0x407ebd,gp[ecx],4,gp[esi]);
        gp[ecx]=read(0x407ebf,gp[esp]+0x3c);
        pop(0x407ec3,edi);
        store(0x407ec4,gp[ecx],4,gp[eax]);
        gp[eax]=read(0x407ec6,gp[esp]+0x3c);
        pop(0x407eca,esi);
        store(0x407ecb,gp[eax],4,gp[edx]);
        pop(0x407ecd,ebp);
        at(0x407ece); gp[esp]=flags.plus(gp[esp],0x1c,4);
        finish(0x407ed1,32);
    }
};
} // namespace halo2::native_model_bitmap

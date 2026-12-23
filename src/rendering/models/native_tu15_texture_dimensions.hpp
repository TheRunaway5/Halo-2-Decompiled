#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"

namespace halo2::native_model_bitmap {
template<class State> struct Dimensions : Frame<State,0> {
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

    // 407AA0. ECX holds the texture descriptor and EAX the mip level.
    // The five pointer arguments receive width, height, depth, row pitch
    // and slice size. The two layouts have different load and store orders.
    void describe() {
        push(0x407aa0,gp[ebp]);
        gp[ebp]=read(0x407aa1,gp[esp]+12);
        push(0x407aa5,gp[esi]);
        push(0x407aa6,gp[edi]);
        at(0x407aa7); gp[esi]=gp[ecx];
        at(0x407aa9); gp[edi]=gp[eax];
        gp[eax]=read(0x407aab,gp[esi]+16);
        at(0x407aae); flags.logic(gp[eax],4);
        at(0x407ab0);
        if (flags.zf) mip_layout();
        else explicit_layout();
    }

    // The low two 12-bit fields encode dimension minus one. The top
    // byte encodes pitch in units of 64 bytes, also biased by one.
    void explicit_layout() {
        gp[edx]=read(0x407bac,gp[esp]+16);
        register_block(s,[&](auto step) {
            step(0x407bb0); gp[ecx]=gp[eax];
            step(0x407bb2); gp[ecx]=flags.logic(gp[ecx]&0xfff,4);
            step(0x407bb8); gp[ecx]=flags.increment(gp[ecx],4,false);
        });
        store(0x407bb9,gp[edx],4,gp[ecx]);
        gp[edx]=read(0x407bbb,gp[esp]+24);
        register_block(s,[&](auto step) {
            step(0x407bbf); gp[ecx]=gp[eax];
            step(0x407bc1); gp[ecx]=flags.right(gp[ecx],12,4,false);
            step(0x407bc4); gp[ecx]=flags.logic(gp[ecx]&0xfff,4);
            step(0x407bca); gp[eax]=flags.right(gp[eax],24,4,false);
            step(0x407bcd); gp[ecx]=flags.increment(gp[ecx],4,false);
        });
        store(0x407bce,gp[ebp],4,gp[ecx]);
        gp[ecx]=read(0x407bd1,gp[esp]+28);
        at(0x407bd5); gp[eax]=flags.increment(gp[eax],4,false);
        store(0x407bd6,gp[edx],4,1);
        at(0x407bdc); gp[eax]=flags.shift(gp[eax],6,4);
        store(0x407bdf,gp[ecx],4,gp[eax]);
        // A coincident pitch or depth output can change the height.
        gp[edx]=read(0x407be1,gp[ebp]);
        at(0x407be4); gp[edx]=flags.product(gp[edx],gp[eax]);
        gp[eax]=read(0x407be7,gp[esp]+32);
        pop(0x407beb,edi);
        pop(0x407bec,esi);
        store(0x407bed,gp[eax],4,gp[edx]);
        pop(0x407bef,ebp);
        finish(0x407bf0,20);
    }

    bool signed_le() const { return flags.zf || flags.sf!=flags.of; }

    // SETLE followed by DEC/AND clamps each signed mip exponent at zero.
    // The source interleaves a save or output between these instructions.
    void test_exponent(auto step,Word pc,Register exponent) {
        step(pc); gp[ecx]=flags.logic(0,4);
        step(pc+2); flags.logic(gp[exponent],4);
        step(pc+4); s.set(ecx,signed_le(),1);
    }
    void mask_exponent(auto step,Word pc,Register exponent) {
        step(pc); gp[ecx]=flags.increment(gp[ecx],4,true);
        step(pc+1); gp[ecx]=flags.logic(gp[ecx]&gp[exponent],4);
    }
    void write_extents() {
        register_block(s,[&](auto step) { test_exponent(step,0x407ae6,edx); });
        push(0x407aed,gp[ebx]);
        register_block(s,[&](auto step) {
            step(0x407aee); gp[ebx]=1;
            mask_exponent(step,0x407af3,edx);
            step(0x407af6); gp[ebx]=flags.shift(gp[ebx],s.reg(ecx,1),4);
            test_exponent(step,0x407af8,edi);
        });
        store(0x407aff,gp[ebp],4,gp[ebx]);
        register_block(s,[&](auto step) {
            mask_exponent(step,0x407b02,edi);
            step(0x407b05); gp[edi]=1;
            step(0x407b0a); gp[edi]=flags.shift(gp[edi],s.reg(ecx,1),4);
        });
        gp[ecx]=read(0x407b0c,gp[esp]+28);
        store(0x407b10,gp[ecx],4,gp[edi]);
        register_block(s,[&](auto step) {
            test_exponent(step,0x407b12,eax);
            step(0x407b19); gp[edi]=1;
            mask_exponent(step,0x407b1e,eax);
            step(0x407b21); gp[edi]=flags.shift(gp[edi],s.reg(ecx,1),4);
        });
        gp[ecx]=read(0x407b23,gp[esp]+20);
        store(0x407b27,gp[ecx],4,gp[edi]);
    }

    // Only formats 14 and 15 take the four-byte pitch multiplier.
    // The same pair of signed branches also selects their block minimum.
    bool wide_block(Word pc) {
        at(pc); flags.minus(gp[esi],13,4);
        at(pc+3);
        if (signed_le()) return false;
        at(pc+5); flags.minus(gp[esi],15,4);
        at(pc+8);
        return signed_le();
    }
    void storage_extent(auto step,Word pc,Register exponent,Register result) {
        step(pc); flags.minus(gp[ebx],gp[exponent],4);
        step(pc+2);
        if (!signed_le()) {
            step(pc+4); gp[exponent]=gp[ebx];
        }
        step(pc+6); gp[result]=1;
        step(pc+11); gp[ecx]=gp[exponent];
        step(pc+13); gp[result]=flags.shift(gp[result],s.reg(ecx,1),4);
    }
    void storage_layout() {
        // This second format load follows all three extent writes. A
        // descriptor alias may change the minimum but not the earlier spill.
        gp[esi]=read(0x407b29,gp[esi]+13,1);
        at(0x407b2d); s.set(ecx,flags.logic(0,1),1);
        at(0x407b2f); flags.minus(gp[esi],12,4);
        at(0x407b32);
        if (flags.zf || wide_block(0x407b34)) {
            at(0x407b3e); s.set(ecx,1,1);
        }
        register_block(s,[&](auto step) {
            step(0x407b40); s.set(ecx,flags.minus(0,s.reg(ecx,1),1),1);
            step(0x407b42); gp[ecx]=flags.borrow(gp[ecx],gp[ecx],4);
            step(0x407b44); gp[ecx]=flags.logic(gp[ecx]&2,4);
            step(0x407b47); gp[ebx]=gp[ecx];
            storage_extent(step,0x407b49,eax,edi);
            storage_extent(step,0x407b58,edx,eax);
            step(0x407b67); flags.minus(gp[esi],12,4);
        });
        pop(0x407b6a,ebx);
        at(0x407b6b);
        if (flags.zf) {
            at(0x407b8c); gp[edx]=2*gp[edi];
        } else if (wide_block(0x407b6d)) {
            at(0x407b77); gp[edx]=4*gp[edi];
            at(0x407b7e);
        } else {
            at(0x407b80); gp[edx]=gp[edi];
            gp[edx]=flags.product(gp[edx],read(0x407b82,gp[esp]+20));
            at(0x407b87); gp[edx]=flags.right(gp[edx],3,4,false);
            at(0x407b8a);
        }
        gp[ecx]=read(0x407b8f,gp[esp]+28);
        at(0x407b93); gp[eax]=flags.product(gp[eax],gp[edi]);
        gp[eax]=flags.product(gp[eax],read(0x407b96,gp[esp]+20));
        pop(0x407b9b,edi);
        store(0x407b9c,gp[ecx],4,gp[edx]);
        gp[edx]=read(0x407b9e,gp[esp]+28);
        at(0x407ba2); gp[eax]=flags.right(gp[eax],3,4,false);
        pop(0x407ba5,esi);
        store(0x407ba6,gp[edx],4,gp[eax]);
        pop(0x407ba8,ebp);
        finish(0x407ba9,20);
    }

    void mip_layout() {
        gp[ecx]=read(0x407ab6,gp[esi]+12);
        register_block(s,[&](auto step) {
            step(0x407ab9); gp[eax]=gp[ecx];
            step(0x407abb); gp[edx]=gp[ecx];
            step(0x407abd); gp[ecx]=flags.right(gp[ecx],28,4,false);
            step(0x407ac0); gp[ecx]=flags.minus(gp[ecx],gp[edi],4);
            step(0x407ac2); gp[eax]=flags.right(gp[eax],20,4,false);
            step(0x407ac5); gp[edx]=flags.right(gp[edx],24,4,false);
            step(0x407ac8); gp[eax]=flags.logic(gp[eax]&15,4);
            step(0x407acb); gp[eax]=flags.minus(gp[eax],gp[edi],4);
            step(0x407acd); gp[edx]=flags.logic(gp[edx]&15,4);
            step(0x407ad0); gp[edx]=flags.minus(gp[edx],gp[edi],4);
            step(0x407ad2); gp[edi]=gp[ecx];
        });
        gp[ecx]=read(0x407ad4,gp[esi]+13,1);
        gp[ecx]=read(0x407ad8,0x40db30+gp[ecx],1);
        at(0x407adf); gp[ecx]=flags.logic(gp[ecx]&0x3c,4);
        // The height pointer is already in EBP. Its stack slot now holds
        // bits per texel and is read back independently by both products.
        store(0x407ae2,gp[esp]+20,4,gp[ecx]);
        write_extents();
        storage_layout();
    }
};
} // namespace halo2::native_model_bitmap

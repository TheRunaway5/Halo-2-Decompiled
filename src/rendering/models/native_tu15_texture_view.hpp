#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"

namespace halo2::native_model_bitmap {
// 1D2D0 constructs the 116-byte bitmap view of a cache texture for CPU
// sampling. The surface query remains owned by the caller's 407C00 service.
// Its result, temporary flags and pixel pointer share the original frame.
template<class State> struct TextureView : Frame<State,0> {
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
    using Child=void (*)(State&);
    using Dispatch=void (*)(State&,Word,Word,bool);

    void clear_bitmap() {
        register_block(s,[&](auto step) {
            step(0x1d2ef); gp[eax]=flags.logic(0,4);
            step(0x1d2f1); gp[ecx]=29;
            step(0x1d2f6); gp[edi]=gp[ebp];
        });
        // REP STOSD reports the initial entry and each completed element,
        // including the final callback with a zero count.
        at(0x1d2f8);
        while (gp[ecx]) {
            w(s.memory,s.observe,0x1d2f8,gp[edi],4,gp[eax]);
            gp[edi]+=(s.other_flags&0x400u) ? 0xfffffffcu : 4u;
            --gp[ecx];
            at(0x1d2f8);
        }
    }

    // Flag stores can share a page with the surface descriptor. The first
    // arm is a word operation, all other operations update just the low byte.
    void add_flags(Word pc,Word bits,unsigned width=1) {
        const Word address=gp[ebp]+14;
        const Word mask=flags.logic(read(pc,address,width)|bits,width);
        w(s.memory,s.observe,pc,address,width,mask);
    }

    void describe_format() {
        s.set(ecx,read(0x1d349,gp[esp]+0x44,1),1);
        at(0x1d34d); flags.logic(s.reg(ecx,1),1);
        store(0x1d34f,gp[ebp]+12,2,s.reg(eax,2));
        at(0x1d353);
        if (flags.zf) {
            add_flags(0x1d355,s.reg(ebx,2),2);
            at(0x1d359);
        } else add_flags(0x1d35b,0x10);
        at(0x1d35f); flags.minus(s.reg(eax,2),14,2);
        at(0x1d363);
        if (flags.sf==flags.of) {
            at(0x1d365); flags.minus(s.reg(eax,2),16,2);
            at(0x1d369);
            if (flags.zf || flags.sf!=flags.of) add_flags(0x1d36b,2);
        }
        at(0x1d36f); flags.minus(s.reg(eax,2),18,2);
        at(0x1d373);
        if (flags.zf) add_flags(0x1d375,4);
    }

    void level_zero(Child address) {
        // The first two original argument slots are reused as outputs.
        // Read the texture handle before the child overwrites that slot.
        at(0x1d379); gp[edx]=gp[esp]+0x44;
        push(0x1d37d,gp[edx]);
        at(0x1d37e); gp[eax]=gp[esp]+0x18;
        push(0x1d382,gp[eax]);
        at(0x1d383); gp[ecx]=gp[esp]+0x20;
        push(0x1d387,gp[ecx]);
        gp[ecx]=read(0x1d388,gp[esp]+0x4c);
        at(0x1d38c); gp[edx]=gp[esp]+0x28;
        push(0x1d390,gp[edx]);
        at(0x1d391); gp[eax]=gp[esp]+0x50;
        push(0x1d395,gp[eax]);
        push(0x1d396,0);
        push(0x1d398,0);
        push(0x1d39a,gp[ecx]);
        store(0x1d39b,gp[ebp]+0x14,2,s.reg(ebx,2));
        push(0x1d39f,0x1d3a4);
        address(s);
        gp[edx]=read(0x1d3a4,gp[esp]+0x40);
        at(0x1d3a8); gp[eax]=gp[ebp];
        store(0x1d3aa,gp[ebp]+0x54,4,gp[edx]);
    }

    void build(Dispatch dispatch,Child decode,Child address,Child bytes) {
        at(0x1d2d0); gp[esp]=flags.minus(gp[esp],0x2c,4);
        push(0x1d2d3,gp[ebx]);
        push(0x1d2d4,gp[ebp]);
        gp[ebp]=read(0x1d2d5,gp[esp]+0x3c);
        push(0x1d2d9,gp[esi]);
        push(0x1d2da,gp[edi]);
        gp[edi]=read(0x1d2db,gp[esp]+0x40);
        at(0x1d2df); gp[esi]=gp[esp]+0x20;
        at(0x1d2e3); gp[ebx]=flags.logic(0,4);
        store(0x1d2e5,gp[esp]+0x13,1,1);
        this->call(0x1d2ea,0x1d2ef,0x407c00,dispatch);
        clear_bitmap();
        s.set(eax,read(0x1d2fa,gp[esp]+0x34,2),2);
        s.set(ecx,read(0x1d2ff,gp[esp]+0x38,2),2);
        gp[edi]=read(0x1d304,gp[esp]+0x20);
        store(0x1d308,gp[ebp]+4,2,s.reg(eax,2));
        register_block(s,[&](auto step) {
            step(0x1d30c); gp[ebx]=1;
            step(0x1d311); gp[esi]=gp[esp]+0x44;
            step(0x1d315); gp[eax]=gp[esp]+0x14;
            step(0x1d319); s.set(edx,flags.logic(0,1),1);
        });
        store(0x1d31b,gp[ebp],4,0x6269746d);
        store(0x1d322,gp[ebp]+6,2,s.reg(ecx,2));
        store(0x1d326,gp[ebp]+8,1,s.reg(ebx,1));
        store(0x1d329,gp[ebp]+10,2,0);
        push(0x1d32f,0x1d334);
        decode(s);
        gp[eax]=read(0x1d334,gp[esp]+0x14);
        at(0x1d338); flags.minus(gp[eax],~0u,4);
        at(0x1d33b);
        if (flags.zf) {
            pop(0x1d33d,edi);
            pop(0x1d33e,esi);
            pop(0x1d33f,ebp);
            at(0x1d340); s.set(eax,flags.logic(0,1),1);
            pop(0x1d342,ebx);
            at(0x1d343); gp[esp]=flags.plus(gp[esp],0x2c,4);
            return finish(0x1d346,8);
        }
        describe_format();
        level_zero(address);
        push(0x1d3ad,0x1d3b2);
        bytes(s);
        pop(0x1d3b2,edi);
        pop(0x1d3b3,esi);
        store(0x1d3b4,gp[ebp]+0x34,4,gp[eax]);
        s.set(eax,read(0x1d3b7,gp[esp]+11,1),1);
        pop(0x1d3bb,ebp);
        pop(0x1d3bc,ebx);
        at(0x1d3bd); gp[esp]=flags.plus(gp[esp],0x2c,4);
        finish(0x1d3c0,8);
    }
};
} // namespace halo2::native_model_bitmap

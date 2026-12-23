#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"
#include "physics/runtime/native_tu15_frame_resource_resident.hpp"

namespace halo2::native_model_bitmap {
template<class State> struct LightmapResources : Frame<State,0> {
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
    using Child=typename Bitmap<State>::Child;
    using Dispatch=typename Bitmap<State>::Dispatch;

    // Both D42B0 paths request geometry in mode 3. Only AL indicates
    // success. The owner may have changed the row by the time it returns.
    bool request(Word pc,Register item,Dispatch dispatch) {
        at(pc); gp[ecx]=gp[item]+0x28;
        at(pc+3); gp[eax]=3;
        if (!native_frame_resource_resident::transfer_live(s,pc+8,pc+13,gp[ecx]))
            this->call(pc+8,pc+13,0x130980,dispatch);
        at(pc+13); flags.logic(s.reg(eax,1),1);
        at(pc+15);
        return !flags.zf;
    }
    void finish_choice(Word pc) {
        pop(pc,ebp);
        at(pc+1); s.set(eax,gp[ebx],1);
        pop(pc+3,ebx);
        finish(pc+4,4);
    }

    // D42B0. EDX points to the hit record. Instance hits use the signed
    // definition index in the 88-byte instance. A cluster hit requires
    // both other identifiers to be -1 and uses the 176-byte cluster row.
    void choose(Dispatch dispatch,Child cluster_query) {
        gp[eax]=read(0xd42b0,gp[edx]+4);
        gp[ecx]=read(0xd42b3,0x4ecc18);
        push(0xd42b9,gp[ebx]);
        at(0xd42ba); s.set(ebx,flags.logic(0,1),1);
        at(0xd42bc); flags.minus(gp[eax],~0u,4);
        push(0xd42bf,gp[ebp]);
        gp[ebp]=read(0xd42c0,gp[esp]+12);
        at(0xd42c4);
        if (!flags.zf) {
            gp[edx]=read(0xd42c6,gp[ecx]+0x144);
            at(0xd42cc); gp[eax]=flags.product(gp[eax],0x58);
            push(0xd42cf,gp[esi]);
            gp[esi]=Bitmap<State>::signed_word(read(0xd42d0,gp[eax]+gp[edx]+0x34,2));
            gp[edx]=read(0xd42d5,gp[ecx]+0x13c);
            at(0xd42db); gp[esi]=flags.product(gp[esi],0xc8);
            at(0xd42e1); gp[esi]=flags.plus(gp[esi],gp[edx],4);
            if (!request(0xd42e3,esi,dispatch)) {
                pop(0xd4343,esi);
                finish_choice(0xd4344);
                return;
            }
            gp[ecx]=read(0xd42f4,gp[esi]+0x50);
            pop(0xd42f7,esi);
            store(0xd42f8,gp[ebp],4,gp[ecx]);
            pop(0xd42fb,ebp);
            at(0xd42fc); s.set(eax,1,1);
            pop(0xd42fe,ebx);
            finish(0xd42ff,4);
            return;
        }
        flags.minus(read(0xd4302,gp[edx]+8),~0u,4);
        at(0xd4306);
        if (!flags.zf) {
            finish_choice(0xd433c);
            return;
        }
        push(0xd4308,gp[edi]);
        gp[edi]=read(0xd4309,gp[edx]);
        gp[edx]=read(0xd430b,gp[ecx]+0xa0);
        at(0xd4311); gp[edi]=flags.product(gp[edi],0xb0);
        at(0xd4317); gp[edi]=flags.plus(gp[edi],gp[edx],4);
        if (request(0xd4319,edi,dispatch)) {
            // BL records the first admission even if 1710F0 returns zero.
            at(0xd432a); s.set(ebx,1,1);
            push(0xd432c,0xd4331); cluster_query(s);
            store(0xd4331,gp[ebp],4,gp[eax]);
        }
        pop(0xd4334,edi);
        finish_choice(0xd4335);
    }

    // 1710F0. With the global clear there is no second request. Otherwise
    // the mode-zero call must succeed before the pointer can be fetched.
    void query(Dispatch dispatch) {
        gp[eax]=read(0x1710f0,0x4f2d64);
        push(0x1710f5,gp[esi]);
        at(0x1710f6); gp[esi]=flags.logic(0,4);
        at(0x1710f8); flags.logic(gp[eax],4);
        at(0x1710fa);
        if (!flags.zf) {
            at(0x1710fc); gp[ecx]=gp[edi]+0x28;
            at(0x1710ff); gp[eax]=flags.logic(0,4);
            if (!native_frame_resource_resident::transfer_live(s,0x171101,0x171106,gp[ecx]))
                this->call(0x171101,0x171106,0x130980,dispatch);
            at(0x171106); flags.logic(s.reg(eax,1),1);
            at(0x171108);
            if (flags.zf) {
                at(0x17110f); gp[eax]=gp[esi];
                pop(0x171111,esi);
                finish(0x171112,0);
                return;
            }
        }
        gp[eax]=read(0x17110a,gp[edi]+0x50);
        pop(0x17110d,esi);
        finish(0x17110e,0);
    }

    // 13A030 belongs to the lens provider. Resolve only the low handle
    // word, reject a negative CX before saving ESI, and keep the separate
    // descriptor-base read used by the live bitmap projection.
    void resource() {
        gp[edx]=read(0x13a030,0x4f0414);
        at(0x13a036); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0x13a03b); gp[eax]=flags.shift(gp[eax],4,4);
        gp[edx]=read(0x13a03e,gp[eax]+gp[edx]+8);
        at(0x13a042); gp[eax]=flags.logic(0,4);
        at(0x13a044); flags.logic(gp[edx],4);
        at(0x13a046);
        if (!flags.zf) {
            at(0x13a048); flags.logic(s.reg(ecx,2),2);
            at(0x13a04b);
            if (flags.sf==flags.of) {
                push(0x13a04d,gp[esi]);
                gp[esi]=read(0x13a04e,gp[edx]+0x44);
                at(0x13a051); gp[ecx]=Bitmap<State>::signed_word(gp[ecx]);
                at(0x13a054); flags.minus(gp[ecx],gp[esi],4);
                pop(0x13a056,esi);
                at(0x13a057);
                if (flags.sf!=flags.of) {
                    gp[eax]=read(0x13a059,gp[edx]+0x48);
                    register_block(s,[&](auto step) {
                        step(0x13a05c); gp[ecx]=flags.product(gp[ecx],0x74);
                        step(0x13a05f); gp[ecx]=flags.plus(gp[ecx],gp[eax],4);
                        step(0x13a061); gp[eax]=gp[ecx];
                    });
                }
            }
        }
        finish(0x13a063,0);
    }
};
} // namespace halo2::native_model_bitmap

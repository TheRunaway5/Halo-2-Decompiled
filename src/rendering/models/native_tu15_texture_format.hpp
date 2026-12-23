#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"

namespace halo2::native_model_bitmap {

template<class State> struct TextureFormat : Frame<State,0> {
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
    using Canonical=Word (*)(Word,SourcePhysicsContactImage);
    using Child=void (*)(State&);

    // 1D490. The constructor receives the Xbox format in EDI and two
    // independent outputs. Both defaults are published before their table
    // lookups, so even outputs overlapping a selector see the proper order.
    void decode(Canonical canonical) {
        at(0x1d490); gp[ecx]=gp[edi]-16;
        at(0x1d493); flags.minus(gp[ecx],49,4);
        store(0x1d496,gp[esi],1,0);
        at(0x1d499);
        if (flags.cf || flags.zf) {
            gp[ecx]=read(0x1d49b,0x1d52c+gp[ecx],1);
            const auto target=canonical(read(0x1d4a2,0x1d524+4*gp[ecx]),s.image);
            if (target==0x1d4a9) store(0x1d4a9,gp[esi],1,1);
            else if (target!=0x1d4ac)
                throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        at(0x1d4ac); flags.minus(gp[edi],26,4);
        store(0x1d4af,gp[eax],4,~0u);
        at(0x1d4b5);
        if (!flags.cf && !flags.zf) return finish(0x1d522,0);
        gp[ecx]=read(0x1d4b7,0x1d598+gp[edi],1);
        const auto target=canonical(read(0x1d4be,0x1d560+4*gp[ecx]),s.image);
        if (target==0x1d522) return finish(0x1d522,0);
        if (target==0x1d519) {
            register_block(s,[&](auto step) {
                step(0x1d519); s.set(edx,flags.minus(0,gp[edx]&255,1),1);
                step(0x1d51b); gp[edx]=flags.borrow(gp[edx],gp[edx],4);
                step(0x1d51d); gp[edx]=flags.plus(gp[edx],18,4);
            });
            store(0x1d520,gp[eax],4,gp[edx]);
            return finish(0x1d522,0);
        }
        // Each remaining arm is a six-byte immediate store and a RET.
        // Accept only the exact entry addresses, even for changed tables.
        constexpr Word formats[]{0,1,2,3,6,8,9,10,11,14,15,16};
        const Word offset=target-0x1d4c5;
        if (offset%7 || offset/7>=std::size(formats))
            throw std::runtime_error("Required original solver dispatch target unavailable");
        store(target,gp[eax],4,formats[offset/7]);
        finish(target+6,0);
    }

    // 138F70. The signed mip count excludes level zero. A negative count
    // skips the child loop. The format is read only after the last child.
    void mip_chain_bytes(Child count_texels) {
        push(0x138f70,gp[ebx]);
        push(0x138f71,gp[ebp]);
        push(0x138f72,gp[esi]);
        at(0x138f73); gp[esi]=gp[eax];
        s.set(ebx,read(0x138f75,gp[esi]+20,2),2);
        push(0x138f79,gp[edi]);
        register_block(s,[&](auto step) {
            step(0x138f7a); gp[ebp]=flags.logic(0,4);
            step(0x138f7c); gp[edi]=flags.logic(0,4);
            step(0x138f7e); flags.logic(gp[ebx]&0xffff,2);
            step(0x138f81);
        });
        if (flags.sf==flags.of) {
            do {
                at(0x138f83); gp[edx]=gp[edi];
                push(0x138f85,0x138f8a); count_texels(s);
                register_block(s,[&](auto step) {
                    step(0x138f8a); gp[ebp]=flags.plus(gp[ebp],gp[eax],4);
                    step(0x138f8c); gp[edi]=flags.increment(gp[edi],4,false);
                    step(0x138f8d); flags.minus(gp[edi]&0xffff,gp[ebx]&0xffff,2);
                    step(0x138f90);
                });
            } while (flags.zf || flags.sf!=flags.of);
        }
        s.set(esi,read(0x138f92,gp[esi]+12,2),2);
        at(0x138f96); gp[eax]=flags.logic(0,4);
        at(0x138f98); flags.minus(gp[esi]&0xffff,0xffff,2);
        at(0x138f9c);
        if (!flags.zf) {
            at(0x138f9e); gp[eax]=Bitmap<State>::signed_word(gp[esi]);
            gp[eax]=Bitmap<State>::signed_word(read(0x138fa1,0x45f290+2*gp[eax],2));
        }
        // The bit count wraps at 32 bits before signed division by eight.
        register_block(s,[&](auto step) {
            step(0x138fa9); gp[eax]=Bitmap<State>::signed_word(gp[eax]);
            step(0x138fac); gp[eax]=flags.product(gp[eax],gp[ebp]);
            step(0x138faf); gp[edx]=0u-(gp[eax]>>31);
        });
        pop(0x138fb0,edi);
        pop(0x138fb1,esi);
        at(0x138fb2); gp[edx]=flags.logic(gp[edx]&7,4);
        at(0x138fb5); gp[eax]=flags.plus(gp[eax],gp[edx],4);
        pop(0x138fb7,ebp);
        at(0x138fb8); gp[eax]=flags.right(gp[eax],3,4,true);
        pop(0x138fbb,ebx);
        finish(0x138fbc,0);
    }

    // 405770. Only classes four and five have a format word at +12.
    // A cubemap takes precedence over the dimension field in class four.
    void resource_type() {
        gp[eax]=read(0x405770,gp[ecx]);
        register_block(s,[&](auto step) {
            step(0x405772); gp[eax]=flags.logic(gp[eax]&0x70000,4);
            step(0x405777); flags.minus(gp[eax],0x30000,4);
            step(0x40577c);
        });
        if (flags.cf || flags.zf) {
            at(0x40577e);
            if (flags.zf) {
                at(0x40579a); gp[eax]=9;
                return finish(0x40579f,0);
            }
            at(0x405780); flags.logic(gp[eax],4);
            at(0x405782);
            if (flags.zf) {
                at(0x405794); gp[eax]=6;
                return finish(0x405799,0);
            }
            register_block(s,[&](auto step) {
                step(0x405784); gp[ecx]=flags.logic(0,4);
                step(0x405786); flags.minus(gp[eax],0x10000,4);
                step(0x40578b); s.set(ecx,!flags.zf,1);
                step(0x40578e); gp[ecx]=flags.plus(gp[ecx],7,4);
                step(0x405791); gp[eax]=gp[ecx];
            });
            return finish(0x405793,0);
        }
        at(0x4057a0); flags.minus(gp[eax],0x40000,4);
        at(0x4057a5);
        if (flags.zf) {
            gp[eax]=read(0x4057c7,gp[ecx]+12);
            at(0x4057ca); flags.logic(gp[eax]&4,1);
            at(0x4057cc);
            if (!flags.zf) {
                at(0x4057ce); gp[eax]=5;
                return finish(0x4057d3,0);
            }
            register_block(s,[&](auto step) {
                step(0x4057d4); gp[eax]=flags.logic(gp[eax]&0xf0,4);
                step(0x4057d9); gp[ecx]=0x20;
                step(0x4057de); flags.minus(gp[ecx],gp[eax],4);
                step(0x4057e0); gp[eax]=flags.borrow(gp[eax],gp[eax],4);
                step(0x4057e2); gp[eax]=flags.minus(0,gp[eax],4);
                step(0x4057e4); gp[eax]=flags.plus(gp[eax],3,4);
            });
            return finish(0x4057e7,0);
        }
        at(0x4057a7); flags.minus(gp[eax],0x50000,4);
        at(0x4057ac);
        if (!flags.zf) {
            at(0x4057ae); gp[eax]=10;
            return finish(0x4057b3,0);
        }
        gp[edx]=read(0x4057b4,gp[ecx]+12);
        register_block(s,[&](auto step) {
            step(0x4057b7); gp[edx]=flags.logic(gp[edx]&0xf0,4);
            step(0x4057bd); gp[eax]=flags.logic(0,4);
            step(0x4057bf); flags.minus(gp[edx],0x20,4);
            step(0x4057c2); s.set(eax,!flags.cf && !flags.zf,1);
            step(0x4057c5); gp[eax]=flags.increment(gp[eax],4,false);
        });
        finish(0x4057c6,0);
    }
};

} // namespace halo2::native_model_bitmap

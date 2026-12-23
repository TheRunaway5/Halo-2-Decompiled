#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"

namespace halo2::native_model_bitmap {
template<class State> struct Block : Frame<State,0> {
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

    // Replicate the most significant bits into the low end of a left-aligned
    // 5- or 6-bit component, leaving the scratch register's upper bytes live.
    void replicate(Word pc,Register component,Register scratch,unsigned bits) {
        register_block(s,[&](auto step) {
            step(pc); s.set(scratch,gp[component],1);
            step(pc+2); s.set(scratch,flags.right(s.reg(scratch,1),bits,1,false),1);
            step(pc+5); s.set(component,flags.logic(s.reg(component,1)|s.reg(scratch,1),1),1);
        });
    }

    // 22A880. The saved ECX slot becomes the BGRA word. The intermediate
    // shift is a word read-modify-write, observable even when the output
    // overlaps the source or this local slot.
    void expand_rgb565() {
        push(0x22a880,gp[ecx]);
        at(0x22a881); gp[ecx]=flags.logic(0,4);
        s.set(ecx,read(0x22a883,gp[eax],2),2);
        at(0x22a886); s.set(edx,gp[ecx],1);
        at(0x22a888); s.set(edx,flags.shift(s.reg(edx,1),3,1),1);
        push(0x22a88b,gp[ebx]);
        replicate(0x22a88c,edx,ebx,5);
        store(0x22a893,gp[esp]+4,4,gp[ecx]);
        at(0x22a897);
        const Word shifted=flags.right(r(s.memory,gp[esp]+4,2),5,2,false);
        w(s.memory,s.observe,0x22a897,gp[esp]+4,2,shifted);
        gp[eax]=read(0x22a89d,gp[esp]+4);
        s.set(ecx,read(0x22a8a1,gp[esp]+4,1),1);
        at(0x22a8a5); s.set(ecx,flags.shift(s.reg(ecx,1),2,1),1);
        store(0x22a8a8,gp[esp]+4,1,s.reg(edx,1));
        replicate(0x22a8ac,ecx,edx,6);
        at(0x22a8b3); gp[eax]=flags.right(gp[eax],6,4,false);
        at(0x22a8b6); s.set(eax,flags.shift(s.reg(eax,1),3,1),1);
        store(0x22a8b9,gp[esp]+5,1,s.reg(ecx,1));
        replicate(0x22a8bd,eax,ecx,5);
        store(0x22a8c4,gp[esp]+6,1,s.reg(eax,1));
        gp[edx]=read(0x22a8c8,gp[esp]+4);
        gp[eax]=read(0x22a8cc,gp[esp]+12);
        store(0x22a8d0,gp[eax],4,gp[edx]);
        pop(0x22a8d2,ebx);
        pop(0x22a8d3,ecx);
        finish(0x22a8d4,4);
    }

    // The palette divisions use the high half of a signed IMUL. Preserve
    // EDX:EAX and the two defined flags before correcting for the sign.
    void multiply(Register source) {
        const auto product=std::int64_t(si(gp[eax]))*si(gp[source]);
        gp[eax]=Word(product);
        gp[edx]=Word(std::uint64_t(product)>>32);
        flags.cf=flags.of=product!=std::int64_t(si(gp[eax]));
    }
    void signed_quotient(auto step,Word pc,Register result) {
        step(pc); gp[result]=gp[edx];
        step(pc+2); gp[result]=flags.right(gp[result],31,4,false);
        step(pc+5); gp[result]=flags.plus(gp[result],gp[edx],4);
    }

    // Four-color mode. The first two passes load the next channel between
    // the high multiply and the store. Red schedules the second LEA earlier.
    template<Word channel> void thirds() {
        constexpr Word pc=0x22a944+channel*0x3e;
        register_block(s,[&](auto step) {
            step(pc); gp[ecx]=s.reg(eax,2);
            step(pc+3); gp[esi]=s.reg(edx,2);
            step(pc+6); gp[edx]=gp[esi]+2*gp[ecx]+1;
            step(pc+10); gp[eax]=0x55555556;
            step(pc+15); multiply(edx);
            signed_quotient(step,pc+17,eax);
            if constexpr (channel==2) {
                step(pc+24); gp[ecx]+=2*gp[esi]+1;
            }
        });
        store(pc+(channel==2 ? 28 : 24),gp[esp]+0x18+channel,1,s.reg(eax,1));
        if constexpr (channel!=2) {
            at(pc+28); gp[ecx]+=2*gp[esi]+1;
        }
        at(pc+32); gp[eax]=0x55555556;
        at(pc+37); multiply(ecx);
        if constexpr (channel!=2)
            s.set(eax,read(pc+39,gp[esp]+0x11+channel,1),2);
        register_block(s,[&](auto step) {
            signed_quotient(step,pc+(channel==2 ? 39 : 45),ecx);
        });
        if constexpr (channel!=2)
            s.set(edx,read(pc+52,gp[esp]+0x15+channel,1),2);
        store(pc+(channel==2 ? 46 : 58),gp[esp]+0x1c+channel,1,s.reg(ecx,1));
    }

    void color_palette() {
        s.set(edx,read(0x22a91d,gp[ebp],2),2);
        flags.minus(s.reg(edx,2),read(0x22a921,gp[esi],2),2);
        at(0x22a924); s.set(ebx,255,1);
        store(0x22a926,gp[esp]+0x1b,1,s.reg(ebx,1));
        store(0x22a92a,gp[esp]+0x17,1,s.reg(ebx,1));
        store(0x22a92e,gp[esp]+0x13,1,s.reg(ebx,1));
        at(0x22a932);
        if (!flags.cf && !flags.zf) {
            s.set(eax,read(0x22a938,gp[esp]+0x10,1),2);
            s.set(edx,read(0x22a93e,gp[esp]+0x14,1),2);
            thirds<0>();
            thirds<1>();
            thirds<2>();
            store(0x22a9f2,gp[esp]+0x1f,1,s.reg(ebx,1));
            at(0x22a9f6);
            return;
        }

        // Three colors and transparent black, including equal endpoints.
        at(0x22a9f8); gp[ecx]=flags.logic(0,4);
        at(0x22a9fa); // LEA EBX,[EBX]
        do {
            gp[edx]=read(0x22aa00,gp[esp]+gp[ecx]+0x10,1);
            gp[eax]=read(0x22aa05,gp[esp]+gp[ecx]+0x14,1);
            register_block(s,[&](auto step) {
                step(0x22aa0a); gp[eax]=flags.plus(gp[eax],gp[edx],4);
                step(0x22aa0c); gp[edx]=si(gp[eax])<0 ? ~0u : 0;
                step(0x22aa0d); gp[eax]=flags.minus(gp[eax],gp[edx],4);
                step(0x22aa0f); gp[eax]=flags.right(gp[eax],1,4,true);
            });
            store(0x22aa11,gp[esp]+gp[ecx]+0x18,1,s.reg(eax,1));
            store(0x22aa15,gp[esp]+gp[ecx]+0x1c,1,0);
            at(0x22aa1a); gp[ecx]=flags.increment(gp[ecx],4,false);
            at(0x22aa1b); flags.minus(gp[ecx],3,4);
            at(0x22aa1e);
        } while (flags.sf!=flags.of);
        store(0x22aa20,gp[esp]+0x1f,1,0);
    }

    // 22A8E0 reads one selector from a 4x4 color block. A null source
    // clears sixteen dwords with REP STOSD, observing each continuation.
    void decode_color(Child expand) {
        at(0x22a8e0); gp[esp]=flags.minus(gp[esp],16,4);
        push(0x22a8e3,gp[ebp]);
        gp[ebp]=read(0x22a8e4,gp[esp]+0x18);
        at(0x22a8e8); flags.logic(gp[ebp],4);
        push(0x22a8ea,gp[edi]);
        at(0x22a8eb); gp[edi]=gp[eax];
        at(0x22a8ed);
        if (flags.zf) {
            at(0x22a8ef); gp[ecx]=16;
            at(0x22a8f4); gp[eax]=flags.logic(0,4);
            at(0x22a8f6);
            while (gp[ecx]) {
                w(s.memory,s.observe,0x22a8f6,gp[edi],4,gp[eax]);
                gp[edi]+=(s.other_flags&0x400u) ? 0xfffffffcu : 4u;
                --gp[ecx];
                at(0x22a8f6);
            }
            pop(0x22a8f8,edi);
            pop(0x22a8f9,ebp);
            at(0x22a8fa); gp[esp]=flags.plus(gp[esp],16,4);
            finish(0x22a8fd,12);
            return;
        }
        push(0x22a900,gp[ebx]);
        push(0x22a901,gp[esi]);
        at(0x22a902); gp[eax]=gp[esp]+0x10;
        push(0x22a906,gp[eax]);
        at(0x22a907); gp[eax]=gp[ebp];
        push(0x22a909,0x22a90e); expand(s);
        at(0x22a90e); gp[ecx]=gp[esp]+0x14;
        at(0x22a912); gp[esi]=gp[ebp]+2;
        push(0x22a915,gp[ecx]);
        at(0x22a916); gp[eax]=gp[esi];
        push(0x22a918,0x22a91d); expand(s);
        color_palette();
        gp[eax]=read(0x22aa25,gp[esp]+0x28);
        gp[ecx]=read(0x22aa29,gp[esp]+0x2c);
        gp[edx]=read(0x22aa2d,gp[ebp]+4);
        register_block(s,[&](auto step) {
            step(0x22aa30); gp[ecx]=gp[eax]+4*gp[ecx];
            step(0x22aa33); gp[ecx]=flags.shift(gp[ecx],1,4);
            step(0x22aa35); gp[edx]=flags.right(gp[edx],s.reg(ecx,1),4,true);
        });
        pop(0x22aa37,esi);
        pop(0x22aa38,ebx);
        at(0x22aa39); gp[edx]=flags.logic(gp[edx]&3,4);
        gp[eax]=read(0x22aa3c,gp[esp]+4*gp[edx]+8);
        store(0x22aa40,gp[edi],4,gp[eax]);
        pop(0x22aa42,edi);
        pop(0x22aa43,ebp);
        at(0x22aa44); gp[esp]=flags.plus(gp[esp],16,4);
        finish(0x22aa47,12);
    }

    // 22AA50. Explicit alpha follows the color store, so aliases must see
    // the newly written bytes before the signed row lookup.
    void decode_dxt3(Child color) {
        push(0x22aa50,gp[ebp]);
        gp[ebp]=read(0x22aa51,gp[esp]+8);
        push(0x22aa55,gp[esi]);
        push(0x22aa56,gp[ebx]);
        at(0x22aa57); gp[eax]=gp[ebp]+8;
        push(0x22aa5a,gp[eax]);
        at(0x22aa5b); gp[eax]=gp[edi];
        push(0x22aa5d,0x22aa62); color(s);
        at(0x22aa62); gp[edx]=Bitmap<State>::signed_word(gp[esi]);
        at(0x22aa65); gp[eax]=flags.logic(0,4);
        s.set(eax,read(0x22aa67,gp[ebp]+gp[edx]*2,2),2);
        register_block(s,[&](auto step) {
            step(0x22aa6c); s.set(ecx,gp[ebx],1);
            step(0x22aa6e); s.set(ecx,flags.shift(s.reg(ecx,1),2,1),1);
            step(0x22aa71); s.set(eax,flags.right(s.reg(eax,2),s.reg(ecx,1),2,false),2);
        });
        pop(0x22aa74,ebp);
        register_block(s,[&](auto step) {
            step(0x22aa75); gp[eax]=flags.logic(gp[eax]&15,4);
            step(0x22aa78); s.set(ecx,gp[eax],1);
            step(0x22aa7a); s.set(ecx,flags.shift(s.reg(ecx,1),4,1),1);
            step(0x22aa7d); s.set(ecx,flags.logic(s.reg(ecx,1)|s.reg(eax,1),1),1);
        });
        store(0x22aa7f,gp[edi]+3,1,s.reg(ecx,1));
        finish(0x22aa82,4);
    }

    // DXT5 has two alpha palettes. For descending endpoints the six
    // interpolated entries use sevenths, otherwise four use fifths and
    // the final pair are the fixed extremes. Each slot is a 16-bit store.
    void seventh(Word pc,Register source) {
        register_block(s,[&](auto step) {
            step(pc); gp[eax]=0x92492493;
            step(pc+5); multiply(source);
            step(pc+7); gp[edx]=flags.plus(gp[edx],gp[source],4);
            step(pc+9); gp[edx]=flags.right(gp[edx],2,4,true);
            signed_quotient(step,pc+12,eax);
        });
    }
    void fifth(Word pc,Register source,Register result) {
        register_block(s,[&](auto step) {
            step(pc); gp[eax]=0x66666667;
            step(pc+5); multiply(source);
            step(pc+7); gp[edx]=flags.right(gp[edx],1,4,true);
            signed_quotient(step,pc+9,result);
        });
    }
    void alpha_palette() {
        s.set(eax,read(0x22aaad,gp[ebx],1),2);
        s.set(edx,read(0x22aab1,gp[ebx]+1,1),2);
        at(0x22aab6); flags.minus(s.reg(eax,2),s.reg(edx,2),2);
        store(0x22aab9,gp[esp]+12,2,s.reg(eax,2));
        store(0x22aabe,gp[esp]+14,2,s.reg(edx,2));
        at(0x22aac3); gp[esi]=s.reg(edx,2);
        at(0x22aac6); gp[ecx]=s.reg(eax,2);
        at(0x22aac9);
        if (!flags.cf && !flags.zf) {
            at(0x22aacf); gp[edx]=3*gp[ecx];
            at(0x22aad2); gp[edi]=gp[esi]+2*gp[edx];
            seventh(0x22aad5,edi);
            store(0x22aae8,gp[esp]+16,2,s.reg(eax,2));
            at(0x22aaed); gp[edx]=5*gp[ecx];
            at(0x22aaf0); gp[edi]=gp[edx]+2*gp[esi];
            seventh(0x22aaf3,edi);
            store(0x22ab06,gp[esp]+18,2,s.reg(eax,2));
            at(0x22ab0b); gp[edx]=3*gp[esi];
            at(0x22ab0e); gp[edi]=gp[edx]+4*gp[ecx];
            seventh(0x22ab11,edi);
            store(0x22ab24,gp[esp]+20,2,s.reg(eax,2));
            at(0x22ab29); gp[edx]=3*gp[ecx];
            at(0x22ab2c); gp[edi]=gp[edx]+4*gp[esi];
            seventh(0x22ab2f,edi);
            store(0x22ab42,gp[esp]+22,2,s.reg(eax,2));
            at(0x22ab47); gp[edx]=5*gp[esi];
            at(0x22ab4a); gp[edi]=gp[edx]+2*gp[ecx];
            seventh(0x22ab4d,edi);
            gp[edi]=read(0x22ab60,gp[esp]+0x24);
            store(0x22ab64,gp[esp]+24,2,s.reg(eax,2));
            at(0x22ab69); gp[edx]=3*gp[esi];
            at(0x22ab6c); gp[ecx]+=2*gp[edx];
            seventh(0x22ab6f,ecx);
            store(0x22ab82,gp[esp]+26,2,s.reg(eax,2));
            at(0x22ab87);
        } else {
            at(0x22ab89); gp[edx]=gp[esi]+4*gp[ecx];
            fifth(0x22ab8c,edx,eax);
            store(0x22ab9c,gp[esp]+16,2,s.reg(eax,2));
            at(0x22aba1); gp[edx]=3*gp[ecx];
            at(0x22aba4); gp[edx]+=2*gp[esi];
            fifth(0x22aba7,edx,eax);
            store(0x22abb7,gp[esp]+18,2,s.reg(eax,2));
            at(0x22abbc); gp[edx]=3*gp[esi];
            at(0x22abbf); gp[edx]+=2*gp[ecx];
            fifth(0x22abc2,edx,eax);
            at(0x22abd2); gp[ecx]+=4*gp[esi];
            store(0x22abd5,gp[esp]+20,2,s.reg(eax,2));
            fifth(0x22abda,ecx,ecx);
            store(0x22abea,gp[esp]+22,2,s.reg(ecx,2));
            store(0x22abef,gp[esp]+24,2,0);
            store(0x22abf6,gp[esp]+26,2,255);
        }
    }

    // Each pair of rows shares a 24-bit selector word, loaded in high,
    // low, middle byte order. Only the row comparison narrows EBP to BP.
    template<bool upper> void alpha_selectors() {
        constexpr Word pc=upper ? 0x22ac19 : 0x22ac05;
        constexpr Word offset=upper ? 5 : 2;
        s.set(edx,read(pc,gp[ebx]+offset+2,1),1,8);
        gp[eax]=read(pc+3,gp[ebx]+offset,1);
        s.set(edx,read(pc+7,gp[ebx]+offset+1,1),1);
        register_block(s,[&](auto step) {
            step(pc+10); gp[edx]=flags.shift(gp[edx],8,4);
            step(pc+13); gp[edx]=flags.logic(gp[edx]|gp[eax],4);
            step(pc+15); gp[eax]=gp[edi]+4*gp[ebp]-(upper ? 8u : 0u);
            if constexpr (!upper) step(0x22ac17);
        });
    }
    void decode_dxt5(Child color) {
        at(0x22aa90); gp[esp]=flags.minus(gp[esp],16,4);
        push(0x22aa93,gp[ebp]);
        gp[ebp]=read(0x22aa94,gp[esp]+0x20);
        push(0x22aa98,gp[esi]);
        push(0x22aa99,gp[edi]);
        gp[edi]=read(0x22aa9a,gp[esp]+0x24);
        push(0x22aa9e,gp[ebp]);
        push(0x22aa9f,gp[edi]);
        at(0x22aaa0); gp[eax]=gp[ebx]+8;
        push(0x22aaa3,gp[eax]);
        gp[eax]=read(0x22aaa4,gp[esp]+0x2c);
        push(0x22aaa8,0x22aaad); color(s);
        alpha_palette();
        at(0x22abfd); gp[edx]=flags.logic(0,4);
        at(0x22abff); flags.minus(s.reg(ebp,2),2,2);
        at(0x22ac03);
        if (flags.sf==flags.of) alpha_selectors<true>();
        else alpha_selectors<false>();
        at(0x22ac2c); gp[ecx]=3*gp[eax];
        at(0x22ac2f); gp[edx]=flags.right(gp[edx],s.reg(ecx,1),4,true);
        pop(0x22ac31,edi);
        pop(0x22ac32,esi);
        pop(0x22ac33,ebp);
        at(0x22ac34); gp[edx]=flags.logic(gp[edx]&7,4);
        s.set(ecx,read(0x22ac37,gp[esp]+gp[edx]*2,1),1);
        gp[edx]=read(0x22ac3a,gp[esp]+0x14);
        store(0x22ac3e,gp[edx]+3,1,s.reg(ecx,1));
        at(0x22ac41); gp[esp]=flags.plus(gp[esp],16,4);
        finish(0x22ac44,12);
    }
};
} // namespace halo2::native_model_bitmap

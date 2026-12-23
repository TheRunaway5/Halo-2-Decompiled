#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"

namespace halo2::native_model_bitmap {

// The two 2D bitmap children of 138D90. The format table and the stack
// spills remain live memory, including across callbacks and aliased reads.
template<class State> struct Fetch : Frame<State,0> {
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

    static Word signed_word(Word value) { return Bitmap<State>::signed_word(value); }

    // Bias negative values before an arithmetic shift to truncate toward
    // zero. EDX and the intermediate arithmetic flags are visible at calls.
    template<Word pc, Word mask, class Step> void bias(Step step) {
        step(pc); gp[edx]=0u-(gp[eax]>>31);
        step(pc+1); gp[edx]=flags.logic(gp[edx]&mask,4);
        step(pc+4); gp[eax]=flags.plus(gp[eax],gp[edx],4);
    }

    template<Word pc, unsigned dimension, unsigned original, class Step>
    void halve(Step step) {
        step(pc); s.set(dimension,flags.right(gp[dimension]&0xffff,1,2,true),2);
        step(pc+3); flags.minus(gp[ebx]&0xffff,gp[dimension]&0xffff,2);
        step(pc+6);
        if (flags.zf || flags.sf!=flags.of) {
            step(pc+12); gp[original]=flags.right(gp[original],1,4,true);
            step(pc+14); gp[dimension]=gp[original];
        } else {
            step(pc+8); gp[dimension]=gp[ebx];
            step(pc+10);
        }
    }

    // Advance over all preceding mip levels. Each dimension bottoms out at
    // one texel for raw pixels or four texels for block compression.
    void skip_levels() {
        at(0x138558); gp[ecx]=gp[ebx]&0xffff;
        store(0x13855b,gp[esp]+12,4,gp[ecx]);
        at(0x13855f);
        do {
            register_block(s,[&](auto step) {
                step(0x138560); gp[ecx]=signed_word(gp[eax]);
                step(0x138563); gp[esi]=signed_word(gp[edx]);
                step(0x138566); gp[ebx]=gp[ecx];
                step(0x138568); gp[ebx]=flags.product(gp[ebx],gp[esi]);
                step(0x13856b); gp[ebp]=flags.plus(gp[ebp],gp[ebx],4);
            });
            gp[ebx]=read(0x13856d,gp[esp]+16);
            register_block(s,[&](auto step) {
                halve<0x138571,eax,ecx>(step);
                halve<0x138581,edx,esi>(step);
            });
            // DEC is one observed instruction, even on a rejected write.
            const Word remaining=flags.increment(read(0x138591,gp[esp]+12),4,true);
            w(s.memory,s.observe,0x138591,gp[esp]+12,4,remaining);
            at(0x138595);
        } while (!flags.zf);
    }

    // 138510. EDI names the bitmap, AX is the signed mip level and the
    // two stack arguments supply signed x and y within that level.
    void offset() {
        at(0x138510); gp[esp]=flags.minus(gp[esp],12,4);
        s.set(ecx,read(0x138513,gp[edi]+14,1),1);
        s.set(edx,read(0x138516,gp[edi]+6,2),2);
        at(0x13851a); s.set(ecx,flags.logic(gp[ecx]&2,1),1);
        push(0x13851d,gp[ebx]);
        push(0x13851e,gp[ebp]);
        at(0x13851f); gp[ebp]=flags.logic(0,4);
        at(0x138521); s.set(ecx,flags.minus(0,gp[ecx]&255,1),1);
        push(0x138523,gp[esi]);
        at(0x138524); s.set(ebx,gp[eax],2);
        s.set(eax,read(0x138527,gp[edi]+4,2),2);
        register_block(s,[&](auto step) {
            step(0x13852b); gp[ecx]=flags.borrow(gp[ecx],gp[ecx],4);
            step(0x13852d); gp[ecx]=flags.logic(gp[ecx]&3,4);
            step(0x138530); gp[ecx]=flags.increment(gp[ecx],4,false);
        });
        store(0x138531,gp[esp]+16,4,gp[ecx]);
        s.set(ecx,read(0x138535,gp[edi]+12,2),2);
        at(0x138539); gp[esi]=flags.logic(0,4);
        at(0x13853b); flags.minus(gp[ecx]&0xffff,0xffff,2);
        at(0x13853f);
        if (!flags.zf) {
            at(0x138541); gp[ecx]=signed_word(gp[ecx]);
            gp[esi]=signed_word(read(0x138544,0x45f290+2*gp[ecx],2));
        }
        at(0x13854c); flags.logic(gp[ebx]&0xffff,2);
        at(0x13854f); gp[ecx]=signed_word(gp[esi]);
        store(0x138552,gp[esp]+20,4,gp[ecx]);
        at(0x138556);
        if (!flags.zf && flags.sf==flags.of) skip_levels();

        at(0x138597); gp[edx]=signed_word(gp[eax]);
        gp[eax]=signed_word(read(0x13859a,gp[esp]+32,2));
        at(0x13859f); gp[edx]=flags.product(gp[edx],gp[eax]);
        gp[eax]=signed_word(read(0x1385a2,gp[esp]+28,2));
        gp[ecx]=read(0x1385a7,gp[edi]+0x54);
        at(0x1385aa); gp[edx]=flags.plus(gp[edx],gp[ebp],4);
        at(0x1385ac); gp[eax]=flags.plus(gp[eax],gp[edx],4);
        gp[eax]=flags.product(gp[eax],read(0x1385ae,gp[esp]+20));
        register_block(s,[&](auto step) { bias<0x1385b3,7>(step); });
        pop(0x1385b9,esi);
        at(0x1385ba); gp[eax]=flags.right(gp[eax],3,4,true);
        pop(0x1385bd,ebp);
        at(0x1385be); gp[eax]=flags.plus(gp[eax],gp[ecx],4);
        pop(0x1385c0,ebx);
        at(0x1385c1); gp[esp]=flags.plus(gp[esp],12,4);
        finish(0x1385c4,8);
    }

    // Keep both signed divisions of the row term. Dividing width first
    // would change the block selected for widths not divisible by four.
    void block_address() {
        register_block(s,[&](auto step) {
            step(0x138c50); gp[eax]=signed_word(gp[ecx]);
            bias<0x138c53,3>(step);
            step(0x138c59); gp[eax]=flags.right(gp[eax],2,4,true);
            step(0x138c5c); gp[eax]=signed_word(gp[eax]);
            step(0x138c5f); gp[edx]=signed_word(gp[esi]);
            step(0x138c62); gp[eax]=flags.product(gp[eax],gp[edx]);
            bias<0x138c65,3>(step);
            step(0x138c6b); gp[edi]=gp[eax];
            step(0x138c6d); gp[eax]=signed_word(gp[ebx]);
            bias<0x138c70,3>(step);
            step(0x138c76); gp[eax]=flags.right(gp[eax],2,4,true);
            step(0x138c79); gp[eax]=signed_word(gp[eax]);
            step(0x138c7c); gp[edi]=flags.right(gp[edi],2,4,true);
            step(0x138c7f); gp[edi]=flags.plus(gp[edi],gp[eax],4);
            step(0x138c81); gp[eax]=signed_word(gp[ebp]);
            step(0x138c84); gp[eax]=flags.shift(gp[eax],4,4);
            bias<0x138c87,7>(step);
            step(0x138c8d); gp[eax]=flags.right(gp[eax],3,4,true);
            step(0x138c90); gp[edx]=signed_word(gp[eax]);
        });
        gp[eax]=read(0x138c93,gp[esp]+0x24);
        at(0x138c97); gp[edi]=flags.product(gp[edi],gp[edx]);
        at(0x138c9a); gp[edi]=flags.plus(gp[edi],gp[eax],4);
        gp[eax]=read(0x138c9c,gp[esp]+0x1c);
        register_block(s,[&](auto step) {
            step(0x138ca0); gp[ebx]=flags.logic(gp[ebx]&3,4);
            step(0x138ca3); gp[ecx]=flags.logic(gp[ecx]&3,4);
            step(0x138ca6); flags.minus(gp[edi],gp[eax],4);
            step(0x138ca8);
        });
        if (!flags.cf) {
            gp[edx]=read(0x138caa,gp[esp]+0x20);
            at(0x138cae); gp[edx]=flags.plus(gp[edx],gp[eax],4);
            at(0x138cb0); flags.minus(gp[edi],gp[edx],4);
            at(0x138cb2); if (flags.cf) return;
        }
        // An out-of-bounds address selects texel zero and sets a one-shot
        // diagnostic byte. The upper bound itself uses wrapping addition.
        s.set(ecx,read(0x138cb4,0x56e1fc,1),1);
        at(0x138cba); flags.logic(gp[ecx]&255,1);
        at(0x138cbc); if (flags.zf) store(0x138cbe,0x56e1fc,1,1);
        at(0x138cc5); gp[ecx]=flags.logic(0,4);
        at(0x138cc7); gp[edi]=gp[eax];
        at(0x138cc9); gp[ebx]=flags.logic(0,4);
    }

    template<Word pc> void return_sample() {
        pop(pc,esi);
        pop(pc+1,ebx);
        at(pc+2); gp[esp]=flags.plus(gp[esp],8,4);
        finish(pc+5,28);
    }
    template<Word pc> void return_block() {
        gp[eax]=read(pc,gp[esp]+0x34);
        pop(pc+4,edi);
        pop(pc+5,ebp);
        return_sample<pc+6>();
    }

    // Each decoder writes its result into the caller's last argument.
    // The three children take different register and stack arguments.
    void compressed(Child alpha_block, Child explicit_block, Child color_block) {
        gp[eax]=read(0x138c37,gp[esp]+0x28);
        push(0x138c3b,gp[ebp]);
        at(0x138c3c); gp[ebp]=flags.logic(0,4);
        at(0x138c3e); flags.minus(gp[eax]&0xffff,0xffff,2);
        push(0x138c42,gp[edi]);
        at(0x138c43);
        if (!flags.zf) {
            at(0x138c45); gp[eax]=signed_word(gp[eax]);
            gp[ebp]=signed_word(read(0x138c48,0x45f290+2*gp[eax],2));
        }
        block_address();
        gp[eax]=signed_word(read(0x138ccb,gp[esp]+0x30,2));
        at(0x138cd0); gp[eax]=flags.minus(gp[eax],14,4);
        at(0x138cd3);
        if (flags.zf) {
            push(0x138d1d,gp[ecx]);
            push(0x138d1e,gp[ebx]);
            push(0x138d1f,gp[edi]);
            at(0x138d20); gp[eax]=gp[esp]+0x40;
            push(0x138d24,0x138d29); color_block(s);
            return return_block<0x138d29>();
        }
        at(0x138cd5); gp[eax]=flags.increment(gp[eax],4,true);
        at(0x138cd6);
        if (flags.zf) {
            push(0x138d03,gp[edi]);
            at(0x138d04); gp[esi]=gp[ecx];
            at(0x138d06); gp[edi]=gp[esp]+0x38;
            push(0x138d0a,0x138d0f); explicit_block(s);
            return return_block<0x138d0f>();
        }
        at(0x138cd8); gp[eax]=flags.increment(gp[eax],4,true);
        at(0x138cd9);
        if (flags.zf) {
            push(0x138ce7,gp[ecx]);
            push(0x138ce8,gp[ebx]);
            at(0x138ce9); gp[eax]=gp[esp]+0x3c;
            push(0x138ced,gp[eax]);
            at(0x138cee); gp[ebx]=gp[edi];
            push(0x138cf0,0x138cf5); alpha_block(s);
            return return_block<0x138cf5>();
        }
        pop(0x138cdb,edi);
        pop(0x138cdc,ebp);
        pop(0x138cdd,esi);
        at(0x138cde); gp[eax]=flags.logic(0,4);
        pop(0x138ce0,ebx);
        at(0x138ce1); gp[esp]=flags.plus(gp[esp],8,4);
        finish(0x138ce4,28);
    }

    // 138C20. ECX supplies y, EDX the mip width. Raw samples use either
    // the two swizzled coordinate words from 358C0 or a linear index.
    void fetch(Child alpha_block, Child explicit_block, Child color_block, Child convert, Child sample) {
        s.set(eax,read(0x138c20,gp[esp]+28,1),1);
        at(0x138c24); gp[esp]=flags.minus(gp[esp],8,4);
        at(0x138c27); flags.logic(gp[eax]&2,1);
        push(0x138c29,gp[ebx]);
        gp[ebx]=read(0x138c2a,gp[esp]+28);
        push(0x138c2e,gp[esi]);
        at(0x138c2f); gp[esi]=gp[edx];
        at(0x138c31);
        if (!flags.zf) return compressed(alpha_block,explicit_block,color_block);
        at(0x138d37); flags.logic(gp[eax]&8,1);
        at(0x138d39);
        if (!flags.zf) {
            gp[eax]=read(0x138d3b,gp[esp]+0x24);
            at(0x138d3f); gp[edx]=gp[esp]+8;
            push(0x138d43,gp[edx]);
            push(0x138d44,gp[eax]);
            at(0x138d45); gp[edx]=gp[ebx];
            at(0x138d47); gp[eax]=gp[esi];
            push(0x138d49,0x138d4e); convert(s);
            gp[ecx]=read(0x138d4e,gp[esp]+8);
            gp[eax]=read(0x138d52,gp[esp]+12);
            gp[edx]=read(0x138d56,gp[esp]+0x28);
            at(0x138d5a); gp[eax]=flags.logic(gp[eax]|gp[ecx],4);
            gp[ecx]=read(0x138d5c,gp[esp]+0x1c);
            push(0x138d60,0x138d65); sample(s);
            return return_sample<0x138d65>();
        }
        register_block(s,[&](auto step) {
            step(0x138d6d); gp[eax]=signed_word(gp[ecx]);
            step(0x138d70); gp[ecx]=signed_word(gp[esi]);
            step(0x138d73); gp[eax]=flags.product(gp[eax],gp[ecx]);
        });
        gp[ecx]=read(0x138d76,gp[esp]+0x1c);
        at(0x138d7a); gp[edx]=signed_word(gp[ebx]);
        at(0x138d7d); gp[eax]=flags.plus(gp[eax],gp[edx],4);
        gp[edx]=read(0x138d7f,gp[esp]+0x28);
        push(0x138d83,0x138d88); sample(s);
        return_sample<0x138d88>();
    }
};

} // namespace halo2::native_model_bitmap

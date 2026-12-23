#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_register_block.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"

namespace halo2::native_effect_vectors {
using namespace native_tu15_contact;
using native_tu15_leaves::ordered_add_ss;
using native_tu15_leaves::ordered_mul_ss;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

template<class State> struct Effect : Frame<State,0> {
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
    using Spill=Word (*)(long double,std::uint16_t&);
    decltype(WorldState::xmm)& x=s.xmm;
    decltype(WorldState::fp)& fp=s.fp;

    // 178020 propagates two words down the particle system tree. Read the
    // second word after writing the first, and the sibling after the child's
    // return. The argument and record can alias, including through a callback.
    void propagate(Child descend) {
        push(0x178020,gp[esi]);
        gp[esi]=read(0x178021,gp[ecx]+0x40);
        at(0x178024); flags.minus(gp[esi],~0u,4);
        push(0x178027,gp[edi]);
        gp[edi]=read(0x178028,gp[esp]+12);
        gp[eax]=read(0x17802c,gp[edi]);
        store(0x17802e,gp[ecx]+28,4,gp[eax]);
        gp[edx]=read(0x178031,gp[edi]+4);
        store(0x178034,gp[ecx]+32,4,gp[edx]);
        at(0x178037);
        if (!flags.zf) {
            at(0x178039);
            do {
                gp[eax]=read(0x178040,0x51df74);
                gp[edx]=read(0x178045,gp[eax]+0x44);
                register_block(s,[&](auto visit) {
                    visit(0x178048); gp[esi]=flags.logic(gp[esi]&0xffff,4);
                    visit(0x17804e); gp[esi]=flags.product(gp[esi],0x54);
                    visit(0x178051); gp[esi]=flags.plus(gp[esi],gp[edx],4);
                });
                push(0x178053,gp[edi]);
                at(0x178054); gp[ecx]=gp[esi];
                push(0x178056,0x17805b); descend(s);
                gp[esi]=read(0x17805b,gp[esi]+0x38);
                at(0x17805e); flags.minus(gp[esi],~0u,4);
                at(0x178061);
            } while (!flags.zf);
        }
        pop(0x178063,edi);
        pop(0x178064,esi);
        finish(0x178065,4);
    }

    static Word signed16(Word value) {
        return Word(std::bit_cast<std::int16_t>(std::uint16_t(value)));
    }
    __m128 scalar(Word site,Word address) { return _mm_set_ss(f(read(site,address))); }
    __m128 local(Word site,Word offset) { return scalar(site,gp[esp]+offset); }
    void save(Word site,Word offset,unsigned lane) {
        store(site,gp[esp]+offset,4,u(_mm_cvtss_f32(x[lane])));
    }

    // 17CF31 uses a 52-byte scale/basis/translation returned by 17DD50.
    // Only the point gets the scale and translation. The axis is rotated
    // with the same columns. Retain both spills and the original order of
    // the z, y and x terms (including their destination NaN payloads).
    void transform(Child fetch) {
        at(0x17cf31); gp[ecx]=gp[esp]+0x4c;
        at(0x17cf35); gp[edx]=gp[esi];
        push(0x17cf37,0x17cf3c); fetch(s);
        x[0]=local(0x17cf3c,0x4c);
        const auto one=scalar(0x17cf42,0x46a0d0);
        flags.scalar_compare(x[0],one,true);
        x[2]=scalar(0x17cf49,gp[edi]+0x30);
        x[6]=scalar(0x17cf4e,gp[edi]+0x38);
        x[5]=scalar(0x17cf53,gp[edi]+0x34);
        at(0x17cf58); s.set(eax,flags.bits()|2u,1,8);
        at(0x17cf59); flags.logic(s.reg(eax,1,8)&0x44,1);
        save(0x17cf5c,0x18,2);
        save(0x17cf62,0x14,6);
        at(0x17cf68);
        if (flags.pf) {
            register_block(s,[&](auto visit) {
                visit(0x17cf6a); x[1]=x[0];
                visit(0x17cf6d); x[1]=ordered_mul_ss(x[1],x[2]);
                visit(0x17cf71); x[2]=x[1];
                visit(0x17cf74); x[1]=x[0];
                visit(0x17cf77); x[0]=ordered_mul_ss(x[0],x[6]);
                visit(0x17cf7b); x[1]=ordered_mul_ss(x[1],x[5]);
                visit(0x17cf7f); x[6]=x[0];
            });
            save(0x17cf82,0x18,2);
            at(0x17cf88); x[5]=x[1];
            save(0x17cf8b,0x14,6);
        }

        x[0]=local(0x17cf91,0x68);
        x[3]=local(0x17cf97,0x5c);
        register_block(s,[&](auto visit) {
            visit(0x17cf9d); x[1]=x[0];
            visit(0x17cfa0); x[1]=ordered_mul_ss(x[1],x[6]);
            visit(0x17cfa4); x[4]=x[3];
            visit(0x17cfa7); x[4]=ordered_mul_ss(x[4],x[5]);
            visit(0x17cfab); x[1]=ordered_add_ss(x[1],x[4]);
        });
        x[4]=local(0x17cfaf,0x50);
        at(0x17cfb5); x[7]=x[4];
        at(0x17cfb8); x[7]=ordered_mul_ss(x[7],x[2]);
        at(0x17cfbc); x[1]=ordered_add_ss(x[1],x[7]);
        x[1]=ordered_add_ss(x[1],local(0x17cfc0,0x74));
        save(0x17cfc6,0x40,1);
        x[1]=local(0x17cfcc,0x6c);
        at(0x17cfd2); x[7]=x[1];
        at(0x17cfd5); x[7]=ordered_mul_ss(x[7],x[6]);
        x[6]=local(0x17cfd9,0x60);
        at(0x17cfdf); x[6]=ordered_mul_ss(x[6],x[5]);
        at(0x17cfe3); x[7]=ordered_add_ss(x[7],x[6]);
        x[6]=local(0x17cfe7,0x54);
        at(0x17cfed); x[6]=ordered_mul_ss(x[6],x[2]);
        x[2]=local(0x17cff1,0x70);
        at(0x17cff7); x[7]=ordered_add_ss(x[7],x[6]);
        x[7]=ordered_add_ss(x[7],local(0x17cffb,0x78));
        save(0x17d001,0x44,7);
        x[7]=local(0x17d007,0x64);
        at(0x17d00d); x[7]=ordered_mul_ss(x[7],x[5]);
        x[5]=local(0x17d011,0x58);
        x[5]=ordered_mul_ss(x[5],local(0x17d017,0x18));
        at(0x17d01d); x[6]=x[2];
        x[6]=ordered_mul_ss(x[6],local(0x17d020,0x14));
        at(0x17d026); x[6]=ordered_add_ss(x[6],x[7]);
        x[7]=scalar(0x17d02a,gp[edi]+0x14);
        at(0x17d02f); x[0]=ordered_mul_ss(x[0],x[7]);
        at(0x17d033); x[6]=ordered_add_ss(x[6],x[5]);
        x[6]=ordered_add_ss(x[6],local(0x17d037,0x7c));
        x[5]=scalar(0x17d03d,gp[edi]+12);
        save(0x17d042,0x48,6);
        x[6]=scalar(0x17d048,gp[edi]+16);
        register_block(s,[&](auto visit) {
            visit(0x17d04d); x[3]=ordered_mul_ss(x[3],x[6]);
            visit(0x17d051); x[0]=ordered_add_ss(x[0],x[3]);
            visit(0x17d055); x[4]=ordered_mul_ss(x[4],x[5]);
            visit(0x17d059); x[0]=ordered_add_ss(x[0],x[4]);
        });
        save(0x17d05d,0x34,0);
        rotate_row(1,0x60,0x17d063,0x17d069,0x17d06d,0x17d071,0x17d075,0x17d07b,0x17d07f);
        rotate_row(2,0x64,0x17d083,0x17d089,0x17d08d,0x17d091,0x17d095,0x17d09b,0x17d09f);
        save(0x17d0a3,0x38,1);
        save(0x17d0a9,0x3c,2);
        at(0x17d0af);
    }

    void rotate_row(unsigned lane,Word offset,Word load_y,Word mul_y,Word mul_z,
                    Word add_y,Word load_x,Word mul_x,Word add_x) {
        x[0]=local(load_y,offset);
        at(mul_y); x[0]=ordered_mul_ss(x[0],x[6]);
        at(mul_z); x[lane]=ordered_mul_ss(x[lane],x[7]);
        at(add_y); x[lane]=ordered_add_ss(x[lane],x[0]);
        x[0]=local(load_x,offset-12);
        at(mul_x); x[0]=ordered_mul_ss(x[0],x[5]);
        at(add_x); x[lane]=ordered_add_ss(x[lane],x[0]);
    }

    void direct_pair() {
        at(0x17d0b1); gp[edx]=gp[edi]+0x30;
        gp[eax]=read(0x17d0b4,gp[edx]);
        gp[ecx]=read(0x17d0b6,gp[edx]+4);
        gp[edx]=read(0x17d0b9,gp[edx]+8);
        at(0x17d0bc); gp[edi]=flags.plus(gp[edi],12,4);
        store(0x17d0bf,gp[esp]+0x40,4,gp[eax]);
        gp[eax]=read(0x17d0c3,gp[edi]);
        store(0x17d0c5,gp[esp]+0x44,4,gp[ecx]);
        gp[ecx]=read(0x17d0c9,gp[edi]+4);
        store(0x17d0cc,gp[esp]+0x48,4,gp[edx]);
        gp[edx]=read(0x17d0d0,gp[edi]+8);
        store(0x17d0d3,gp[esp]+0x34,4,gp[eax]);
        store(0x17d0d7,gp[esp]+0x38,4,gp[ecx]);
        store(0x17d0db,gp[esp]+0x3c,4,gp[edx]);
    }

    void square(Word site,Word offset) {
        const auto value=ext(f(read(site,gp[esp]+offset)));
        fp.st(0)=mul(fp.st(0),value);
    }
    void sum(Word site) {
        at(site); fp.st(1)=add(fp.st(1),fp.st(0)); fp.pop();
    }

    // 148E20 writes the three inputs. Compare the extended magnitude with
    // epsilon, but divide by the single-precision spill. For short vectors
    // use the original components. FST also updates the guest C1 bit.
    void normalize(Child resolve,Spill spill32) {
        gp[eax]=read(0x17d0df,gp[ebx]+16);
        gp[ecx]=read(0x17d0e2,gp[ebx]+12);
        gp[edi]=read(0x17d0e5,0x4f3cd8);
        push(0x17d0eb,gp[eax]);
        push(0x17d0ec,gp[ecx]);
        at(0x17d0ed); gp[eax]=gp[esp]+0x30;
        at(0x17d0f1); gp[ecx]=gp[esp]+0x3c;
        push(0x17d0f5,0x17d0fa); resolve(s);
        fp.push(ext(f(read(0x17d0fa,gp[esp]+0x30))));
        square(0x17d0fe,0x30);
        x[1]=local(0x17d102,0x30);
        fp.push(ext(f(read(0x17d108,gp[esp]+0x2c))));
        x[2]=local(0x17d10c,0x2c);
        square(0x17d112,0x2c);
        sum(0x17d116);
        fp.push(ext(f(read(0x17d118,gp[esp]+0x28))));
        square(0x17d11c,0x28);
        sum(0x17d120);
        at(0x17d122); fp.st(0)=root(fp.st(0));
        at(0x17d124);
        w(s.memory,s.observe,0x17d124,gp[esp]+0x1c,4,spill32(fp.st(0),fp.status));
        at(0x17d128); fp.st(0)=std::fabs(fp.st(0));
        fp.push(ext(f(read(0x17d12a,0x46a0ec))));
        at(0x17d130); s.compare_and_pop(fp.st(1));
        at(0x17d132); fp.pop();
        at(0x17d134);
        if (!flags.cf && !flags.zf) {
            x[3]=local(0x17d157,0x28);
            return;
        }
        x[0]=scalar(0x17d136,0x46a0d0);
        x[0]=_mm_div_ss(x[0],local(0x17d13e,0x1c));
        at(0x17d144); x[3]=x[0];
        x[3]=ordered_mul_ss(x[3],local(0x17d147,0x28));
        at(0x17d14d); x[2]=ordered_mul_ss(x[2],x[0]);
        at(0x17d151); x[1]=ordered_mul_ss(x[1],x[0]);
        at(0x17d155);
    }

    // Reload the object for each link. 17DCE0 and B98B0 may both advance
    // the cursor or change the association while the outer loop is active.
    void publish(Child apply) {
        gp[eax]=read(0x17d15d,gp[esi]+0x48);
        x[0]=scalar(0x17d160,gp[ebx]+8);
        x[0]=ordered_mul_ss(x[0],scalar(0x17d165,gp[ebp]+0x14));
        at(0x17d16a); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0x17d16f); gp[edx]=gp[eax]*3;
        gp[eax]=read(0x17d172,0x4ecbd0);
        gp[ecx]=read(0x17d177,gp[eax]+0x44);
        gp[eax]=read(0x17d17a,gp[ecx]+gp[edx]*4+8);
        gp[edx]=read(0x17d17e,gp[esi]+0x50);
        store(0x17d181,gp[eax]+0xc8,4,gp[edx]);
        gp[ecx]=read(0x17d187,gp[esi]+0x4c);
        store(0x17d18a,gp[eax]+0xc4,4,gp[ecx]);
        s.set(edx,read(0x17d190,gp[esi]+0x54,2),2,0);
        push(0x17d194,0);
        store(0x17d196,gp[eax]+0xc2,2,s.reg(edx,2,0));
        gp[edx]=read(0x17d19d,gp[esi]+0x48);
        at(0x17d1a0); gp[eax]=gp[esp]+0x2c;
        push(0x17d1a4,gp[eax]);
        at(0x17d1a5); gp[ecx]=gp[esp]+0x48;
        push(0x17d1a9,gp[ecx]);
        push(0x17d1aa,~0u);
        register_block(s,[&](auto visit) {
            visit(0x17d1ac); x[4]=x[0];
            visit(0x17d1af); x[4]=ordered_mul_ss(x[4],x[3]);
            visit(0x17d1b3); x[2]=ordered_mul_ss(x[2],x[0]);
            visit(0x17d1b7); x[1]=ordered_mul_ss(x[1],x[0]);
        });
        push(0x17d1bb,gp[edx]);
        save(0x17d1bc,0x3c,4);
        save(0x17d1c2,0x40,2);
        save(0x17d1c8,0x44,1);
        push(0x17d1ce,0x17d1d3); apply(s);
        gp[eax]=read(0x17d1d3,gp[esp]+12);
        gp[edx]=read(0x17d1d7,gp[esp]+0x20);
        at(0x17d1db);
    }

    bool next_location(Child advance) {
        at(0x17ced3); flags.minus(gp[eax],~0u,4);
        at(0x17ced6);
        if (flags.zf) return false;
        gp[ecx]=read(0x17cedc,0x4f7208);
        gp[edi]=read(0x17cee2,gp[ecx]+0x44);
        register_block(s,[&](auto visit) {
            visit(0x17cee5); gp[eax]=flags.logic(gp[eax]&0xffff,4);
            visit(0x17ceea); gp[eax]=flags.product(gp[eax],0x3c);
            visit(0x17ceed); gp[eax]=flags.plus(gp[eax],gp[edi],4);
            visit(0x17ceef); gp[edi]=gp[eax];
        });
        gp[eax]=read(0x17cef1,gp[edi]+4);
        store(0x17cef4,gp[esp]+12,4,gp[eax]);
        s.set(eax,read(0x17cef8,gp[edi]+2,2),2,0);
        at(0x17cefc); flags.minus(s.reg(eax,2,0),0xffff,2);
        at(0x17cf00);
        if (!flags.zf) {
            at(0x17cf02); flags.logic(s.reg(eax,1,8),1);
            at(0x17cf04);
            if (flags.sf) {
                push(0x17cf06,0);
                at(0x17cf08); gp[ecx]=gp[esp]+16;
                push(0x17cf0c,gp[ecx]);
                push(0x17cf0d,gp[esi]);
                push(0x17cf0e,0x17cf13); advance(s);
                gp[edx]=read(0x17cf13,gp[esp]+0x20);
                at(0x17cf17); gp[edi]=gp[eax];
            }
        }
        at(0x17cf19); flags.logic(gp[edi],4);
        at(0x17cf1b);
        return !flags.zf;
    }

    void locations(Child advance,Child fetch,Child resolve,Child apply,Spill spill32) {
        gp[ebx]=read(0x17ceb0,gp[edx]+0x2c);
        gp[edi]=read(0x17ceb3,gp[esp]+16);
        s.set(eax,read(0x17ceb7,gp[ebx]+gp[edi]+4,2),2,0);
        at(0x17cebc); gp[ebx]=flags.plus(gp[ebx],gp[edi],4);
        at(0x17cebe); flags.minus(s.reg(eax,2,0),0xffff,2);
        at(0x17cec2);
        if (flags.zf) return;
        at(0x17cec8); gp[ecx]=signed16(gp[eax]);
        gp[eax]=read(0x17cecb,gp[esi]+gp[ecx]*4+0x7c);
        store(0x17cecf,gp[esp]+12,4,gp[eax]);
        while (next_location(advance)) {
            at(0x17cf21); gp[eax]=flags.logic(0,4);
            s.set(eax,read(0x17cf23,gp[edi]+2,2),2,0);
            at(0x17cf27); flags.minus(s.reg(eax,2,0),0xffff,2);
            at(0x17cf2b);
            if (flags.zf) direct_pair();
            else transform(fetch);
            normalize(resolve,spill32);
            publish(apply);
        }
    }

    // The definition owns a block of 20-byte elements. Reread the block
    // pointer and count on each iteration, as well as the two loop locals.
    void elements(Child advance,Child fetch,Child resolve,Child apply,Spill spill32) {
        gp[edi]=read(0x17ce7c,0x4ecbd0);
        gp[edi]=read(0x17ce82,gp[edi]+0x44);
        at(0x17ce85); gp[eax]*=3;
        gp[eax]=read(0x17ce88,gp[edi]+gp[eax]*4+8);
        gp[eax]=read(0x17ce8c,gp[eax]);
        at(0x17ce8e); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0x17ce93); gp[eax]=flags.shift(gp[eax],4,4);
        gp[ebp]=read(0x17ce96,gp[eax]+gp[ecx]+8);
        gp[ecx]=read(0x17ce9a,gp[edx]+0x28);
        at(0x17ce9d); gp[eax]=flags.logic(0,4);
        at(0x17ce9f); flags.minus(gp[ecx],gp[eax],4);
        store(0x17cea1,gp[esp]+0x24,4,gp[eax]);
        at(0x17cea5);
        if (flags.zf || flags.sf!=flags.of) return;
        store(0x17ceab,gp[esp]+16,4,gp[eax]);
        at(0x17ceaf);
        do {
            locations(advance,fetch,resolve,apply,spill32);
            gp[eax]=read(0x17d1e0,gp[esp]+0x24);
            gp[edi]=read(0x17d1e4,gp[esp]+16);
            gp[ecx]=read(0x17d1e8,gp[edx]+0x28);
            at(0x17d1eb); gp[eax]=flags.increment(gp[eax],4,false);
            at(0x17d1ec); gp[edi]=flags.plus(gp[edi],20,4);
            at(0x17d1ef); flags.minus(gp[eax],gp[ecx],4);
            store(0x17d1f1,gp[esp]+0x24,4,gp[eax]);
            store(0x17d1f5,gp[esp]+16,4,gp[edi]);
            at(0x17d1f9);
        } while (flags.sf!=flags.of);
    }

    void update(Child advance,Child fetch,Child resolve,Child apply,Spill spill32) {
        at(0x17ce40); gp[esp]=flags.minus(gp[esp],0x74,4);
        gp[edx]=signed16(read(0x17ce43,gp[esi]+0x5c,2));
        gp[eax]=read(0x17ce47,gp[esi]+4);
        at(0x17ce4a); gp[edx]=flags.product(gp[edx],0x38);
        gp[ecx]=read(0x17ce4d,0x4f0414);
        at(0x17ce53); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0x17ce58); gp[eax]=flags.shift(gp[eax],4,4);
        gp[eax]=read(0x17ce5b,gp[eax]+gp[ecx]+8);
        push(0x17ce5f,gp[ebx]);
        gp[ebx]=read(0x17ce60,gp[eax]+0x18);
        gp[eax]=read(0x17ce63,gp[esi]+0x48);
        at(0x17ce66); gp[edx]=flags.plus(gp[edx],gp[ebx],4);
        at(0x17ce68); flags.minus(gp[eax],~0u,4);
        store(0x17ce6b,gp[esp]+0x18,4,gp[edx]);
        at(0x17ce6f);
        if (!flags.zf) {
            at(0x17ce75); gp[eax]=flags.logic(gp[eax]&0xffff,4);
            push(0x17ce7a,gp[ebp]);
            push(0x17ce7b,gp[edi]);
            elements(advance,fetch,resolve,apply,spill32);
            pop(0x17d1ff,edi);
            pop(0x17d200,ebp);
        }
        pop(0x17d201,ebx);
        at(0x17d202); gp[esp]=flags.plus(gp[esp],0x74,4);
        finish(0x17d205,0);
    }
};
} // namespace halo2::native_effect_vectors

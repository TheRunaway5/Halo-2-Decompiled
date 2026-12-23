#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"
#include "physics/runtime/native_tu15_register_block.hpp"

namespace halo2::native_packed_triangle {
using namespace native_tu15_contact;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_add_ss;
enum Register : unsigned { eax,ecx,edx,ebx,esp,ebp,esi,edi };

// D5700 selects stream 0x30 starting at slot 3, decodes three signed
// 11:11:10 words and interpolates the components at two caller weights.
// Keep the ordered multiply/add pairs, including the different order used
// for the first coordinate and its earlier store to the output.
template<class State> struct Triangle : Frame<State,0> {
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
    decltype(WorldState::xmm)& x=s.xmm;

    __m128 scalar(Word site, Word address) {
        return _mm_set_ss(f(read(site,address)));
    }
    void save(Word site, Word address, unsigned lane) {
        store(site,address,4,u(_mm_cvtss_f32(x[lane])));
    }
    void convert(unsigned lane, unsigned field) {
        x[lane]=_mm_cvtsi32_ss(x[lane],std::bit_cast<std::int32_t>(gp[field]));
    }
    void scale(unsigned lane, unsigned by) { x[lane]=ordered_mul_ss(x[lane],x[by]); }
    void add(unsigned lane, unsigned other) { x[lane]=ordered_add_ss(x[lane],x[other]); }
    void next_field() { gp[eax]=flags.right(gp[eax],11,4,false); }
    void signed11(unsigned field) { gp[field]=flags.shift(gp[field],21,4); }
    void signed10() { gp[eax]=flags.shift(gp[eax],22,4); }

    bool select_stream() {
        gp[ebp]=read(0xd5704,gp[esp]+20);
        gp[edx]=read(0xd5708,gp[ebp]+0x38);
        at(0xd570b); gp[ecx]=3;
        at(0xd5710); s.set(eax,flags.logic(0,1),1);
        at(0xd5712); flags.minus(gp[edx],gp[ecx],4);
        at(0xd5714); if (flags.zf || flags.sf!=flags.of) return false;

        gp[eax]=read(0xd571a,gp[ebp]+0x3c);
        at(0xd571d); gp[eax]=flags.plus(gp[eax],3*32,4);
        push(0xd5720,gp[edi]);
        // No match uses the final descriptor the scan inspected.
        do {
            flags.minus(read(0xd5721,gp[eax],1),0x30,1);
            at(0xd5724); gp[edi]=gp[eax];
            at(0xd5726); if (flags.zf) break;
            at(0xd5728); gp[ecx]=flags.increment(gp[ecx],4,false);
            at(0xd5729); gp[eax]=flags.plus(gp[eax],32,4);
            at(0xd572c); flags.minus(gp[ecx],gp[edx],4);
            at(0xd572e);
        } while (flags.sf!=flags.of);
        gp[edx]=read(0xd5730,gp[edi]+12);
        gp[ecx]=read(0xd5733,gp[ebp]+0x24);
        return true;
    }

    template<Word start> void first_field(Word offset) {
        register_block(s,[&](auto step) {
            step(start); gp[edi]=gp[eax];
            step(start+2); next_field();
            step(start+5); signed11(edi);
            if constexpr (start==0xd5788) { step(start+8); signed10(); }
            constexpr Word cvt=start+(start==0xd5788 ? 11 : 8);
            step(cvt); convert(0,edi);
            step(cvt+4); scale(0,2);
            step(cvt+8); add(0,3);
            step(cvt+12); scale(0,7);
        });
        save(start==0xd5788 ? 0xd57a3 : 0xd5782,gp[esp]+offset,0);
    }

    void decode() {
        x[3]=scalar(0xd5736,0x46a0d0);
        x[2]=scalar(0xd573e,0x46a25c);
        x[7]=scalar(0xd5746,0x46a24c);
        x[1]=scalar(0xd574e,0x46a258);
        x[6]=scalar(0xd5756,0x46a248);

        at(0xd575e); gp[eax]=3*gp[ebx];
        at(0xd5761); gp[ecx]+=2*gp[eax];
        gp[eax]=read(0xd5764,gp[ecx],2);
        gp[eax]=read(0xd5767,gp[edx]+4*gp[eax]);
        first_field<0xd576a>(8);
        first_field<0xd5788>(12);
        at(0xd57a9); convert(0,eax);

        // The remaining indices are read before the last component is
        // published. A caller may place them on top of this frame.
        gp[eax]=read(0xd57ad,gp[ecx]+2,2);
        gp[eax]=read(0xd57b1,gp[edx]+4*gp[eax]);
        gp[ecx]=read(0xd57b4,gp[ecx]+4,2);
        register_block(s,[&](auto step) {
            step(0xd57b8); scale(0,1);
            step(0xd57bc); gp[edi]=gp[eax];
            step(0xd57be); add(0,3);
            step(0xd57c2); scale(0,6);
            step(0xd57c6); next_field();
        });
        save(0xd57c9,gp[esp]+16,0);
        register_block(s,[&](auto step) {
            step(0xd57cf); signed11(edi);
            step(0xd57d2); convert(0,edi);
            step(0xd57d6); gp[edi]=gp[eax];
            step(0xd57d8); next_field();
            step(0xd57db); signed10();
            step(0xd57de); convert(5,eax);
        });

        gp[eax]=read(0xd57e2,gp[edx]+4*gp[ecx]);
        register_block(s,[&](auto step) {
            step(0xd57e5); gp[edx]=gp[eax];
            step(0xd57e7); scale(5,1);
            step(0xd57eb); next_field();
            step(0xd57ee); scale(0,2);
            step(0xd57f2); gp[ecx]=gp[eax];
            step(0xd57f4); signed11(edi);
            step(0xd57f7); add(5,3);
            step(0xd57fb); scale(5,6);
            step(0xd57ff); signed11(edx);
            step(0xd5802); signed11(ecx);
            step(0xd5805); next_field();
            step(0xd5808); convert(4,edi);
            step(0xd580c); scale(4,2);
            step(0xd5810); convert(6,edx);
            step(0xd5814); scale(6,2);
            step(0xd5818); convert(1,ecx);
            step(0xd581c); scale(1,2);
            step(0xd5820); signed10();
            step(0xd5823); add(0,3);
            step(0xd5827); add(6,3);
            step(0xd582b); convert(2,eax);
        });
        x[2]=ordered_mul_ss(x[2],scalar(0xd582f,0x46a258));
        register_block(s,[&](auto step) {
            step(0xd5837); scale(0,7);
            step(0xd583b); add(4,3);
            step(0xd583f); scale(6,7);
            step(0xd5843); add(1,3);
            step(0xd5847); add(2,3);
        });
        x[3]=scalar(0xd584b,gp[esp]+8);
        x[2]=ordered_mul_ss(x[2],scalar(0xd5851,0x46a248));
        at(0xd5859); scale(4,7);
        at(0xd585d); scale(1,7);
    }

    void blend() {
        x[7]=scalar(0xd5861,gp[esp]+32);
        at(0xd5867); x[0]=_mm_sub_ss(x[0],x[3]);
        x[0]=ordered_mul_ss(x[0],scalar(0xd586b,gp[esp]+28));
        register_block(s,[&](auto step) {
            step(0xd5871); x[6]=_mm_sub_ss(x[6],x[3]);
            step(0xd5875); scale(6,7);
            step(0xd5879); add(0,6);
            step(0xd587d); add(0,3);
        });
        x[3]=scalar(0xd5881,gp[esp]+28);
        save(0xd5887,gp[esi],0);

        x[0]=scalar(0xd588b,gp[esp]+12);
        register_block(s,[&](auto step) {
            step(0xd5891); x[1]=_mm_sub_ss(x[1],x[0]);
            step(0xd5895); x[4]=_mm_sub_ss(x[4],x[0]);
            step(0xd5899); scale(1,7);
            step(0xd589d); scale(4,3);
            step(0xd58a1); add(1,4);
            step(0xd58a5); add(1,0);
        });
        x[0]=scalar(0xd58a9,gp[esp]+16);
        register_block(s,[&](auto step) {
            step(0xd58af); x[2]=_mm_sub_ss(x[2],x[0]);
            step(0xd58b3); scale(2,7);
            step(0xd58b7); x[5]=_mm_sub_ss(x[5],x[0]);
            step(0xd58bb); scale(5,3);
            step(0xd58bf); add(2,5);
            step(0xd58c3); add(2,0);
        });
        save(0xd58c7,gp[esi]+4,1);
        save(0xd58cc,gp[esi]+8,2);
    }

    void interpolate() {
        at(0xd5700); gp[esp]=flags.minus(gp[esp],12,4);
        push(0xd5703,gp[ebp]);
        if (select_stream()) {
            decode();
            blend();
            at(0xd58d1); s.set(eax,1,1);
            pop(0xd58d3,edi);
        }
        pop(0xd58d4,ebp);
        at(0xd58d5); gp[esp]=flags.plus(gp[esp],12,4);
        finish(0xd58d8,12);
    }
};
} // namespace halo2::native_packed_triangle

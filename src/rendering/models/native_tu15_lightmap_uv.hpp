#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"

namespace halo2::native_model_bitmap {

// D5300 resolves a triangle in the lightmap stream at descriptor +0x20.
// EBX and EDI are separate output pointers. Both paths publish provisional
// coordinates, then reload and bound them using the actual caller memory.
template<class State> struct LightmapUV : Frame<State,0> {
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

    __m128 scalar(Word site,Word address) {
        return _mm_set_ss(f(read(site,address)));
    }
    void save(Word site,Word address,unsigned lane) {
        store(site,address,4,u(_mm_cvtss_f32(x[lane])));
    }
    Word component(Word site,Word address) {
        return Bitmap<State>::signed_word(read(site,address,2));
    }
    void convert(unsigned lane,unsigned source) {
        x[lane]=_mm_cvtsi32_ss(x[lane],std::bit_cast<std::int32_t>(gp[source]));
    }
    void scale(unsigned lane,unsigned by) {
        x[lane]=native_tu15_leaves::ordered_mul_ss(x[lane],x[by]);
    }
    void add(unsigned lane,unsigned other) {
        x[lane]=native_tu15_leaves::ordered_add_ss(x[lane],x[other]);
    }

    bool float_stream() {
        gp[edx]=read(0xd5300,gp[ecx]+0x3c);
        gp[ecx]=read(0xd5303,gp[ecx]+0x24);
        at(0xd5306); gp[edx]=flags.plus(gp[edx],32,4);
        at(0xd5309); gp[eax]*=3;
        at(0xd530c); gp[ecx]+=2*gp[eax];
        gp[eax]=read(0xd530f,gp[edx]+12);
        push(0xd5312,gp[esi]);
        gp[eax]=flags.plus(gp[eax],read(0xd5313,gp[edx]+8),4);
        flags.minus(read(0xd5316,gp[edx],1),0x18,1);
        gp[esi]=read(0xd5319,gp[ecx]+2,2);
        gp[edx]=read(0xd531d,gp[ecx],2);
        gp[ecx]=read(0xd5320,gp[ecx]+4,2);
        at(0xd5324); return flags.zf;
    }

    // The U sum starts with the third vertex's term. V starts with the
    // second vertex's term, and its loads may see the preceding U store.
    void floats() {
        x[0]=scalar(0xd5326,gp[eax]+8*gp[edx]);
        x[3]=scalar(0xd532b,gp[eax]+8*gp[ecx]);
        x[4]=scalar(0xd5330,gp[eax]+8*gp[esi]);
        x[2]=scalar(0xd5335,gp[esp]+8);
        x[1]=scalar(0xd533b,gp[esp]+12);
        register_block(s,[&](auto step) {
            step(0xd5341); x[3]=_mm_sub_ss(x[3],x[0]);
            step(0xd5345); gp[edx]=gp[eax]+8*gp[edx];
            step(0xd5348); gp[esi]=gp[eax]+8*gp[esi];
            step(0xd534b); scale(3,1);
            step(0xd534f); gp[eax]+=8*gp[ecx];
            step(0xd5352); x[4]=_mm_sub_ss(x[4],x[0]);
            step(0xd5356); scale(4,2);
            step(0xd535a); add(3,4);
            step(0xd535e); add(3,0);
        });
        save(0xd5362,gp[ebx],3);
        x[0]=scalar(0xd5366,gp[edx]+4);
        x[3]=scalar(0xd536b,gp[esi]+4);
        at(0xd5370); x[3]=_mm_sub_ss(x[3],x[0]);
        at(0xd5374); scale(3,2);
        x[2]=scalar(0xd5378,gp[eax]+4);
        register_block(s,[&](auto step) {
            step(0xd537d); x[2]=_mm_sub_ss(x[2],x[0]);
            step(0xd5381); scale(2,1);
            step(0xd5385); add(3,2);
            step(0xd5389); add(3,0);
        });
        save(0xd538d,gp[edi],3);
        at(0xd5391);
    }

    // Every other stream uses signed word pairs. Each coordinate is
    // converted, doubled, biased by one, then multiplied by 1/65535.
    // CVTSI2SS preserves the destination register's upper lanes.
    void decode_packed() {
        x[6]=scalar(0xd5396,0x46a11c);
        x[7]=scalar(0xd539e,0x46a0d0);
        x[1]=scalar(0xd53a6,0x46a160);
        at(0xd53ae); gp[edx]=gp[eax]+4*gp[edx];
        at(0xd53b1); gp[esi]=gp[eax]+4*gp[esi];
        at(0xd53b4); gp[eax]+=4*gp[ecx];
        gp[ecx]=component(0xd53b7,gp[edx]);
        gp[edx]=component(0xd53ba,gp[edx]+2);
        at(0xd53be); convert(4,ecx);
        gp[ecx]=component(0xd53c2,gp[esi]);
        at(0xd53c5); convert(5,edx);
        gp[edx]=component(0xd53c9,gp[esi]+2);
        at(0xd53cd); convert(2,ecx);
        gp[ecx]=component(0xd53d1,gp[eax]);
        at(0xd53d4); scale(2,6);
        at(0xd53d8); convert(3,edx);
        gp[edx]=component(0xd53dc,gp[eax]+2);
        register_block(s,[&](auto step) {
            step(0xd53e0); scale(3,6);
            step(0xd53e4); scale(4,6);
            step(0xd53e8); scale(5,6);
            step(0xd53ec); add(2,7);
            step(0xd53f0); scale(2,1);
            step(0xd53f4); add(3,7);
            step(0xd53f8); scale(3,1);
            step(0xd53fc); convert(0,ecx);
            step(0xd5400); scale(0,6);
            step(0xd5404); add(0,7);
            step(0xd5408); scale(0,1);
            step(0xd540c); add(4,7);
            step(0xd5410); scale(4,1);
            step(0xd5414); add(5,7);
            step(0xd5418); scale(5,1);
            step(0xd541c); convert(1,edx);
            step(0xd5420); scale(1,6);
        });
        x[6]=scalar(0xd5424,gp[esp]+12);
        at(0xd542a); add(1,7);
        x[1]=native_tu15_leaves::ordered_mul_ss(x[1],scalar(0xd542e,0x46a160));
    }

    void blend_packed() {
        x[7]=scalar(0xd5436,gp[esp]+8);
        register_block(s,[&](auto step) {
            step(0xd543c); x[0]=_mm_sub_ss(x[0],x[4]);
            step(0xd5440); x[1]=_mm_sub_ss(x[1],x[5]);
            step(0xd5444); scale(0,6);
            step(0xd5448); x[2]=_mm_sub_ss(x[2],x[4]);
            step(0xd544c); scale(2,7);
            step(0xd5450); scale(1,6);
            step(0xd5454); x[3]=_mm_sub_ss(x[3],x[5]);
            step(0xd5458); add(0,2);
            step(0xd545c); scale(3,7);
            step(0xd5460); add(0,4);
            step(0xd5464); add(1,3);
        });
        save(0xd5468,gp[ebx],0);
        at(0xd546c); add(1,5);
        save(0xd5470,gp[edi],1);
    }

    void upper_bound(Word site,unsigned output) {
        x[0]=scalar(site,gp[output]);
        at(site+4); flags.scalar_compare(x[0],x[2],false);
        at(site+7); x[0]=x[2];
        at(site+10);
        if (flags.cf || flags.zf) x[0]=scalar(site+12,gp[output]);
    }

    // The original COMISS/JBE paths retain unordered values. A lower
    // bound on V has its own return, leaving the U result in XMM0.
    void clamp_outputs() {
        x[1]=scalar(0xd5474,0x46a460);
        flags.scalar_compare(x[1],scalar(0xd547c,gp[ebx]),false);
        x[2]=scalar(0xd547f,0x46a1dc);
        pop(0xd5487,esi);
        at(0xd5488);
        if (!flags.cf && !flags.zf) {
            at(0xd548a); x[0]=x[1];
            at(0xd548d);
        } else {
            upper_bound(0xd548f,ebx);
        }
        save(0xd549f,gp[ebx],0);
        flags.scalar_compare(x[1],scalar(0xd54a3,gp[edi]),false);
        at(0xd54a6);
        if (!flags.cf && !flags.zf) {
            save(0xd54a8,gp[edi],1);
            return finish(0xd54ac,8);
        }
        upper_bound(0xd54af,edi);
        save(0xd54bf,gp[edi],0);
        finish(0xd54c3,8);
    }

    void interpolate() {
        if (float_stream()) floats();
        else {
            decode_packed();
            blend_packed();
        }
        clamp_outputs();
    }
};
} // namespace halo2::native_model_bitmap

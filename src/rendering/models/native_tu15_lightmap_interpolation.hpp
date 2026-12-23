#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"

namespace halo2::native_model_bitmap {
// D5130 interpolates lightmap coordinates from a section, a triangle
// number, two weights and separate U and V destinations. Keep the scalar
// SSE operand order for NaN payloads and the original rounding points.
template<class State> struct LightmapInterpolation : Frame<State,0> {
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

    __m128 scalar(Word pc,Word address) {
        return _mm_set_ss(f(read(pc,address)));
    }
    Word component(Word pc,Word address) {
        return Bitmap<State>::signed_word(read(pc,address,2));
    }
    void save(Word pc,Word address,unsigned lane) {
        store(pc,address,4,u(_mm_cvtss_f32(x[lane])));
    }
    void convert(unsigned lane,Register source) {
        x[lane]=_mm_cvtsi32_ss(x[lane],si(gp[source]));
    }
    void scale(unsigned lane,unsigned by) {
        x[lane]=native_tu15_leaves::ordered_mul_ss(x[lane],x[by]);
    }
    void add(unsigned lane,unsigned other) {
        x[lane]=native_tu15_leaves::ordered_add_ss(x[lane],x[other]);
    }

    // Starting at slot 3, prefer the first 1E or 1F descriptor in stream
    // order. An exhausted scan still uses the last descriptor as floats.
    bool select_stream() {
        gp[ebp]=read(0xd5132,gp[esp]+12);
        gp[edx]=read(0xd5136,gp[ebp]+0x38);
        push(0xd5139,gp[esi]);
        at(0xd513a); gp[esi]=3;
        at(0xd513f); s.set(ebx,flags.logic(0,1),1);
        at(0xd5141); flags.minus(gp[edx],gp[esi],4);
        at(0xd5143);
        if (flags.zf || flags.sf!=flags.of) return false;
        gp[eax]=read(0xd5149,gp[ebp]+0x3c);
        at(0xd514c); gp[eax]=flags.plus(gp[eax],3*32,4);
        push(0xd514f,gp[edi]);
        for (;;) {
            s.set(ecx,read(0xd5150,gp[eax],1),1);
            at(0xd5152); flags.minus(s.reg(ecx,1),0x1e,1);
            at(0xd5155); gp[edi]=gp[eax];
            at(0xd5157); if (flags.zf) break;
            at(0xd5159); flags.minus(s.reg(ecx,1),0x1f,1);
            at(0xd515c);
            if (flags.zf) {
                at(0xd5168); s.set(ebx,1,1);
                break;
            }
            at(0xd515e); gp[esi]=flags.increment(gp[esi],4,false);
            at(0xd515f); gp[eax]=flags.plus(gp[eax],32,4);
            at(0xd5162); flags.minus(gp[esi],gp[edx],4);
            at(0xd5164);
            if (flags.sf==flags.of) {
                at(0xd5166);
                break;
            }
        }
        return true;
    }

    // Each floating coordinate uses its own ordered sum. The U store
    // precedes all three V loads and even the load of the V destination.
    void float_pair() {
        gp[esi]=read(0xd5186,gp[eax]+2,2);
        gp[eax]=read(0xd518a,gp[eax]+4,2);
        x[0]=scalar(0xd518e,gp[ecx]+8*gp[edx]);
        x[4]=scalar(0xd5193,gp[ecx]+8*gp[esi]);
        x[3]=scalar(0xd5198,gp[ecx]+8*gp[eax]);
        x[2]=scalar(0xd519d,gp[esp]+28);
        x[1]=scalar(0xd51a3,gp[esp]+32);
        register_block(s,[&](auto step) {
            step(0xd51a9); x[3]=_mm_sub_ss(x[3],x[0]);
            step(0xd51ad); gp[edx]=gp[ecx]+8*gp[edx];
            step(0xd51b0); gp[esi]=gp[ecx]+8*gp[esi];
            step(0xd51b3); gp[eax]=gp[ecx]+8*gp[eax];
        });
        gp[ecx]=read(0xd51b6,gp[esp]+36);
        register_block(s,[&](auto step) {
            step(0xd51ba); scale(3,1);
            step(0xd51be); x[4]=_mm_sub_ss(x[4],x[0]);
            step(0xd51c2); scale(4,2);
            step(0xd51c6); add(3,4);
            step(0xd51ca); add(3,0);
        });
        save(0xd51ce,gp[ecx],3);
        x[0]=scalar(0xd51d2,gp[edx]+4);
        x[3]=scalar(0xd51d7,gp[esi]+4);
        gp[edx]=read(0xd51dc,gp[esp]+40);
        at(0xd51e0); x[3]=_mm_sub_ss(x[3],x[0]);
        at(0xd51e4); scale(3,2);
        x[2]=scalar(0xd51e8,gp[eax]+4);
        pop(0xd51ed,edi);
        pop(0xd51ee,esi);
        register_block(s,[&](auto step) {
            step(0xd51ef); x[2]=_mm_sub_ss(x[2],x[0]);
            step(0xd51f3); scale(2,1);
            step(0xd51f7); add(3,2);
        });
        pop(0xd51fb,ebp);
        at(0xd51fc); add(3,0);
        save(0xd5200,gp[edx],3);
        pop(0xd5204,ebx);
        finish(0xd5205,24);
    }

    // 1F components use (2 * signed_word + 1) * [46A160]. CVTSI2SS
    // preserves the high lanes. The final multiplier is read again after
    // the second weight has replaced the constant in XMM6.
    void bias_and_scale(auto step,Word pc,unsigned lane) {
        step(pc); add(lane,7);
        step(pc+4); scale(lane,1);
    }
    void decode_packed_pair() {
        gp[esi]=component(0xd5208,gp[ecx]+4*gp[edx]);
        x[6]=scalar(0xd520c,0x46a11c);
        x[7]=scalar(0xd5214,0x46a0d0);
        x[1]=scalar(0xd521c,0x46a160);
        at(0xd5224); gp[edx]=gp[ecx]+4*gp[edx];
        gp[edx]=component(0xd5227,gp[edx]+2);
        at(0xd522b); convert(5,edx);
        gp[edx]=read(0xd522f,gp[eax]+2,2);
        gp[eax]=read(0xd5233,gp[eax]+4,2);
        at(0xd5237); gp[edx]=gp[ecx]+4*gp[edx];
        at(0xd523a); gp[eax]=gp[ecx]+4*gp[eax];
        gp[ecx]=component(0xd523d,gp[eax]);
        at(0xd5240); convert(4,esi);
        gp[esi]=component(0xd5244,gp[edx]);
        gp[edx]=component(0xd5247,gp[edx]+2);
        at(0xd524b); convert(3,edx);
        gp[edx]=component(0xd524f,gp[eax]+2);
        gp[eax]=read(0xd5253,gp[esp]+36);
        register_block(s,[&](auto step) {
            step(0xd5257); scale(3,6);
            step(0xd525b); scale(4,6);
            step(0xd525f); scale(5,6);
            bias_and_scale(step,0xd5263,3);
            step(0xd526b); convert(0,ecx);
        });
        gp[ecx]=read(0xd526f,gp[esp]+40);
        register_block(s,[&](auto step) {
            step(0xd5273); scale(0,6);
            bias_and_scale(step,0xd5277,0);
            step(0xd527f); convert(2,esi);
            step(0xd5283); scale(2,6);
            bias_and_scale(step,0xd5287,2);
            bias_and_scale(step,0xd528f,4);
            bias_and_scale(step,0xd5297,5);
            step(0xd529f); convert(1,edx);
            step(0xd52a3); scale(1,6);
        });
        x[6]=scalar(0xd52a7,gp[esp]+32);
        at(0xd52ad); add(1,7);
        x[1]=native_tu15_leaves::ordered_mul_ss(x[1],scalar(0xd52b1,0x46a160));
        x[7]=scalar(0xd52b9,gp[esp]+28);
    }

    void blend_packed_pair() {
        register_block(s,[&](auto step) {
            step(0xd52bf); x[0]=_mm_sub_ss(x[0],x[4]);
            step(0xd52c3); x[1]=_mm_sub_ss(x[1],x[5]);
            step(0xd52c7); scale(0,6);
            step(0xd52cb); x[2]=_mm_sub_ss(x[2],x[4]);
            step(0xd52cf); scale(2,7);
            step(0xd52d3); scale(1,6);
            step(0xd52d7); x[3]=_mm_sub_ss(x[3],x[5]);
            step(0xd52db); add(0,2);
            step(0xd52df); scale(3,7);
            step(0xd52e3); add(0,4);
            step(0xd52e7); add(1,3);
        });
        save(0xd52eb,gp[eax],0);
        at(0xd52ef); add(1,5);
        save(0xd52f3,gp[ecx],1);
    }

    void interpolate() {
        push(0xd5130,gp[ebx]);
        push(0xd5131,gp[ebp]);
        if (select_stream()) {
            at(0xd516a); flags.logic(s.reg(ebx,1),1);
            gp[eax]=read(0xd516c,gp[esp]+24);
            gp[ecx]=read(0xd5170,gp[ebp]+0x24);
            at(0xd5173); gp[eax]*=3;
            gp[edx]=read(0xd5176,gp[ecx]+2*gp[eax],2);
            at(0xd517a); gp[eax]=gp[ecx]+2*gp[eax];
            gp[ecx]=read(0xd517d,gp[edi]+12);
            at(0xd5180);
            if (flags.zf) {
                float_pair();
                return;
            }
            decode_packed_pair();
            blend_packed_pair();
            pop(0xd52f7,edi);
        }
        pop(0xd52f8,esi);
        pop(0xd52f9,ebp);
        pop(0xd52fa,ebx);
        finish(0xd52fb,24);
    }
};
} // namespace halo2::native_model_bitmap

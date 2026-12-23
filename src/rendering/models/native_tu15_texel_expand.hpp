#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"

namespace halo2::native_model_bitmap {

// TU1.5 138780. DX selects the format, ECX points at the samples and EAX
// carries the sample index. Keep the signed selector, live jump table and
// palette, including invalid or redirected entries supplied by the owner.
template<class State> struct Expand : Frame<State,0> {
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
    using Canonical=typename Bitmap<State>::Canonical;
    decltype(WorldState::xmm)& x=s.xmm;

    void done(Word site) {
        at(site); gp[esp]=flags.plus(gp[esp],0x20,4);
        finish(site+3,0);
    }

    void rgb565() {
        gp[ecx]=read(0x138796,gp[ecx]+2*gp[eax],2);
        register_block(s,[&](auto step) {
            step(0x13879a); gp[eax]=gp[ecx];
            step(0x13879c); gp[eax]=flags.logic(gp[eax]&0xfffff800u,4);
            step(0x1387a1); gp[eax]=flags.logic(gp[eax]|0xffff0000u,4);
            step(0x1387a6); gp[eax]=flags.shift(gp[eax],3,4);
            step(0x1387a9); gp[edx]=gp[ecx];
            step(0x1387ab); gp[edx]=flags.logic(gp[edx]&0x7e0,4);
            step(0x1387b1); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
            step(0x1387b3); gp[edx]=gp[ecx];
            step(0x1387b5); gp[edx]=flags.logic(gp[edx]&0xffffe01fu,4);
            step(0x1387bb); gp[eax]=flags.shift(gp[eax],2,4);
            step(0x1387be); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
            step(0x1387c0); gp[edx]=gp[ecx];
            step(0x1387c2); gp[edx]=flags.right(gp[edx],1,4,false);
            step(0x1387c4); gp[edx]=flags.logic(gp[edx]&14,4);
            step(0x1387c7); gp[ecx]=flags.logic(gp[ecx]&0x600,4);
            step(0x1387cd); gp[edx]=flags.logic(gp[edx]|gp[ecx],4);
            step(0x1387cf); gp[eax]=flags.shift(gp[eax],3,4);
            step(0x1387d2); gp[edx]=flags.right(gp[edx],1,4,false);
            step(0x1387d4); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
        });
        done(0x1387d6);
    }

    void argb1555() {
        gp[ecx]=read(0x1387da,gp[ecx]+2*gp[eax],2);
        register_block(s,[&](auto step) {
            step(0x1387de); gp[eax]=gp[ecx];
            step(0x1387e0); gp[eax]=flags.logic(gp[eax]&0x7c00,4);
            step(0x1387e5); gp[eax]=flags.shift(gp[eax],3,4);
            step(0x1387e8); gp[edx]=gp[ecx];
            step(0x1387ea); gp[edx]=flags.logic(gp[edx]&0x3e0,4);
            step(0x1387f0); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
            step(0x1387f2); gp[eax]=flags.shift(gp[eax],2,4);
            step(0x1387f5); gp[edx]=gp[ecx];
            step(0x1387f7); gp[edx]=flags.logic(gp[edx]&0x7000,4);
            step(0x1387fd); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
            step(0x1387ff); gp[eax]=flags.shift(gp[eax],1,4);
            step(0x138801); gp[edx]=gp[ecx];
            step(0x138803); gp[edx]=flags.logic(gp[edx]&31,4);
            step(0x138806); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
            step(0x138808); gp[edx]=gp[ecx];
            step(0x13880a); gp[edx]=flags.logic(gp[edx]&0x380,4);
            step(0x138810); gp[eax]=flags.shift(gp[eax],2,4);
            step(0x138813); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
            step(0x138815); gp[edx]=gp[ecx];
            step(0x138817); gp[ecx]=flags.right(gp[ecx],15,4,false);
            step(0x13881a); gp[edx]=flags.right(gp[edx],2,4,false);
            step(0x13881d); gp[eax]=flags.shift(gp[eax],1,4);
            step(0x13881f); gp[edx]=flags.logic(gp[edx]&7,4);
            step(0x138822); gp[ecx]=flags.minus(0,gp[ecx],4);
            step(0x138824); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
            step(0x138826); gp[ecx]=flags.shift(gp[ecx],24,4);
            step(0x138829); gp[eax]=flags.logic(gp[eax]|gp[ecx],4);
        });
        done(0x13882b);
    }

    void argb4444() {
        gp[edx]=read(0x13882f,gp[ecx]+2*gp[eax],2);
        at(0x138833); gp[eax]=gp[edx];
        at(0x138835); gp[eax]=flags.right(gp[eax],8,4,false);
        push(0x138838,gp[esi]);
        at(0x138839); gp[esi]=gp[eax];
        at(0x13883b); gp[eax]=flags.logic(gp[eax]&0xfffffff0u,4);
        at(0x13883e); gp[eax]=flags.shift(gp[eax],12,4);
        at(0x138841); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
        push(0x138843,gp[edi]);
        register_block(s,[&](auto step) {
            step(0x138844); gp[esi]=flags.logic(gp[esi]&15,4);
            step(0x138847); gp[ecx]=gp[edx];
            step(0x138849); gp[edi]=gp[edx];
            step(0x13884b); gp[eax]=flags.logic(gp[eax]&0xfffff000u,4);
            step(0x138850); gp[edx]=gp[esi];
            step(0x138852); gp[edx]=flags.shift(gp[edx],4,4);
            step(0x138855); gp[edx]=flags.logic(gp[edx]|gp[esi],4);
            step(0x138857); gp[ecx]=flags.right(gp[ecx],4,4,false);
            step(0x13885a); gp[edx]=flags.shift(gp[edx],4,4);
            step(0x13885d); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
            step(0x13885f); gp[ecx]=flags.logic(gp[ecx]&15,4);
            step(0x138862); gp[eax]=flags.logic(gp[eax]|gp[ecx],4);
            step(0x138864); gp[eax]=flags.shift(gp[eax],4,4);
            step(0x138867); gp[eax]=flags.logic(gp[eax]|gp[ecx],4);
            step(0x138869); gp[edi]=flags.logic(gp[edi]&15,4);
            step(0x13886c); gp[eax]=flags.shift(gp[eax],4,4);
            step(0x13886f); gp[eax]=flags.logic(gp[eax]|gp[edi],4);
            step(0x138871); gp[eax]=flags.shift(gp[eax],4,4);
            step(0x138874); gp[eax]=flags.logic(gp[eax]|gp[edi],4);
        });
        pop(0x138876,edi);
        pop(0x138877,esi);
        done(0x138878);
    }

    template<bool opaque> void intensity() {
        constexpr Word entry=opaque ? 0x13888e : 0x1388a7;
        gp[ecx]=read(entry,gp[ecx]+gp[eax],1);
        register_block(s,[&](auto step) {
            step(entry+4); gp[eax]=gp[ecx];
            if constexpr (opaque) {
                step(0x138894); gp[eax]=flags.logic(gp[eax]|0xffffff00u,4);
            } else {
                step(0x1388ad); gp[eax]=flags.shift(gp[eax],8,4);
                step(0x1388b0); gp[eax]=flags.logic(gp[eax]|gp[ecx],4);
            }
            constexpr Word rgb=opaque ? 0x138899 : 0x1388b2;
            step(rgb); gp[eax]=flags.shift(gp[eax],8,4);
            step(rgb+3); gp[eax]=flags.logic(gp[eax]|gp[ecx],4);
            step(rgb+5); gp[eax]=flags.shift(gp[eax],8,4);
            step(rgb+8); gp[eax]=flags.logic(gp[eax]|gp[ecx],4);
        });
        done(opaque ? 0x1388a3 : 0x1388bc);
    }

    void alpha_intensity() {
        s.set(eax,read(0x1388c0,gp[ecx]+2*gp[eax],2),2);
        register_block(s,[&](auto step) {
            step(0x1388c4); gp[edx]=gp[eax]&255;
            step(0x1388c7); gp[eax]&=0xffff;
            step(0x1388ca); gp[eax]=flags.logic(gp[eax]&0xffffff00u,4);
            step(0x1388cf); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
            step(0x1388d1); gp[eax]=flags.shift(gp[eax],8,4);
            step(0x1388d4); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
            step(0x1388d6); gp[eax]=flags.shift(gp[eax],8,4);
            step(0x1388d9); gp[eax]=flags.logic(gp[eax]|gp[edx],4);
        });
        done(0x1388db);
    }

    __m128 scalar(Word site,Word address) {
        return _mm_set_ss(f(read(site,address)));
    }
    void save(Word site,Word offset,unsigned lane) {
        store(site,gp[esp]+offset,4,u(_mm_cvtss_f32(x[lane])));
    }
    void pack(Word site,ColorCall<State> child) {
        push(site,site+5);
        child(s,site);
        at(site+5); gp[esp]=flags.plus(gp[esp],4,4);
        done(site+8);
    }

    // COMISS 0,value followed by JBE also takes the branch for unordered
    // inputs. The second comparison writes the upper bound unconditionally,
    // then overwrites it for values below, equal or unordered.
    bool negative(Word branch) {
        at(branch); return !flags.cf && !flags.zf;
    }
    void upper(Word compare,Word offset,unsigned limit) {
        at(compare); flags.scalar_compare(x[0],x[limit],false);
        save(compare+3,offset,limit);
        const Word branch=compare+(offset ? 9 : 8);
        at(branch);
        if (flags.cf || flags.zf) save(branch+2,offset,0);
    }
    void clamp_float(Word branch,Word offset) {
        if (negative(branch)) {
            save(branch+2,offset,1);
            at(branch+(offset ? 8 : 7));
        } else {
            upper(branch+(offset ? 10 : 9),offset,3);
        }
    }
    void scale_float(Word load,Word offset) {
        x[0]=scalar(load,gp[esp]+offset);
        at(load+6); x[0]=native_tu15_leaves::ordered_mul_ss(x[0],x[2]);
        at(load+10); flags.scalar_compare(x[1],x[0],false);
    }

    // Pixel loads and stack writes interleave differently for three and four
    // floats. The final negative component is written after pushing the
    // address, with a correspondingly higher displacement from the new ESP.
    template<bool alpha> void floats(ColorCall<State> convert) {
        constexpr Word entry=alpha ? 0x1388f6 : 0x1389e2;
        x[2]=scalar(entry,0x4500b8);
        at(entry+8); x[1]=_mm_setzero_ps();
        x[3]=scalar(entry+11,0x46a0d0);
        if constexpr (alpha) {
            at(0x138909); gp[eax]=flags.shift(gp[eax],4,4);
            at(0x13890c); gp[eax]=flags.plus(gp[eax],gp[ecx],4);
            gp[ecx]=read(0x13890e,gp[eax]);
            gp[edx]=read(0x138910,gp[eax]+4);
            store(0x138913,gp[esp],4,gp[ecx]);
            gp[ecx]=read(0x138916,gp[eax]+8);
            x[0]=scalar(0x138919,gp[esp]);
            store(0x13891e,gp[esp]+4,4,gp[edx]);
            gp[edx]=read(0x138922,gp[eax]+12);
            at(0x138925); x[0]=native_tu15_leaves::ordered_mul_ss(x[0],x[2]);
            at(0x138929); flags.scalar_compare(x[1],x[0],false);
            store(0x13892c,gp[esp]+8,4,gp[ecx]);
            store(0x138930,gp[esp]+12,4,gp[edx]);
            clamp_float(0x138934,0);
            scale_float(0x13894c,4);
            clamp_float(0x138959,4);
            scale_float(0x138974,8);
            clamp_float(0x138981,8);
            scale_float(0x13899c,12);
        } else {
            at(0x1389f5); gp[edx]=3*gp[eax];
            at(0x1389f8); gp[eax]=gp[ecx]+4*gp[edx];
            gp[ecx]=read(0x1389fb,gp[eax]);
            gp[edx]=read(0x1389fd,gp[eax]+4);
            gp[eax]=read(0x138a00,gp[eax]+8);
            store(0x138a03,gp[esp],4,gp[ecx]);
            x[0]=scalar(0x138a06,gp[esp]);
            at(0x138a0b); x[0]=native_tu15_leaves::ordered_mul_ss(x[0],x[2]);
            at(0x138a0f); flags.scalar_compare(x[1],x[0],false);
            store(0x138a12,gp[esp]+4,4,gp[edx]);
            store(0x138a16,gp[esp]+8,4,gp[eax]);
            clamp_float(0x138a1a,0);
            scale_float(0x138a32,4);
            clamp_float(0x138a3f,4);
            scale_float(0x138a5a,8);
        }
        constexpr Word last=alpha ? 12 : 8;
        constexpr unsigned arg=alpha ? eax : ecx;
        if (negative(alpha ? 0x1389a9 : 0x138a67)) {
            at(alpha ? 0x1389ab : 0x138a69); gp[arg]=gp[esp];
            push(alpha ? 0x1389ae : 0x138a6c,gp[arg]);
            save(alpha ? 0x1389af : 0x138a6d,last+4,1);
            return pack(alpha ? 0x1389b5 : 0x138a73,convert);
        }
        upper(alpha ? 0x1389c1 : 0x138a7f,last,3);
        at(alpha ? 0x1389d2 : 0x138a90); gp[arg]=gp[esp];
        push(alpha ? 0x1389d5 : 0x138a93,gp[arg]);
        pack(alpha ? 0x1389d6 : 0x138a94,convert);
    }

    void unpack(Word call,Child decode) {
        push(call,call+5);
        decode(s);
        const auto factor=scalar(call+5,0x4500b8);
        x[0]=native_tu15_leaves::ordered_mul_ss(x[0],factor);
        at(call+13); x[1]=_mm_setzero_ps();
        at(call+16); flags.scalar_compare(x[1],x[0],false);
    }
    void clamp_packed(Word branch,Word offset) {
        if (negative(branch)) {
            save(branch+2,offset,1);
            at(branch+8);
        } else {
            x[1]=scalar(branch+10,0x46a0d0);
            upper(branch+18,offset,1);
        }
    }

    // Six packed bytes. 138360 consumes AX, but the last two arguments
    // are overlapping dword loads, including the untouched bytes at +6.
    void packed_rgb(Child decode,Child convert) {
        x[0]=scalar(0x138aa0,0x46a0d0);
        at(0x138aa8); gp[edx]=3*gp[eax];
        at(0x138aab); gp[eax]=gp[ecx]+2*gp[edx];
        at(0x138aae); gp[ecx]=gp[eax];
        gp[eax]=read(0x138ab0,gp[ecx]);
        s.set(edx,read(0x138ab2,gp[ecx]+4,2),2);
        store(0x138ab6,gp[esp],4,gp[eax]);
        store(0x138ab9,gp[esp]+4,2,gp[edx]&0xffff);
        save(0x138abe,16,0);
        unpack(0x138ac4,decode);
        clamp_packed(0x138ad7,20);
        gp[eax]=read(0x138afa,gp[esp]+2);
        unpack(0x138afe,decode);
        clamp_packed(0x138b11,24);
        gp[eax]=read(0x138b34,gp[esp]+4);
        unpack(0x138b38,decode);
        if (negative(0x138b4b)) {
            at(0x138b4d); gp[eax]=gp[esp]+16;
            push(0x138b51,gp[eax]);
            save(0x138b52,32,1);
            return pack(0x138b58,convert);
        }
        x[1]=scalar(0x138b64,0x46a0d0);
        upper(0x138b6c,28,1);
        at(0x138b7d); gp[eax]=gp[esp]+16;
        push(0x138b81,gp[eax]);
        pack(0x138b82,convert);
    }

    void texel(Canonical canonical,Child pack_argb,ColorCall<State> pack_rgb,Child decode) {
        at(0x138780); gp[edx]=((gp[edx]&0xffff)^0x8000u)-0x8000u;
        at(0x138783); gp[esp]=flags.minus(gp[esp],0x20,4);
        at(0x138786); flags.minus(gp[edx],23,4);
        at(0x138789);
        Word target=0x138bb5;
        if (flags.cf || flags.zf)
            target=canonical(read(0x13878f,0x138bbc+4*gp[edx]),s.image);
        switch (target) {
        case 0x138796: return rgb565();
        case 0x1387da: return argb1555();
        case 0x13882f: return argb4444();
        case 0x13887c:
            gp[eax]=read(0x13887c,gp[ecx]+4*gp[eax]);
            return done(0x13887f);
        case 0x138883:
            gp[eax]=read(0x138883,gp[ecx]+gp[eax],1);
            at(0x138887); gp[eax]=flags.shift(gp[eax],24,4);
            return done(0x13888a);
        case 0x13888e: return intensity<true>();
        case 0x1388a7: return intensity<false>();
        case 0x1388c0: return alpha_intensity();
        case 0x1388df:
            gp[eax]=read(0x1388df,gp[ecx]+gp[eax],1);
            gp[eax]=read(0x1388e3,0x474da8+4*gp[eax]);
            return done(0x1388ea);
        case 0x1388ee:
            gp[eax]=read(0x1388ee,gp[ecx]+gp[eax],1);
            return done(0x1388f2);
        case 0x1388f6: return floats<true>(pack_argb);
        case 0x1389e2: return floats<false>(pack_rgb);
        case 0x138aa0: return packed_rgb(decode,pack_argb);
        case 0x138b8e:
            gp[ecx]=read(0x138b8e,gp[ecx]+2*gp[eax],2);
            register_block(s,[&](auto step) {
                step(0x138b92); gp[eax]=gp[ecx];
                step(0x138b94); gp[eax]=flags.logic(gp[eax]|0xffffff00u,4);
                step(0x138b99); gp[eax]=flags.shift(gp[eax],16,4);
                step(0x138b9c); gp[ecx]=flags.logic(gp[ecx]&0xffffff00u,4);
                step(0x138ba2); gp[eax]=flags.logic(gp[eax]|gp[ecx],4);
            });
            return done(0x138ba4);
        case 0x138ba8:
            gp[eax]=read(0x138ba8,gp[ecx]+2*gp[eax],2);
            at(0x138bac); gp[eax]=flags.logic(gp[eax]|0xff000000u,4);
            return done(0x138bb1);
        case 0x138bb5:
            at(0x138bb5); gp[eax]=flags.logic(0,4);
            return done(0x138bb7);
        default:
            throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }
};
} // namespace halo2::native_model_bitmap

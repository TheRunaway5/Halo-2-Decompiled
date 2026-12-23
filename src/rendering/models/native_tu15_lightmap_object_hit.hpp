#pragma once

#include "rendering/models/native_tu15_lightmap_hit_frame.hpp"

namespace halo2::native_model_bitmap {

// Object hits in D4350. The caller owns the common prologue and D4F79
// return. Between these two phases the color calculation shares this frame.
template<class State> struct ObjectHit : HitFrame<State> {
    using Base=HitFrame<State>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::calls;
    using Base::invoke;
    using Base::x;
    using Base::scalar;
    using Base::save;
    using Base::multiply;
    using Base::add;

    Word signed_word(Word site,Word address) {
        return Bitmap<State>::signed_word(read(site,address,2));
    }
    void convert(unsigned lane,unsigned source) {
        x[lane]=_mm_cvtsi32_ss(x[lane],std::bit_cast<std::int32_t>(gp[source]));
    }

    // Each raw vertex has five floats. Pass pointers to these records
    // directly, preserving the original order of the three index loads.
    void raw_vertices() {
        at(0xd4761); gp[edx]=gp[ecx]+4*gp[eax];
        gp[eax]=read(0xd4764,gp[esi]+2,2);
        at(0xd4768); gp[eax]*=5;
        at(0xd476b); gp[edi]=gp[ecx]+4*gp[eax];
        gp[eax]=read(0xd476e,gp[esi]+4,2);
        at(0xd4772); gp[eax]*=5;
        at(0xd4775); gp[eax]=gp[ecx]+4*gp[eax];
        at(0xd4778); gp[ecx]=gp[esp]+0x28;
        push(0xd477c,gp[ecx]);
        gp[ecx]=read(0xd477d,gp[ebp]+0x34);
        push(0xd4780,gp[ecx]);
        gp[ecx]=read(0xd4781,gp[ebp]+0x30);
        push(0xd4784,gp[ecx]);
        push(0xd4785,gp[eax]);
        push(0xd4786,gp[edi]);
        push(0xd4787,gp[edx]);
        gp[edx]=read(0xd4788,gp[ebp]+0x1c);
        push(0xd478b,gp[edx]);
        at(0xd478c);
    }

    // Stream 39h stores a signed integer followed by four signed words
    // decoded as (2 * value + 1) / 65535 using the loaded SSE factors.
    template<Word site> void normalize(Word offset) {
        register_block(s,[&](auto step) {
            step(site); multiply(3,0);
            step(site+4); add(3,2);
            step(site+8); multiply(3,1);
        });
        save(site+12,gp[esp]+offset,3);
    }
    template<Word site> void component(unsigned source,Word displacement,unsigned dest,Word offset) {
        gp[dest]=signed_word(site,gp[source]+displacement);
        at(site+4); convert(3,dest);
        normalize<site+8>(offset);
    }

    void packed_vertices() {
        gp[edx]=read(0xd4791,gp[esi]+2,2);
        gp[esi]=read(0xd4795,gp[esi]+4,2);
        x[2]=scalar(0xd4799,0x46a0d0);
        x[1]=scalar(0xd47a1,0x46a160);
        register_block(s,[&](auto step) {
            step(0xd47a9); gp[eax]=gp[ecx]+2*gp[eax];
            step(0xd47ac); gp[edx]*=5;
            step(0xd47af); gp[edx]=gp[ecx]+2*gp[edx];
            step(0xd47b2); gp[esi]*=5;
            step(0xd47b5); gp[ecx]+=2*gp[esi];
        });

        gp[esi]=signed_word(0xd47b8,gp[eax]);
        at(0xd47bb); convert(0,esi);
        save(0xd47bf,gp[esp]+0x8c,0);
        gp[esi]=signed_word(0xd47c8,gp[eax]+2);
        x[0]=scalar(0xd47cc,0x46a11c);
        at(0xd47d4); convert(3,esi);
        normalize<0xd47d8>(0x90);
        component<0xd47ed>(eax,4,esi,0x94);
        component<0xd480a>(eax,6,esi,0x98);
        component<0xd4827>(eax,8,eax,0x9c);

        gp[eax]=signed_word(0xd4844,gp[edx]);
        at(0xd4847); convert(3,eax);
        save(0xd484b,gp[esp]+0x34,3);
        component<0xd4851>(edx,2,eax,0x38);
        component<0xd486b>(edx,4,eax,0x3c);
        component<0xd4885>(edx,6,eax,0x40);
        component<0xd489f>(edx,8,edx,0x44);

        gp[eax]=signed_word(0xd48b9,gp[ecx]);
        at(0xd48bc); convert(3,eax);
        save(0xd48c0,gp[esp]+0x68,3);
        component<0xd48c6>(ecx,2,edx,0x6c);
        component<0xd48e0>(ecx,4,eax,0x70);
        gp[edx]=signed_word(0xd48fa,gp[ecx]+6);
        at(0xd48fe); convert(3,edx);
        gp[edx]=read(0xd4902,gp[ebp]+0x34);
        normalize<0xd4905>(0x74);
        gp[eax]=signed_word(0xd4917,gp[ecx]+8);

        // Conversion of the last word spans six argument pushes. The
        // final write uses the new ESP and lands in the third vertex.
        at(0xd491b); gp[ecx]=gp[esp]+0x28;
        push(0xd491f,gp[ecx]);
        push(0xd4920,gp[edx]);
        at(0xd4921); convert(3,eax);
        gp[eax]=read(0xd4925,gp[ebp]+0x30);
        push(0xd4928,gp[eax]);
        at(0xd4929); gp[ecx]=gp[esp]+0x74;
        push(0xd492d,gp[ecx]);
        gp[ecx]=read(0xd492e,gp[ebp]+0x1c);
        at(0xd4931); gp[edx]=gp[esp]+0x44;
        push(0xd4935,gp[edx]);
        at(0xd4936); multiply(3,0);
        at(0xd493a); gp[eax]=gp[esp]+0xa0;
        at(0xd4941); add(3,2);
        push(0xd4945,gp[eax]);
        at(0xd4946); multiply(3,1);
        save(0xd494a,gp[esp]+0x90,3);
        push(0xd4953,gp[ecx]);
    }

    void sample_vertices() {
        gp[ecx]=read(0xd4738,gp[ecx]+0x78);
        at(0xd473b); gp[edi]=gp[ecx];
        invoke(0xd473d,calls.run_24470);
        at(0xd4742); gp[ebx]=flags.logic(0,4);
        at(0xd4744); flags.minus(gp[eax],gp[ebx],4);
        at(0xd4746);
        if (!flags.zf) {
            gp[ecx]=read(0xd474c,gp[eax]+12);
            gp[edi]=read(0xd474f,gp[eax]+4);
            s.set(edx,read(0xd4752,gp[eax],1),1);
            gp[eax]=read(0xd4754,gp[esi],2);
            at(0xd4757); gp[ecx]=flags.plus(gp[ecx],gp[edi],4);
            at(0xd4759); flags.minus(gp[edx]&255,0x39,1);
            at(0xd475c); gp[eax]*=5;
            at(0xd475f);
            if (flags.zf) packed_vertices();
            else raw_vertices();
            gp[edx]=read(0xd4954,gp[ebp]+8);
            gp[ecx]=read(0xd4957,gp[ebp]+0x2c);
            at(0xd495a); gp[eax]=gp[esp]+0x74;
            invoke(0xd495e,calls.run_241a0);
            at(0xd4963); flags.minus(gp[eax]&255,gp[ebx]&255,1);
            at(0xd4965);
            if (!flags.zf) {
                store(0xd4967,gp[esp]+0x24,4,gp[ebx]);
                store(0xd496b,gp[esp]+0x13,1,1);
                at(0xd4970);
                return;
            }
        }
        store(0xd4972,gp[esp]+0x24,4,1);
        store(0xd497a,gp[esp]+0x13,1,gp[ebx]&255);
    }

    void sample_normal() {
        gp[eax]=read(0xd497e,gp[ebp]+0x34);
        gp[ecx]=read(0xd4981,gp[ebp]+0x30);
        gp[ebx]=read(0xd4984,gp[ebp]+0x28);
        at(0xd4987); gp[edx]=gp[esp]+0x14;
        push(0xd498b,gp[edx]);
        gp[edx]=read(0xd498c,gp[esp]+0x50);
        push(0xd4990,gp[eax]);
        push(0xd4991,gp[ecx]);
        push(0xd4992,gp[ebx]);
        push(0xd4993,gp[edx]);
        invoke(0xd4994,calls.run_d58e0);
        at(0xd4999); flags.logic(gp[eax]&255,1);
        at(0xd499b);
        if (!flags.zf) {
            gp[eax]=read(0xd499d,gp[ebp]+0x34);
            gp[ecx]=read(0xd49a0,gp[ebp]+0x30);
            gp[edx]=read(0xd49a3,gp[esp]+0x4c);
            push(0xd49a7,gp[eax]);
            push(0xd49a8,gp[ecx]);
            push(0xd49a9,gp[edx]);
            at(0xd49aa); gp[esi]=gp[esp]+0x40;
            invoke(0xd49ae,calls.run_d5700);
            at(0xd49b3); flags.logic(gp[eax]&255,1);
            at(0xd49b5);
            if (!flags.zf) {
                at(0xd49b7); s.set(eax,1,1);
                at(0xd49b9);
                return;
            }
        }
        at(0xd49bb); s.set(eax,flags.logic(0,1),1);
    }

    bool prepare() {
        gp[ebx]=read(0xd46e9,gp[ebp]+0x14);
        at(0xd46ec); flags.minus(gp[ebx],0xffffffffu,4);
        at(0xd46ef); if (flags.zf) return false;
        gp[ecx]=read(0xd46f5,gp[ebp]+12);
        gp[edx]=read(0xd46f8,0x4f0414);
        at(0xd46fe); gp[ecx]=flags.logic(gp[ecx]&0xffff,4);
        at(0xd4704); gp[ecx]=flags.shift(gp[ecx],4,4);
        gp[ecx]=read(0xd4707,gp[ecx]+gp[edx]+8);
        gp[esi]=read(0xd470b,gp[ecx]+0x28);
        at(0xd470e); gp[edx]=gp[ebx];
        at(0xd4710); gp[edx]=flags.product(gp[edx],0x5c);
        gp[edx]=read(0xd4713,gp[esi]+gp[edx]+0x34);
        gp[esi]=read(0xd4717,gp[ebp]+0x24);
        store(0xd471a,gp[esp]+0x4c,4,gp[edx]);
        gp[edx]=read(0xd471e,gp[edx]+0x24);
        at(0xd4721); gp[esi]=gp[edx]+2*gp[esi];
        gp[edx]=read(0xd4724,gp[ecx]+0x74);
        at(0xd4727); flags.logic(gp[edx],4);
        store(0xd4729,gp[esp]+0x64,4,gp[ecx]);
        store(0xd472d,gp[esp]+0x13,1,0);
        at(0xd4732);
        if (!flags.zf && flags.sf==flags.of) sample_vertices();
        sample_normal();
        return true;
    }

    void sample_uv() {
        gp[edx]=read(0xd4e6e,gp[ebp]+0x34);
        gp[eax]=read(0xd4e71,gp[ebp]+0x30);
        gp[esi]=read(0xd4e74,gp[esp]+0x4c);
        push(0xd4e78,gp[edx]);
        push(0xd4e79,gp[eax]);
        gp[eax]=read(0xd4e7a,gp[ebp]+0x28);
        at(0xd4e7d); gp[edi]=gp[esp]+0x5c;
        at(0xd4e81); gp[ebx]=gp[esp]+0x58;
        at(0xd4e85); gp[ecx]=gp[esi];
        invoke(0xd4e87,calls.run_d5300);
        gp[ebp]=read(0xd4e8c,gp[ebp]+0x20);
        gp[edx]=read(0xd4e8f,gp[esi]+4);
        gp[eax]=read(0xd4e92,gp[esp]+0x64);
        gp[ebx]=read(0xd4e96,gp[eax]+0x64);
        at(0xd4e99); gp[ecx]=9*gp[ebp];
        gp[ecx]=signed_word(0xd4e9d,gp[edx]+8*gp[ecx]+4);
        at(0xd4ea2); gp[ecx]=flags.shift(gp[ecx],5,4);
        at(0xd4ea5); gp[ecx]=flags.plus(gp[ecx],gp[ebx],4);
        invoke(0xd4ea7,calls.run_140510);
        gp[ecx]=read(0xd4eac,gp[esp]+0x54);
        gp[edx]=read(0xd4eb0,gp[esp]+0x50);
        push(0xd4eb4,gp[ecx]);
        push(0xd4eb5,gp[edx]);
        push(0xd4eb6,0);
        at(0xd4eb8); gp[edi]=gp[esp]+0x88;
        invoke(0xd4ebf,calls.run_d5610);
    }

    // COMISS followed by JBE leaves unordered and in-range arguments in
    // place. The first channel uses a short displacement for MOVSS.
    template<Word branch,Word offset> void clamp_channel() {
        constexpr Word length=offset<0x80 ? 6 : 9;
        at(branch);
        if (!flags.cf && !flags.zf) {
            save(branch+2,gp[esp]+offset,0);
            at(branch+2+length);
        } else {
            constexpr Word compare=branch+4+length;
            at(compare); flags.scalar_compare(x[2],x[1],false);
            at(compare+3);
            if (!flags.cf && !flags.zf) save(compare+5,gp[esp]+offset,1);
        }
    }

    bool complete() {
        sample_uv();
        at(0xd4ec4); flags.logic(gp[eax]&255,1);
        at(0xd4ec6);
        if (flags.zf) {
            gp[edx]=read(0xd4f6b,gp[esp]+0xa8);
            store(0xd4f72,gp[edx]+12,4,0xffc0c0d0u);
            return false;
        }
        x[2]=scalar(0xd4ecc,gp[esp]+0x7c);
        at(0xd4ed2); x[0]=_mm_setzero_ps();
        at(0xd4ed5); flags.scalar_compare(x[0],x[2],false);
        x[1]=scalar(0xd4ed8,0x46a0d0);
        clamp_channel<0xd4ee0,0x7c>();
        x[2]=scalar(0xd4ef5,gp[esp]+0x80);
        at(0xd4efe); flags.scalar_compare(x[0],x[2],false);
        clamp_channel<0xd4f01,0x80>();
        x[2]=scalar(0xd4f1c,gp[esp]+0x84);
        at(0xd4f25); flags.scalar_compare(x[0],x[2],false);
        clamp_channel<0xd4f28,0x84>();
        at(0xd4f43); gp[eax]=gp[esp]+0x7c;
        push(0xd4f47,gp[eax]);
        invoke(0xd4f48,calls.run_1349e0);
        gp[ecx]=read(0xd4f4d,gp[esp]+0xac);
        at(0xd4f54); gp[esp]=flags.plus(gp[esp],4,4);
        pop(0xd4f57,edi);
        pop(0xd4f58,esi);
        pop(0xd4f59,ebp);
        store(0xd4f5a,gp[ecx]+12,4,gp[eax]);
        gp[eax]=read(0xd4f5d,gp[esp]+0x18);
        pop(0xd4f61,ebx);
        at(0xd4f62); gp[esp]=flags.plus(gp[esp],0x90,4);
        finish(0xd4f68,16);
        return true;
    }
};
} // namespace halo2::native_model_bitmap

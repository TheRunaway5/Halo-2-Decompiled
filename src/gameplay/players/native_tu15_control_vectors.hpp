#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_register_block.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"

namespace halo2::native_control_vectors {
using namespace native_tu15_contact;
using native_tu15_leaves::ordered_add_ss;
using native_tu15_leaves::ordered_mul_ss;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

template<class State> struct Control : Frame<State,0> {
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
    decltype(WorldState::xmm)& x=s.xmm;
    decltype(WorldState::fp)& fp=s.fp;

    __m128 scalar(Word site,Word address) { return _mm_set_ss(f(read(site,address))); }
    __m128 local(Word site,Word offset) { return scalar(site,gp[esp]+offset); }
    void save(Word site,Word offset,unsigned lane) {
        store(site,gp[esp]+offset,4,u(_mm_cvtss_f32(x[lane])));
    }
    long double real(Word site,Word address) { return ext(f(read(site,address))); }
    void save_real(Word site,Word offset) {
        at(site);
        w(s.memory,s.observe,site,gp[esp]+offset,4,u(spill(fp.st(0))));
        fp.pop();
    }

    // 152E80 transforms the two movement components into the plane defined
    // by the object, then projects them into the new facing basis. The
    // direction and both input components can alias the two output vectors.
    void planar_input(Child axes,Child adjust) {
        gp[esi]=read(0x152ed2,gp[esi]+0x2c);
        gp[ecx]=read(0x152ed5,0x4ecbd0);
        gp[edx]=read(0x152edb,gp[ecx]+0x44);
        at(0x152ede); gp[esi]=flags.logic(gp[esi]&0xffff,4);
        at(0x152ee4); gp[eax]=gp[esi]*3;
        gp[eax]=read(0x152ee7,gp[edx]+4*gp[eax]+8);
        push(0x152eeb,gp[edi]);
        at(0x152eec); gp[edi]=gp[eax]+0x70;
        at(0x152eef); gp[esi]=gp[esp]+0x2c;
        at(0x152ef3); gp[eax]=gp[ebp];
        push(0x152ef5,0x152efa); axes(s);
        x[0]=scalar(0x152efa,gp[ebx]);
        x[1]=local(0x152efe,0x2c);
        x[2]=local(0x152f04,0x30);
        x[3]=local(0x152f0a,0x34);
        x[4]=scalar(0x152f10,gp[ebx]+4);
        register_block(s,[&](auto visit) {
            visit(0x152f15); x[1]=ordered_mul_ss(x[1],x[0]);
            visit(0x152f19); x[2]=ordered_mul_ss(x[2],x[0]);
            visit(0x152f1d); x[3]=ordered_mul_ss(x[3],x[0]);
        });
        x[0]=local(0x152f21,0x38);
        at(0x152f27); x[0]=ordered_mul_ss(x[0],x[4]);
        at(0x152f2b); x[0]=ordered_add_ss(x[0],x[1]);
        save(0x152f2f,0x20,0);
        x[0]=local(0x152f35,0x3c);
        at(0x152f3b); x[0]=ordered_mul_ss(x[0],x[4]);
        at(0x152f3f); x[0]=ordered_add_ss(x[0],x[2]);
        save(0x152f43,0x24,0);
        x[0]=local(0x152f49,0x40);
        push(0x152f4f,0);
        at(0x152f51); gp[eax]=gp[esp]+0x18;
        push(0x152f55,gp[eax]);
        at(0x152f56); x[0]=ordered_mul_ss(x[0],x[4]);
        at(0x152f5a); x[0]=ordered_add_ss(x[0],x[3]);
        push(0x152f5e,0);
        at(0x152f60); gp[esi]=gp[ebp];
        at(0x152f62); gp[eax]=gp[esp]+0x2c;
        save(0x152f66,0x34,0);
        push(0x152f6c,0x152f71); adjust(s);
        at(0x152f71); gp[esi]=gp[esp]+0x2c;
        at(0x152f75); gp[eax]=gp[esp]+0x14;
        push(0x152f79,0x152f7e); axes(s);
        project();
    }

    void project() {
        x[4]=local(0x152f7e,0x28);
        x[3]=local(0x152f84,0x24);
        x[1]=local(0x152f8a,0x34);
        x[0]=local(0x152f90,0x30);
        x[2]=local(0x152f96,0x20);
        register_block(s,[&](auto visit) {
            visit(0x152f9c); x[0]=ordered_mul_ss(x[0],x[3]);
            visit(0x152fa0); x[1]=ordered_mul_ss(x[1],x[4]);
            visit(0x152fa4); x[1]=ordered_add_ss(x[1],x[0]);
        });
        x[0]=local(0x152fa8,0x2c);
        at(0x152fae); x[0]=ordered_mul_ss(x[0],x[2]);
        at(0x152fb2); x[1]=ordered_add_ss(x[1],x[0]);
        x[0]=local(0x152fb6,0x40);
        at(0x152fbc); x[0]=ordered_mul_ss(x[0],x[4]);
        x[4]=local(0x152fc0,0x3c);
        at(0x152fc6); x[4]=ordered_mul_ss(x[4],x[3]);
        x[3]=local(0x152fca,0x38);
        register_block(s,[&](auto visit) {
            visit(0x152fd0); x[3]=ordered_mul_ss(x[3],x[2]);
            visit(0x152fd4); x[0]=ordered_add_ss(x[0],x[4]);
            visit(0x152fd8); x[0]=ordered_add_ss(x[0],x[3]);
            visit(0x152fdc); x[2]=x[0];
            visit(0x152fdf); x[3]=x[1];
            visit(0x152fe2); x[2]=ordered_mul_ss(x[2],x[0]);
            visit(0x152fe6); x[3]=ordered_mul_ss(x[3],x[1]);
            visit(0x152fea); x[2]=ordered_add_ss(x[2],x[3]);
        });
        const auto one=scalar(0x152fee,0x46a0d0);
        flags.scalar_compare(x[2],one,false);
        save(0x152ff5,12,1);
        save(0x152ffb,16,0);
        save(0x153001,0x48,2);
        pop(0x153007,edi);
        at(0x153008);
        if (!flags.cf && !flags.zf) clamp_length();
    }

    // Use the rounded SSE squared length, retain the x87 reciprocal root
    // until both stores and reload both single-precision components.
    void clamp_length() {
        fp.push(real(0x15300a,gp[esp]+0x44));
        at(0x15300e); fp.st(0)=root(fp.st(0));
        const auto one=real(0x153010,0x46a0d0);
        fp.st(0)=divide(one,fp.st(0));
        fp.push(real(0x153016,gp[esp]+8));
        at(0x15301a); fp.st(0)=mul(fp.st(0),fp.st(1));
        save_real(0x15301c,8);
        const auto other=real(0x153020,gp[esp]+12);
        fp.st(0)=mul(fp.st(0),other);
        save_real(0x153024,12);
        reload_movement();
    }
    void reload_movement() {
        x[0]=local(0x153028,12);
        x[1]=local(0x15302e,8);
    }

    void movement(Child active,Child axes,Child adjust) {
        at(0x152e80); gp[esp]=flags.minus(gp[esp],0x38,4);
        gp[ecx]=read(0x152e83,0x4f54f4);
        gp[edx]=read(0x152e89,gp[ecx]+0x44);
        push(0x152e8c,gp[ebp]);
        gp[ebp]=read(0x152e8d,gp[esp]+0x40);
        push(0x152e91,gp[esi]);
        register_block(s,[&](auto visit) {
            visit(0x152e92); gp[esi]=gp[eax];
            visit(0x152e94); gp[esi]=flags.logic(gp[esi]&0xffff,4);
            visit(0x152e9a); gp[esi]=flags.product(gp[esi],0x21c);
            visit(0x152ea0); gp[esi]=flags.plus(gp[esi],gp[edx],4);
            visit(0x152ea2); gp[edx]=gp[ebp];
        });
        gp[ecx]=read(0x152ea4,gp[edx]);
        store(0x152ea6,gp[esp]+16,4,gp[ecx]);
        gp[ecx]=read(0x152eaa,gp[edx]+4);
        gp[edx]=read(0x152ead,gp[edx]+8);
        store(0x152eb0,gp[esp]+20,4,gp[ecx]);
        gp[ecx]=read(0x152eb4,gp[ebx]);
        store(0x152eb6,gp[esp]+24,4,gp[edx]);
        gp[edx]=read(0x152eba,gp[ebx]+4);
        store(0x152ebd,gp[esp]+8,4,gp[ecx]);
        store(0x152ec1,gp[esp]+12,4,gp[edx]);
        push(0x152ec5,0x152eca); active(s);
        at(0x152eca); flags.logic(s.reg(eax,1,0),1);
        at(0x152ecc);
        if (flags.zf) reload_movement();
        else planar_input(axes,adjust);

        gp[eax]=read(0x153034,gp[esp]+0x48);
        gp[ecx]=read(0x153038,gp[esp]+16);
        gp[edx]=read(0x15303c,gp[esp]+20);
        store(0x153040,gp[eax],4,gp[ecx]);
        gp[ecx]=read(0x153042,gp[esp]+24);
        store(0x153046,gp[eax]+4,4,gp[edx]);
        store(0x153049,gp[eax]+8,4,gp[ecx]);
        gp[eax]=read(0x15304c,gp[esp]+0x4c);
        store(0x153050,gp[eax]+4,4,u(_mm_cvtss_f32(x[0])));
        at(0x153055); x[0]=_mm_setzero_ps();
        pop(0x153058,esi);
        store(0x153059,gp[eax],4,u(_mm_cvtss_f32(x[1])));
        store(0x15305d,gp[eax]+8,4,u(_mm_cvtss_f32(x[0])));
        pop(0x153062,ebp);
        at(0x153063); gp[esp]=flags.plus(gp[esp],0x38,4);
        finish(0x153066,12);
    }

    // 153070 computes the direction as (cos(yaw) cos(pitch),
    // sin(yaw) cos(pitch), sin(pitch)). Keep cos(pitch) on the x87 stack
    // across both rounded stores. Each trig operation publishes C1 and C2.
    template<bool cosine> void trig(Word site) {
        at(site);
        std::uint16_t status;
        const auto value=fp.st(0);
        fp.st(0)=cosine ? native_tu15_x87::fcos(value,status) : native_tu15_x87::fsin(value,status);
        fp.status=(fp.status&~0x600u)|(status&0x600u);
    }
    void facing(Child orient) {
        fp.push(real(0x15307f,gp[ebp]+8));
        gp[ecx]=read(0x153082,0x4f54f4);
        trig<true>(0x153088);
        gp[edx]=read(0x15308a,gp[ecx]+0x44);
        push(0x15308d,gp[esi]);
        at(0x15308e); gp[esi]=gp[eax];
        at(0x153090); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        push(0x153095,gp[edi]);
        at(0x153096); gp[eax]=flags.product(gp[eax],0x21c);
        fp.push(real(0x15309c,gp[ebp]+4));
        at(0x15309f); gp[eax]=flags.plus(gp[eax],gp[edx],4);
        trig<true>(0x1530a1);
        gp[eax]=read(0x1530a3,gp[eax]+0x2c);
        at(0x1530a6); flags.minus(gp[eax],~0u,4);
        at(0x1530a9); fp.st(0)=mul(fp.st(0),fp.st(1));
        save_real(0x1530ab,0x10);
        fp.push(real(0x1530af,gp[ebp]+4));
        trig<false>(0x1530b2);
        at(0x1530b4); fp.st(0)=mul(fp.st(0),fp.st(1));
        save_real(0x1530b6,0x14);
        at(0x1530ba); fp.st(0); fp.pop();
        fp.push(real(0x1530bc,gp[ebp]+8));
        trig<false>(0x1530bf);
        save_real(0x1530c1,0x18);
        at(0x1530c5);
        if (!flags.zf) {
            at(0x1530c7); gp[edx]=gp[esp]+0x10;
            push(0x1530cb,gp[edx]);
            push(0x1530cc,0x1530d1); orient(s);
        }
    }

    // Assemble the unit control record in source order. The record mixes
    // 16-bit fields with unaligned words and two copies of the direction.
    void pack() {
        gp[eax]=read(0x1530f3,gp[ebp]);
        gp[ecx]=read(0x1530f6,gp[esp]+0x14);
        gp[edx]=read(0x1530fa,gp[esp]+0x18);
        x[0]=scalar(0x1530fe,gp[ebp]+0x14);
        store(0x153103,gp[esp]+0x6c,4,gp[ecx]);
        store(0x153107,gp[esp]+0x78,4,gp[ecx]);
        gp[ecx]=read(0x15310b,gp[esp]+0x1c);
        store(0x15310f,gp[esp]+0x44,4,gp[eax]);
        gp[eax]=read(0x153113,gp[esp]+0x10);
        store(0x153117,gp[esp]+0x70,4,gp[edx]);
        store(0x15311b,gp[esp]+0x7c,4,gp[edx]);
        gp[edx]=read(0x15311f,gp[esp]+0x20);
        store(0x153123,gp[esp]+0x5c,4,gp[ecx]);
        gp[ecx]=read(0x153127,gp[esp]+0x28);
        store(0x15312b,gp[esp]+0x68,4,gp[eax]);
        store(0x15312f,gp[esp]+0x74,4,gp[eax]);
        gp[eax]=read(0x153133,gp[esp]+0x24);
        store(0x153137,gp[esp]+0x60,4,gp[edx]);
        gp[edx]=read(0x15313b,gp[esp]+0x2c);
        store(0x15313f,gp[esp]+0x48,4,gp[ecx]);
        gp[ecx]=read(0x153143,gp[ebp]+0x1e);
        store(0x153146,gp[esp]+0x64,4,gp[eax]);
        gp[eax]=read(0x15314a,gp[esp]+0x30);
        store(0x15314e,gp[esp]+0x4c,4,gp[edx]);
        s.set(edx,read(0x153152,gp[ebp]+0x22,2),2,0);
        store(0x153156,gp[esp]+0x3a,4,gp[ecx]);
        store(0x15315a,gp[esp]+0x50,4,gp[eax]);
        s.set(eax,read(0x15315e,gp[ebp]+0x24,2),2,0);
        store(0x153162,gp[esp]+0x3e,2,s.reg(edx,2,0));
        gp[edx]=read(0x153167,0x4ecbd0);
        gp[edx]=read(0x15316d,gp[edx]+0x44);
        save(0x153170,0x54,0);
        x[0]=scalar(0x153176,gp[ebp]+0x18);
        store(0x15317b,gp[esp]+0x40,2,s.reg(eax,2,0));
        gp[eax]=read(0x153180,gp[esp]+0xb4);
        register_block(s,[&](auto visit) {
            visit(0x153187); gp[esi]=gp[ebp]+0x34;
            visit(0x15318a); gp[ecx]=9;
            visit(0x15318f); gp[edi]=gp[esp]+0x8c;
        });
        save(0x153196,0x58,0);
        store(0x15319c,gp[esp]+0x34,4,0x6000086);
        store(0x1531a4,gp[esp]+0x38,2,0);

        // REP MOVSD also observes the final zero count. An overlapping
        // source must see previous stores, including a backwards copy.
        at(0x1531ab);
        while (gp[ecx]) {
            const auto value=r(s.memory,gp[esi],4);
            w(s.memory,s.observe,0x1531ab,gp[edi],4,value);
            const auto delta=(s.other_flags&1024u) ? -4u : 4u;
            gp[esi]+=delta;
            gp[edi]+=delta;
            --gp[ecx];
            at(0x1531ab);
        }
    }

    void submit(Child apply) {
        at(0x1531ad); gp[ecx]=gp[eax];
        at(0x1531af); gp[ecx]=flags.logic(gp[ecx]&0xffff,4);
        pop(0x1531b5,edi);
        at(0x1531b6); gp[ecx]*=3;
        gp[ecx]=read(0x1531b9,gp[edx]+gp[ecx]*4+8);
        s.set(edx,read(0x1531bd,gp[ebp]+0x58,1),1,0);
        pop(0x1531c0,esi);
        at(0x1531c1); gp[ecx]=flags.plus(gp[ecx],0x134,4);
        pop(0x1531c7,ebp);
        at(0x1531c8); flags.logic(s.reg(edx,1,0),1);
        gp[edx]=read(0x1531ca,gp[ecx]);
        pop(0x1531cc,ebx);
        at(0x1531cd);
        if (flags.zf) {
            at(0x1531e9); gp[edx]=flags.logic(gp[edx]&0xbfffffffu,4);
            store(0x1531ef,gp[ecx],4,gp[edx]);
            at(0x1531f1); gp[ecx]=gp[esp]+0x24;
            push(0x1531f5,0x1531fa); apply(s);
            at(0x1531fa); gp[esp]=flags.plus(gp[esp],0xa0,4);
            finish(0x153200,8);
        } else {
            at(0x1531cf); gp[edx]=flags.logic(gp[edx]|0x40000000u,4);
            store(0x1531d5,gp[ecx],4,gp[edx]);
            at(0x1531d7); gp[ecx]=gp[esp]+0x24;
            push(0x1531db,0x1531e0); apply(s);
            at(0x1531e0); gp[esp]=flags.plus(gp[esp],0xa0,4);
            finish(0x1531e6,8);
        }
    }
    void control(Child orient,Child move,Child initialize,Child apply) {
        at(0x153070); gp[esp]=flags.minus(gp[esp],0xa0,4);
        push(0x153076,gp[ebx]);
        push(0x153077,gp[ebp]);
        gp[ebp]=read(0x153078,gp[esp]+0xb0);
        facing(orient);
        at(0x1530d1); gp[eax]=gp[esp]+0x28;
        push(0x1530d5,gp[eax]);
        at(0x1530d6); gp[ecx]=gp[esp]+0x20;
        push(0x1530da,gp[ecx]);
        at(0x1530db); gp[edx]=gp[esp]+0x18;
        at(0x1530df); gp[ebx]=gp[ebp]+12;
        push(0x1530e2,gp[edx]);
        at(0x1530e3); gp[eax]=gp[esi];
        push(0x1530e5,0x1530ea); move(s);
        at(0x1530ea); gp[edx]=gp[esp]+0x34;
        push(0x1530ee,0x1530f3); initialize(s);
        pack();
        submit(apply);
    }
};
} // namespace halo2::native_control_vectors

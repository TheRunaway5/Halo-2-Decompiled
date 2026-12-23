#pragma once

#include "rendering/models/native_tu15_lightmap_hit_frame.hpp"

namespace halo2::native_model_bitmap {

// D4375..D46E8 covers BSP hits, including instanced geometry. The frame
// belongs to D4350. Only a failed section lookup rejoins its D4F79 exit.
template<class State> struct BspHit : HitFrame<State> {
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
    using Base::x;
    using Base::invoke;
    using Base::scalar;
    using Base::save;

    bool find_section() {
        at(0xd4375); gp[eax]=gp[esp]+0x20;
        push(0xd4379,gp[eax]);
        at(0xd437a); gp[edx]=gp[ebp];
        store(0xd437c,gp[esp]+0x24,4,0);
        invoke(0xd4384,calls.run_d42b0);
        at(0xd4389); flags.logic(gp[eax]&255,1);
        at(0xd438b); return !flags.zf;
    }

    bool default_lighting() {
        gp[eax]=read(0xd4391,gp[ebp]+0x20);
        gp[edx]=read(0xd4394,gp[esp]+0x20);
        at(0xd4398); gp[ecx]=9*gp[eax];
        gp[eax]=read(0xd439b,gp[edx]+4);
        at(0xd439e); gp[eax]+=8*gp[ecx];
        store(0xd43a1,gp[esp]+0x24,4,gp[eax]);
        gp[eax]=read(0xd43a5,gp[eax],2);
        invoke(0xd43a8,calls.run_1404d0);
        at(0xd43ad); flags.logic(gp[eax]&255,1);
        at(0xd43af); return !flags.zf;
    }

    void return_default() {
        s.set(eax,read(0xd43b1,gp[esp]+0xb0,1),1);
        at(0xd43b8); flags.logic(gp[eax]&255,1);
        at(0xd43ba);
        if (!flags.zf) {
            gp[eax]=read(0xd43bc,gp[esp]+0xa8);
            at(0xd43c3); x[0]=_mm_setzero_ps();
            at(0xd43c6); gp[ecx]=0xff404040;
            save(0xd43cb,gp[eax],0);
            save(0xd43cf,gp[eax]+4,0);
            x[0]=scalar(0xd43d4,0x46a0dc);
            store(0xd43dc,gp[eax]+12,4,gp[ecx]);
            store(0xd43df,gp[eax]+16,4,gp[ecx]);
            save(0xd43e2,gp[eax]+8,0);
        }
        pop(0xd43e7,edi);
        pop(0xd43e8,esi);
        pop(0xd43e9,ebp);
        at(0xd43ea); gp[eax]=flags.logic(0,4);
        pop(0xd43ec,ebx);
        at(0xd43ed); gp[esp]=flags.plus(gp[esp],0x90,4);
        finish(0xd43f3,16);
    }

    // Ordinary and instanced geometry select different signed lightmap
    // index pairs. A nonzero instance field bypasses both index loads.
    void select_lightmap() {
        at(0xd43f6); x[0]=_mm_setzero_ps();
        gp[ecx]=read(0xd43f9,0x4ecc14);
        gp[edi]=read(0xd43ff,gp[ebp]+4);
        gp[eax]=read(0xd4402,gp[ecx]+0x84);
        register_block(s,[&](auto step) {
            step(0xd4408); gp[esi]=flags.logic(~0u,4);
            step(0xd440b); gp[ebx]=flags.logic(~0u,4);
            step(0xd440e); flags.minus(gp[edi],~0u,4);
        });
        save(0xd4411,gp[esp]+0x88,0);
        save(0xd441a,gp[esp]+0x64,0);
        save(0xd4420,gp[esp]+0x4c,0);
        save(0xd4426,gp[esp]+0x48,0);
        store(0xd442c,gp[esp]+0x50,4,gp[eax]);
        at(0xd4430);
        if (flags.zf) {
            gp[ecx]=read(0xd445a,gp[ebp]);
            gp[edx]=read(0xd445d,gp[eax]+0x2c);
            at(0xd4460); gp[eax]=gp[edx]+gp[ecx]*4;
        } else {
            gp[ecx]=read(0xd4432,0x4ecc18);
            gp[ecx]=read(0xd4438,gp[ecx]+0x144);
            at(0xd443e); gp[edx]=gp[edi];
            at(0xd4440); gp[edx]=flags.product(gp[edx],0x58);
            flags.minus(read(0xd4443,gp[edx]+gp[ecx]+0x56,2),0,2);
            at(0xd4449);
            if (!flags.zf) {
                store(0xd444b,gp[esp]+0x13,1,1);
                at(0xd4450); return;
            }
            gp[edx]=read(0xd4452,gp[eax]+0x4c);
            at(0xd4455); gp[eax]=gp[edx]+gp[edi]*4;
            at(0xd4458);
        }
        gp[ebx]=(read(0xd4463,gp[eax]+2,1)^0x80u)-0x80u;
        gp[esi]=(read(0xd4467,gp[eax],2)^0x8000u)-0x8000u;
        store(0xd446a,gp[esp]+0x13,1,0);
    }

    void prepare_samples() {
        gp[eax]=read(0xd446f,gp[esp]+0x24);
        gp[ecx]=(read(0xd4473,gp[eax]+4,2)^0x8000u)-0x8000u;
        gp[edx]=read(0xd4477,0x4ecc18);
        gp[eax]=read(0xd447d,gp[edx]+0xa8);
        at(0xd4483); gp[ecx]=flags.shift(gp[ecx],5,4);
        at(0xd4486); gp[ecx]=flags.plus(gp[ecx],gp[eax],4);
        invoke(0xd4488,calls.run_140510);
        store(0xd448d,gp[esp]+0x54,4,gp[eax]);

        // Preserve the interleaved loads of the direction and color
        // defaults, including the branch byte read before the last store.
        gp[eax]=read(0xd4491,0x474d10);
        gp[ecx]=read(0xd4496,gp[eax]);
        gp[edx]=read(0xd4498,gp[eax]+4);
        gp[eax]=read(0xd449b,gp[eax]+8);
        store(0xd449e,gp[esp]+0x68,4,gp[ecx]);
        gp[ecx]=read(0xd44a2,0x474c94);
        store(0xd44a8,gp[esp]+0x6c,4,gp[edx]);
        gp[edx]=read(0xd44ac,gp[ecx]);
        store(0xd44ae,gp[esp]+0x14,4,gp[edx]);
        gp[edx]=read(0xd44b2,0x474c8c);
        store(0xd44b8,gp[esp]+0x70,4,gp[eax]);
        gp[eax]=read(0xd44bc,gp[ecx]+4);
        store(0xd44bf,gp[esp]+0x18,4,gp[eax]);
        gp[ecx]=read(0xd44c3,gp[ecx]+8);
        store(0xd44c6,gp[esp]+0x1c,4,gp[ecx]);
        gp[eax]=read(0xd44ca,gp[edx]);
        store(0xd44cc,gp[esp]+0x34,4,gp[eax]);
        gp[ecx]=read(0xd44d0,gp[edx]+4);
        s.set(eax,read(0xd44d3,gp[esp]+0x13,1),1);
        at(0xd44d7); flags.logic(gp[eax]&255,1);
        store(0xd44d9,gp[esp]+0x38,4,gp[ecx]);
        gp[edx]=read(0xd44dd,gp[edx]+8);
        store(0xd44e0,gp[esp]+0x3c,4,gp[edx]);
    }

    void scene_color() {
        gp[edx]=read(0xd44e6,gp[ebp]+0x34);
        at(0xd44e9); gp[eax]=gp[esp]+0x4c;
        push(0xd44ed,gp[eax]);
        gp[eax]=read(0xd44ee,gp[ebp]+0x30);
        at(0xd44f1); gp[ecx]=gp[esp]+0x4c;
        push(0xd44f5,gp[ecx]);
        gp[ecx]=read(0xd44f6,gp[ebp]+0x28);
        push(0xd44f9,gp[edx]);
        gp[edx]=read(0xd44fa,gp[esp]+0x2c);
        push(0xd44fe,gp[eax]);
        push(0xd44ff,gp[ecx]);
        push(0xd4500,gp[edx]);
        invoke(0xd4501,calls.run_d5130);
        gp[eax]=read(0xd4506,gp[esp]+0x4c);
        gp[ecx]=read(0xd450a,gp[esp]+0x48);
        gp[edx]=read(0xd450e,gp[esp]+0xac);
        push(0xd4515,gp[eax]);
        push(0xd4516,gp[ecx]);
        push(0xd4517,gp[ebx]);
        push(0xd4518,gp[esi]);
        push(0xd4519,gp[edx]);
        at(0xd451a); gp[ebx]=gp[esp]+0x48;
        invoke(0xd451e,calls.run_d54d0);
        store(0xd4523,gp[esp]+0x24,4,gp[eax]);
        at(0xd4527);
    }

    void instance_color() {
        gp[ecx]=read(0xd4529,gp[esp]+0x50);
        push(0xd452d,~0u);
        at(0xd452f); s.set(edx,1,1);
        at(0xd4531); gp[eax]=gp[edi];
        invoke(0xd4533,calls.run_d5ae0);
        at(0xd4538); flags.logic(gp[eax],4);
        at(0xd453a);
        if (flags.zf) {
            store(0xd4561,gp[esp]+0x24,4,1);
            return;
        }
        gp[ecx]=read(0xd453c,gp[ebp]+0x34);
        gp[edx]=read(0xd453f,gp[ebp]+0x30);
        push(0xd4542,gp[ecx]);
        gp[ecx]=read(0xd4543,gp[esp]+0x24);
        push(0xd4547,gp[edx]);
        gp[edx]=read(0xd4548,gp[ebp]+0x28);
        push(0xd454b,gp[ecx]);
        at(0xd454c); gp[ebx]=gp[esp]+0x40;
        at(0xd4550); gp[ecx]=gp[eax];
        invoke(0xd4552,calls.run_d5b70);
        store(0xd4557,gp[esp]+0x24,4,0);
        at(0xd455f);
    }

    void bitmap_color() {
        gp[edx]=read(0xd4569,gp[ebp]+0x34);
        gp[eax]=read(0xd456c,gp[ebp]+0x30);
        gp[ecx]=read(0xd456f,gp[esp]+0x20);
        push(0xd4573,gp[edx]);
        push(0xd4574,gp[eax]);
        gp[eax]=read(0xd4575,gp[ebp]+0x28);
        at(0xd4578); gp[edi]=gp[esp]+0x90;
        at(0xd457f); gp[ebx]=gp[esp]+0x6c;
        invoke(0xd4583,calls.run_d5300);
        gp[ecx]=read(0xd4588,gp[esp]+0x88);
        gp[edx]=read(0xd458f,gp[esp]+0x64);
        gp[eax]=read(0xd4593,gp[esp]+0xac);
        push(0xd459a,gp[ecx]);
        push(0xd459b,gp[edx]);
        push(0xd459c,gp[eax]);
        // The inline bitmap adapter observes this exact sequence once.
        bitmap_instruction(s,0xd459d); gp[eax]=r(s.memory,gp[esp]+0x60,4);
        bitmap_instruction(s,0xd45a1); gp[edi]=gp[esp]+0x20;
        bitmap_instruction(s,0xd45a5); s.push(0xd45a5,0xd45aa);
        calls.run_d5610(s);
        at(0xd45aa); flags.logic(gp[eax]&255,1);
        at(0xd45ac);
        if (flags.zf) {
            x[0]=scalar(0xd45ae,0x46a0cc);
            save(0xd45b6,gp[esp]+0x1c,0);
            save(0xd45bc,gp[esp]+0x18,0);
            save(0xd45c2,gp[esp]+0x14,0);
        }
    }

    void sample_direction() {
        gp[ecx]=read(0xd45c8,gp[ebp]+0x34);
        gp[edx]=read(0xd45cb,gp[ebp]+0x30);
        gp[eax]=read(0xd45ce,gp[esp]+0x20);
        gp[ebx]=read(0xd45d2,gp[ebp]+0x28);
        push(0xd45d5,gp[ecx]);
        push(0xd45d6,gp[edx]);
        push(0xd45d7,gp[eax]);
        at(0xd45d8); gp[esi]=gp[esp]+0x74;
        invoke(0xd45dc,calls.run_d5700);
    }

    // COMISS / JBE leaves unordered samples and signed zero in memory.
    // The first channel alone loads the upper bound between CMP and JBE.
    template<Word pc,Word offset> void clamp_channel() {
        x[2]=scalar(pc,gp[esp]+offset);
        at(pc+6); flags.scalar_compare(x[0],x[2],false);
        if constexpr (pc==0xd45e4) x[1]=scalar(0xd45ed,0x46a0d0);
        constexpr Word branch=pc+(pc==0xd45e4 ? 17 : 9);
        at(branch);
        if (!flags.cf && !flags.zf) {
            save(branch+2,gp[esp]+offset,0);
            at(branch+8); return;
        }
        at(branch+10); flags.scalar_compare(x[2],x[1],false);
        at(branch+13);
        if (!flags.cf && !flags.zf) save(branch+15,gp[esp]+offset,1);
    }

    void pack_result() {
        at(0xd45e1); x[0]=_mm_setzero_ps();
        clamp_channel<0xd45e4,0x14>();
        clamp_channel<0xd460a,0x18>();
        clamp_channel<0xd4628,0x1c>();
        clamp_channel<0xd4646,0x34>();
        clamp_channel<0xd4664,0x38>();
        clamp_channel<0xd4682,0x3c>();
        at(0xd46a0); gp[ecx]=gp[esp]+0x14;
        push(0xd46a4,gp[ecx]);
        invoke(0xd46a5,calls.run_1349e0);
        gp[ecx]=read(0xd46aa,gp[esp]+0xac);
        at(0xd46b1); gp[edx]=gp[esp]+0x38;
        push(0xd46b5,gp[edx]);
        store(0xd46b6,gp[ecx]+12,4,gp[eax]);
        invoke(0xd46b9,calls.run_1349e0);
        gp[edx]=read(0xd46be,gp[esp]+0x74);
        at(0xd46c2); gp[esp]=flags.plus(gp[esp],8,4);
        store(0xd46c5,gp[ecx]+16,4,gp[eax]);
        gp[eax]=read(0xd46c8,gp[esp]+0x68);
        pop(0xd46cc,edi);
        store(0xd46cd,gp[ecx],4,gp[eax]);
        gp[eax]=read(0xd46cf,gp[esp]+0x6c);
        pop(0xd46d3,esi);
        store(0xd46d4,gp[ecx]+4,4,gp[edx]);
        pop(0xd46d7,ebp);
        store(0xd46d8,gp[ecx]+8,4,gp[eax]);
        gp[eax]=read(0xd46db,gp[esp]+0x18);
        pop(0xd46df,ebx);
        at(0xd46e0); gp[esp]=flags.plus(gp[esp],0x90,4);
        finish(0xd46e6,16);
    }

    bool process() {
        if (!find_section()) return false;
        if (default_lighting()) {
            return_default();
            return true;
        }
        select_lightmap();
        prepare_samples();
        at(0xd44e4);
        if (flags.zf) scene_color();
        else instance_color();
        bitmap_color();
        sample_direction();
        pack_result();
        return true;
    }
};

} // namespace halo2::native_model_bitmap

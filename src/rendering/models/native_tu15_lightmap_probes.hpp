#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"

namespace halo2::native_model_bitmap {

// 14DA70 copies the probe origin to EDI and traces into a local hit record.
// Both queries use the same record. The output pointer lives in EBP once
// the routine starts using its argument's low byte for the result.
template<class State> struct LightmapProbes : Frame<State,0> {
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
    using Dispatch=void (*)(State&,Word,Word,bool);
    using Child=void (*)(State&);
    decltype(WorldState::xmm)& x=s.xmm;

    void prepare_origin() {
        at(0x14da70); gp[esp]=flags.minus(gp[esp],0x64,4);
        push(0x14da73,gp[ebx]);
        at(0x14da74); gp[ebx]=flags.logic(~0u,4);
        at(0x14da77); s.set(eax,flags.minus(0,gp[eax]&255,1),1);
        push(0x14da79,gp[ebp]);
        gp[ebp]=read(0x14da7a,gp[esp]+0x7c);
        push(0x14da7e,gp[esi]);
        gp[esi]=read(0x14da7f,gp[ecx]);
        at(0x14da81); gp[edx]=gp[edi];
        store(0x14da83,gp[edx],4,gp[esi]);
        gp[esi]=read(0x14da85,gp[ecx]+4);
        // The carry from NEG AL selects the initial collision mask.
        register_block(s,[&](auto step) {
            step(0x14da88); gp[eax]=flags.borrow(gp[eax],gp[eax],4);
            step(0x14da8a); gp[eax]=flags.logic(gp[eax]&0x3ffff400,4);
            step(0x14da8f); gp[eax]=flags.plus(gp[eax],0x4800c0d,4);
        });
        store(0x14da94,gp[edx]+4,4,gp[esi]);
        gp[ecx]=read(0x14da97,gp[ecx]+8);
        store(0x14da9a,gp[esp]+12,4,gp[eax]);
        gp[eax]=read(0x14da9e,0x4ecc14);
        at(0x14daa3); flags.logic(gp[eax],4);
        store(0x14daa5,gp[esp]+0x38,2,gp[ebx]&0xffff);
        store(0x14daaa,gp[esp]+0x80,1,0);
        store(0x14dab2,gp[edx]+8,4,gp[ecx]);
    }

    bool matching_lightmap() {
        at(0x14dab5); if (flags.zf) return false;
        gp[ecx]=read(0x14dab7,gp[eax]+0x80);
        at(0x14dabd); flags.logic(gp[ecx],4);
        at(0x14dabf); if (flags.zf || flags.sf!=flags.of) return false;
        gp[ecx]=read(0x14dac1,0x4ecc18);
        at(0x14dac7); flags.logic(gp[ecx],4);
        at(0x14dac9); if (flags.zf) return false;
        gp[eax]=read(0x14dacb,gp[eax]+0x84);
        flags.minus(read(0x14dad1,gp[eax]+0x1c),gp[ebx],4);
        at(0x14dad4); if (flags.zf) return false;
        gp[edx]=read(0x14dad6,gp[eax]+4);
        flags.minus(gp[edx],read(0x14dad9,gp[ecx]+8),4);
        at(0x14dadc); return flags.zf;
    }

    bool primary_query(Dispatch dispatch) {
        gp[ecx]=read(0x14db00,gp[esp]+0x78);
        gp[esi]=read(0x14db04,gp[esp]+0x74);
        gp[edx]=read(0x14db08,gp[esp]+12);
        at(0x14db0c); gp[eax]=gp[esp]+0x14;
        push(0x14db10,gp[eax]);
        push(0x14db11,gp[ebx]);
        push(0x14db12,gp[ecx]);
        push(0x14db13,gp[esi]);
        push(0x14db14,gp[edi]);
        push(0x14db15,gp[edx]);
        push(0x14db16,0x14db1b);
        // The six inputs still occupy their source registers after CALL.
        // A write callback may have changed the stored packet.
        const native_frame_collision_ray::Arguments args{
            gp[esp],gp[edx],gp[edi],gp[esi],gp[ecx],gp[ebx],gp[eax]};
        if (!native_frame_collision_ray::Scope::invoke(s,0x14db16,args,false))
            dispatch(s,0x16c620,0x14db16,false);
        at(0x14db1b); flags.logic(gp[eax]&255,1);
        at(0x14db1d); return !flags.zf;
    }

    bool skip_object() {
        gp[edx]=read(0x14db2f,0x4ecbd0);
        gp[edx]=read(0x14db35,gp[edx]+0x44);
        register_block(s,[&](auto step) {
            step(0x14db38); gp[eax]=gp[ecx];
            step(0x14db3a); gp[eax]=flags.logic(gp[eax]&0xffff,4);
            step(0x14db3f); gp[eax]*=3;
        });
        gp[eax]=read(0x14db42,gp[edx]+gp[eax]*4+8);
        flags.minus(read(0x14db46,gp[eax]+0xaa,1),6,1);
        at(0x14db4d); if (!flags.zf) return false;
        gp[eax]=read(0x14db4f,gp[eax]);
        gp[edx]=read(0x14db51,0x4f0414);
        register_block(s,[&](auto step) {
            step(0x14db57); gp[eax]=flags.logic(gp[eax]&0xffff,4);
            step(0x14db5c); gp[eax]=flags.shift(gp[eax],4,4);
        });
        gp[eax]=read(0x14db5f,gp[eax]+gp[edx]+8);
        flags.minus(read(0x14db63,gp[eax]+0xc0,2),2,2);
        at(0x14db6b); return !flags.zf;
    }

    bool object_lookup(Dispatch dispatch) {
        at(0x14db71); gp[edx]=gp[ebp]+16;
        push(0x14db74,gp[edx]);
        at(0x14db75); gp[esi]=gp[ebp]+12;
        push(0x14db78,gp[esi]);
        at(0x14db79); s.set(ebx,flags.logic(0,1),1);
        this->call(0x14db7b,0x14db80,0xc19d0,dispatch);
        at(0x14db80); flags.logic(gp[eax]&255,1);
        at(0x14db82); return !flags.zf;
    }

    // The second query also changes the mask for later primary queries.
    bool secondary_query(Dispatch dispatch) {
        at(0x14db90); gp[eax]=gp[esp]+0x14;
        push(0x14db94,gp[eax]);
        push(0x14db95,~0u);
        push(0x14db97,~0u);
        push(0x14db99,gp[esi]);
        push(0x14db9a,gp[edi]);
        push(0x14db9b,0x4800005);
        store(0x14dba0,gp[esp]+0x24,4,0x4800005);
        push(0x14dba8,0x14dbad);
        const native_frame_collision_ray::Arguments args{
            gp[esp],0x4800005,gp[edi],gp[esi],~0u,~0u,gp[eax]};
        if (!native_frame_collision_ray::Scope::invoke(s,0x14dba8,args,false))
            dispatch(s,0x16c620,0x14dba8,false);
        at(0x14dbad); flags.logic(gp[eax]&255,1);
        at(0x14dbaf); return !flags.zf;
    }

    bool save_result() {
        at(0x14dbbc); flags.logic(gp[eax]&255,1);
        store(0x14dbbe,gp[esp]+0x80,1,gp[eax]&255);
        at(0x14dbc5); return !flags.zf;
    }

    bool resolve_hit(Dispatch dispatch,Child object,Child surface) {
        gp[ecx]=read(0x14db23,gp[esp]+0x54);
        at(0x14db27); flags.minus(gp[ecx],gp[ebx],4);
        at(0x14db29);
        if (!flags.zf) {
            if (skip_object()) {
                at(0x14db6d); s.set(ebx,1,1);
                at(0x14db6f);
            } else if (object_lookup(dispatch)) {
                gp[ecx]=read(0x14dc22,gp[esi]);
                push(0x14dc24,gp[ebp]);
                push(0x14dc25,gp[ecx]);
                at(0x14dc26); gp[edx]=gp[esp]+0x1c;
                push(0x14dc2a,gp[edx]);
                push(0x14dc2b,0x14dc30); object(s);
                gp[esi]=read(0x14dc30,gp[esp]+0x74);
                at(0x14dc34);
                return save_result();
            } else {
                gp[esi]=read(0x14db88,gp[esp]+0x74);
            }
            at(0x14db8c); flags.logic(gp[ebx]&255,1);
            at(0x14db8e); if (!flags.zf || !secondary_query(dispatch)) return false;
        }
        push(0x14dbb1,gp[ebp]);
        at(0x14dbb2); gp[eax]=gp[esp]+0x18;
        push(0x14dbb6,gp[eax]);
        push(0x14dbb7,0x14dbbc); surface(s);
        return save_result();
    }

    __m128 scalar(Word site,Word address) {
        return _mm_set_ss(f(read(site,address)));
    }
    void advance_axis(Word offset,Word multiply,Word add,Word write) {
        at(multiply); x[1]=native_tu15_leaves::ordered_mul_ss(x[1],x[0]);
        x[1]=native_tu15_leaves::ordered_add_ss(x[1],scalar(add,gp[edi]+offset));
        store(write,gp[edi]+offset,4,u(_mm_cvtss_f32(x[1])));
    }
    bool advance() {
        flags.logic(read(0x14dbc7,gp[esp]+0x6c,1)&1,1);
        at(0x14dbcc); if (flags.zf) return false;
        gp[eax]=read(0x14dbce,gp[esp]+16);
        at(0x14dbd2); gp[eax]=flags.increment(gp[eax],4,false);
        at(0x14dbd3); flags.minus(gp[eax],3,4);
        store(0x14dbd6,gp[esp]+16,4,gp[eax]);
        at(0x14dbda); if (flags.sf==flags.of) return false;

        // A store to the origin may change the next direction component.
        x[1]=scalar(0x14dbdc,gp[esi]);
        x[0]=scalar(0x14dbe0,0x46a444);
        advance_axis(0,0x14dbe8,0x14dbec,0x14dbf0);
        x[1]=scalar(0x14dbf4,gp[esi]+4);
        advance_axis(4,0x14dbf9,0x14dbfd,0x14dc02);
        x[1]=scalar(0x14dc07,gp[esi]+8);
        advance_axis(8,0x14dc0c,0x14dc10,0x14dc15);
        at(0x14dc1a); gp[ebx]=flags.logic(~0u,4);
        at(0x14dc1d); return true;
    }

    void trace(Dispatch dispatch,Child object,Child surface) {
        prepare_origin();
        if (!matching_lightmap()) {
            pop(0x14dade,esi);
            pop(0x14dadf,ebp);
            at(0x14dae0); s.set(eax,flags.logic(0,1),1);
            pop(0x14dae2,ebx);
            at(0x14dae3); gp[esp]=flags.plus(gp[esp],0x64,4);
            return finish(0x14dae6,16);
        }
        store(0x14dae9,gp[ebp],4,gp[ebx]);
        store(0x14daec,gp[ebp]+4,4,gp[ebx]);
        store(0x14daef,gp[ebp]+8,4,gp[ebx]);
        store(0x14daf2,gp[esp]+16,4,0);
        at(0x14dafa); // LEA EBX,[EBX]
        do {
            if (!primary_query(dispatch) || resolve_hit(dispatch,object,surface)) break;
        } while (advance());
        s.set(eax,read(0x14dc36,gp[esp]+0x80,1),1);
        pop(0x14dc3d,esi);
        pop(0x14dc3e,ebp);
        pop(0x14dc3f,ebx);
        at(0x14dc40); gp[esp]=flags.plus(gp[esp],0x64,4);
        finish(0x14dc43,16);
    }
};

} // namespace halo2::native_model_bitmap

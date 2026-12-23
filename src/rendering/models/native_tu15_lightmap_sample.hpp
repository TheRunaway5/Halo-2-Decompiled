#pragma once

#include "rendering/models/native_tu15_model_bitmap.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"

namespace halo2::native_model_bitmap {

// D4F90 samples the active lightmap. Status 2 permits another probe.
// Keep the caller's last argument as the live count and the local index
// in memory so both children and store observers see the original frame.
template<class State> struct LightmapSample : Frame<State,0> {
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

    __m128 scalar(Word pc,Word address) {
        return _mm_set_ss(f(read(pc,address)));
    }
    void save(Word pc,Word address,unsigned lane) {
        store(pc,address,4,u(_mm_cvtss_f32(x[lane])));
    }

    void choose_probes() {
        // Bit 0 selects all five vectors. Otherwise the last argument is
        // read even when bit 2 is clear and the default vector replaces it.
        at(0xd4fa0);
        if (!flags.zf) {
            at(0xd4fa2); gp[esi]=0x44a7d8;
            store(0xd4fa7,gp[esp]+0x70,4,5);
            at(0xd4faf);
        } else {
            at(0xd4fb1); flags.logic(gp[eax]&4,1);
            gp[esi]=read(0xd4fb3,gp[esp]+0x70);
            at(0xd4fb7);
            if (flags.zf) {
                at(0xd4fb9); gp[esi]=0x44a7cc;
            }
            store(0xd4fbe,gp[esp]+0x70,4,1);
        }
    }

    bool matching_lightmap() {
        gp[eax]=read(0xd4fc6,0x4ecc14);
        at(0xd4fcb); flags.logic(gp[eax],4);
        at(0xd4fcd); if (flags.zf) return false;
        gp[ecx]=read(0xd4fd3,gp[eax]+0x80);
        at(0xd4fd9); flags.logic(gp[ecx],4);
        at(0xd4fdb); if (flags.zf || flags.sf!=flags.of) return false;
        gp[ecx]=read(0xd4fe1,0x4ecc18);
        at(0xd4fe7); flags.logic(gp[ecx],4);
        at(0xd4fe9); if (flags.zf) return false;
        gp[eax]=read(0xd4fef,gp[eax]+0x84);
        flags.minus(read(0xd4ff5,gp[eax]+0x1c),~0u,4);
        at(0xd4ff9); if (flags.zf) return false;
        gp[eax]=read(0xd4fff,gp[eax]+4);
        flags.minus(gp[eax],read(0xd5002,gp[ecx]+8),4);
        at(0xd5005); if (!flags.zf) return false;
        gp[eax]=read(0xd500b,gp[esp]+0x70);
        at(0xd500f); flags.logic(gp[eax],4);
        store(0xd5011,gp[esp]+8,4,0);
        at(0xd5019);
        return !flags.zf && flags.sf==flags.of;
    }

    // Trace from (point - direction * scale). The X store precedes the
    // point's Y read, and Z uses XMM0 after the last multiply by scale.
    void trace_probe(Child trace) {
        x[0]=scalar(0xd5029,0x46a180);
        x[1]=scalar(0xd5031,gp[esi]);
        x[2]=scalar(0xd5035,gp[ebx]);
        gp[edx]=read(0xd5039,gp[esp]+0x68);
        s.set(eax,read(0xd503d,gp[esp]+0x6c,1),1);
        register_block(s,[&](auto step) {
            step(0xd5041); x[1]=native_tu15_leaves::ordered_mul_ss(x[1],x[0]);
            step(0xd5045); x[2]=_mm_sub_ss(x[2],x[1]);
        });
        x[1]=scalar(0xd5049,gp[esi]+4);
        at(0xd504e); x[1]=native_tu15_leaves::ordered_mul_ss(x[1],x[0]);
        at(0xd5052); gp[ecx]=gp[esp]+0x28;
        push(0xd5056,gp[ecx]);
        save(0xd5057,gp[esp]+0x14,2);
        x[2]=scalar(0xd505d,gp[ebx]+4);
        at(0xd5062); x[2]=_mm_sub_ss(x[2],x[1]);
        x[1]=scalar(0xd5066,gp[esi]+8);
        push(0xd506b,1);
        at(0xd506d); x[1]=native_tu15_leaves::ordered_mul_ss(x[1],x[0]);
        x[0]=scalar(0xd5071,gp[ebx]+8);
        push(0xd5076,gp[edx]);
        at(0xd5077); x[0]=_mm_sub_ss(x[0],x[1]);
        push(0xd507b,gp[esi]);
        at(0xd507c); gp[edi]=gp[esp]+0x2c;
        at(0xd5080); gp[ecx]=gp[esp]+0x20;
        save(0xd5084,gp[esp]+0x24,2);
        save(0xd508a,gp[esp]+0x28,0);
        push(0xd5090,0xd5095); trace(s);
    }

    void sample_hit(Child shade) {
        gp[eax]=read(0xd5099,gp[esp]+0x6c);
        gp[ecx]=read(0xd509d,gp[esp]+0x64);
        gp[edx]=read(0xd50a1,gp[esp]+0x70);
        push(0xd50a5,gp[eax]);
        push(0xd50a6,gp[ecx]);
        push(0xd50a7,gp[edx]);
        at(0xd50a8); gp[eax]=gp[esp]+0x34;
        push(0xd50ac,gp[eax]);
        push(0xd50ad,0xd50b2); shade(s);
        at(0xd50b2); gp[ebp]=gp[eax];
    }

    template<Word pc> void result() {
        pop(pc,esi);
        at(pc+1); gp[eax]=gp[ebp];
        pop(pc+3,ebp);
        at(pc+4); gp[esp]=flags.plus(gp[esp],0x54,4);
        finish(pc+7,20);
    }

    void sample(Child trace,Child shade) {
        s.set(eax,read(0xd4f90,gp[esp]+4,1),1);
        at(0xd4f94); gp[esp]=flags.minus(gp[esp],0x54,4);
        at(0xd4f97); flags.logic(gp[eax]&1,1);
        push(0xd4f99,gp[ebp]);
        push(0xd4f9a,gp[esi]);
        at(0xd4f9b); gp[ebp]=2;
        choose_probes();
        if (!matching_lightmap()) return result<0xd50d7>();

        push(0xd501f,gp[edi]);
        do {
            at(0xd5020); flags.minus(gp[ebp],2,4);
            at(0xd5023); if (!flags.zf) break;
            trace_probe(trace);
            at(0xd5095); flags.logic(gp[eax]&255,1);
            at(0xd5097); if (!flags.zf) sample_hit(shade);

            // Even a successful probe advances the index and direction
            // before the next iteration examines the returned status.
            gp[eax]=read(0xd50b4,gp[esp]+12);
            gp[ecx]=read(0xd50b8,gp[esp]+0x74);
            register_block(s,[&](auto step) {
                step(0xd50bc); gp[eax]=flags.increment(gp[eax],4,false);
                step(0xd50bd); gp[esi]=flags.plus(gp[esi],12,4);
                step(0xd50c0); flags.minus(gp[eax],gp[ecx],4);
            });
            store(0xd50c2,gp[esp]+12,4,gp[eax]);
            at(0xd50c6);
        } while (flags.sf!=flags.of);
        pop(0xd50cc,edi);
        result<0xd50cd>();
    }
};

} // namespace halo2::native_model_bitmap

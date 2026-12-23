#pragma once
#include "physics/runtime/native_tu15_frame_resource_resident.hpp"

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"
#include "physics/runtime/native_tu15_register_block.hpp"

namespace halo2::native_decorator_producer {
using namespace native_tu15_contact;

// TU1.5 41630 walks the visible decorator cells, resolves each group's
// resources and queues the surviving groups with their two draw callbacks.
// Both providers route the six physical call targets through their own
// dispatcher. The callee owns the return word and any argument cleanup.
template<class State> struct Producer : Frame<State,0> {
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
    enum Register : unsigned { eax,ecx,edx,ebx,esp,ebp,esi,edi };

    static Word signed_byte(Word value) { return Word(std::int32_t(std::int8_t(value))); }
    static Word signed_half(Word value) { return Word(std::int32_t(std::int16_t(value))); }
    bool less() const { return flags.sf!=flags.of; }
    __m128 scalar(Word pc,Word address) { return _mm_set_ss(f(read(pc,address))); }

    // These callback tables live on the source stack even on the disabled
    // path. Keep the intervening BSP and enable reads in their original order.
    bool initialize() {
        at(0x41630); gp[esp]=flags.minus(gp[esp],0x70,4);
        at(0x41633); gp[eax]=0x4df90;
        store(0x41638,gp[esp]+0x5c,4,gp[eax]);
        store(0x4163c,gp[esp]+0x60,4,gp[eax]);
        at(0x41640); gp[eax]=0x4e0c0;
        store(0x41645,gp[esp]+0x64,4,gp[eax]);
        store(0x41649,gp[esp]+0x68,4,gp[eax]);
        store(0x4164d,gp[esp]+0x6c,4,gp[eax]);
        at(0x41651); gp[eax]=0x4ebc0;
        store(0x41656,gp[esp]+0x44,4,gp[eax]);
        store(0x4165a,gp[esp]+0x48,4,gp[eax]);
        gp[eax]=read(0x4165e,0x4ecc18);
        gp[edx]=read(0x41663,gp[eax]+0x238);
        s.set(eax,read(0x41669,0x4c6845,1),1);
        at(0x4166e); flags.logic(gp[eax],1);
        store(0x41670,gp[esp]+0x58,4,0x4de10);
        store(0x41678,gp[esp]+0x40,4,0x4e250);
        store(0x41680,gp[esp]+0x4c,4,0x4edd0);
        store(0x41688,gp[esp]+0x50,4,0x4ef90);
        store(0x41690,gp[esp]+0x54,4,0x4ef90);
        store(0x41698,gp[esp]+0x10,4,gp[edx]);
        at(0x4169c); return !flags.zf;
    }

    bool begin_cell() {
        gp[eax]=read(0x416d0,gp[edi]);
        at(0x416d2); gp[ecx]=gp[eax]*3u;
        gp[eax]=read(0x416d5,gp[edx]+0x24);
        register_block(s,[&](auto step) {
            step(0x416d8); gp[eax]+=gp[ecx]*8u;
            // Insert the cell ordinal in the low byte of the eventual key.
            step(0x416db); gp[ecx]=gp[ebp];
            step(0x416dd); gp[ecx]=flags.logic(gp[ecx]^gp[esi],4);
            step(0x416df); gp[ecx]=flags.logic(gp[ecx]&0xffu,4);
            step(0x416e5); gp[ebp]=flags.logic(gp[ebp]^gp[ecx],4);
            step(0x416e7); gp[ecx]=flags.logic(0,4);
        });
        flags.minus(read(0x416e9,gp[eax]+0x12,2),gp[ecx],2);
        store(0x416ed,gp[esp]+0x1c,4,gp[eax]);
        store(0x416f1,gp[esp]+0x14,4,gp[ecx]);
        at(0x416f5); return !flags.zf && !less();
    }

    bool resolve_group(Dispatch dispatch) {
        gp[eax]=read(0x41700,gp[eax]+0x14);
        at(0x41703); gp[eax]=flags.plus(gp[eax],gp[ecx],4);
        gp[ecx]=read(0x41705,gp[edx]+0x1c);
        at(0x41708); gp[eax]*=3u;
        at(0x4170b); gp[esi]=gp[ecx]+gp[eax]*8u;
        gp[ecx]=signed_half(read(0x4170e,gp[esi]+6,2));
        gp[eax]=read(0x41712,gp[edx]+0x14);
        at(0x41715); gp[ecx]=flags.product(gp[ecx],0x2c);
        at(0x41718); gp[ecx]=flags.plus(gp[ecx],gp[eax],4);
        s.set(eax,read(0x4171a,gp[esi],1),1);
        at(0x4171c); flags.logic(gp[eax],1);
        at(0x4171e); if (less()) return false;
        at(0x41724); gp[edx]=signed_byte(gp[eax]);
        flags.minus(gp[edx],read(0x41727,gp[ebx]+0x378),4);
        at(0x4172d); if (!less()) return false;
        flags.minus(read(0x41733,gp[esi]+0xa,2),0,2);
        at(0x41738); if (flags.zf || less()) return false;
        at(0x4173e); gp[eax]=3;
        if (!native_frame_resource_resident::transfer_live(s,0x41743u,0x41748u,gp[ecx]))
            this->call(0x41743,0x41748,0x130980,dispatch);
        at(0x41748); flags.logic(gp[eax],1);
        at(0x4174a); if (flags.zf) return false;

        // The cache call can change the record. Resolve the set again,
        // then validate class, permutation and bitmap indices in order.
        gp[eax]=signed_byte(read(0x41750,gp[esi],1));
        gp[ecx]=read(0x41753,gp[ebx]+0x37c);
        at(0x41759); gp[eax]=gp[ecx]+gp[eax]*8u;
        gp[eax]=read(0x4175c,gp[eax]+4);
        at(0x4175f); flags.minus(gp[eax],~0u,4);
        at(0x41762); if (flags.zf) return false;
        gp[edx]=read(0x41768,0x4f0414);
        gp[ecx]=read(0x4176e,gp[esi]+1,1);
        at(0x41772); gp[eax]=flags.logic(gp[eax]&0xffffu,4);
        at(0x41777); gp[eax]=flags.shift(gp[eax],4,4);
        gp[eax]=read(0x4177a,gp[eax]+gp[edx]+8);
        flags.minus(gp[ecx],read(0x4177e,gp[eax]+0x10),4);
        at(0x41781); if (!less()) return false;
        gp[edx]=read(0x41787,gp[eax]+0x14);
        at(0x4178a); gp[ecx]*=5u;
        at(0x4178d); gp[ebx]=gp[edx]+gp[ecx]*4u;
        gp[ecx]=read(0x41790,gp[esi]+2,1);
        flags.minus(gp[ecx],read(0x41794,gp[ebx]+0xc),4);
        at(0x41797); if (!less()) return false;
        gp[edx]=read(0x4179d,gp[ebx]+0x10);
        at(0x417a0); gp[ecx]*=5u;
        at(0x417a3); gp[ecx]=gp[edx]+gp[ecx]*8u;
        gp[edx]=read(0x417a6,gp[eax]);
        store(0x417a8,gp[esp]+0x2c,4,gp[ecx]);
        gp[ecx]=read(0x417ac,gp[ecx]+4,1);
        at(0x417b0); flags.minus(gp[ecx],gp[edx],4);
        at(0x417b2); if (!less()) return false;
        gp[eax]=read(0x417b8,gp[eax]+4);
        gp[ecx]=read(0x417bb,gp[eax]+gp[ecx]*8u+4);
        at(0x417bf); flags.minus(gp[ecx],~0u,4);
        store(0x417c2,gp[esp]+0x34,4,gp[ecx]);
        at(0x417c6); return !flags.zf;
    }

    // 3F210 expands the packed offset. Each component is physically
    // spilled and reloaded as (cell origin - 4) + expanded component.
    void sphere(Dispatch dispatch) {
        auto& x=s.xmm;
        gp[ecx]=read(0x417cc,gp[esi]+0x14);
        at(0x417cf); gp[edx]=gp[ecx];
        at(0x417d1); gp[edx]=flags.right(gp[edx],20,4,false);
        push(0x417d4,gp[edx]);
        register_block(s,[&](auto step) {
            step(0x417d5); gp[edx]=gp[ecx];
            step(0x417d7); gp[edx]=flags.right(gp[edx],10,4,false);
            step(0x417da); gp[edx]=flags.logic(gp[edx]&0x3ffu,4);
            step(0x417e0); gp[ecx]=flags.logic(gp[ecx]&0x3ffu,4);
            step(0x417e6); gp[eax]=gp[esp]+0x48;
        });
        this->call(0x417ea,0x417ef,0x3f210,dispatch);
        gp[ecx]=read(0x417ef,gp[eax]);
        x[0]=scalar(0x417f1,0x46a120);
        x[1]=scalar(0x417f9,gp[edi]+4);
        gp[edx]=read(0x417fe,gp[eax]+4);
        gp[eax]=read(0x41801,gp[eax]+8);
        at(0x41804); x[1]=_mm_sub_ss(x[1],x[0]);
        store(0x41808,gp[esp]+0x38,4,gp[ecx]);
        x[1]=native_tu15_leaves::ordered_add_ss(x[1],scalar(0x4180c,gp[esp]+0x38));
        gp[ecx]=read(0x41812,gp[esi]+3,1);
        s.set(esi,read(0x41816,gp[esi]+4,2),2);
        at(0x4181a); flags.minus(gp[esi],~0u,2);
        store(0x4181e,gp[esp]+0x38,4,u(_mm_cvtss_f32(x[1])));
        x[1]=scalar(0x41824,gp[edi]+8);
        at(0x41829); x[1]=_mm_sub_ss(x[1],x[0]);
        store(0x4182d,gp[esp]+0x3c,4,gp[edx]);
        x[1]=native_tu15_leaves::ordered_add_ss(x[1],scalar(0x41831,gp[esp]+0x3c));
        store(0x41837,gp[esp]+0x3c,4,u(_mm_cvtss_f32(x[1])));
        x[1]=scalar(0x4183d,gp[edi]+12);
        store(0x41842,gp[esp]+0x40,4,gp[eax]);
        at(0x41846); x[7]=_mm_cvtsi32_ss(x[7],si(gp[ecx]));
        x[7]=native_tu15_leaves::ordered_mul_ss(x[7],scalar(0x4184a,0x46aa28));
        at(0x41852); x[1]=_mm_sub_ss(x[1],x[0]);
        x[1]=native_tu15_leaves::ordered_add_ss(x[1],scalar(0x41856,gp[esp]+0x40));
        store(0x4185c,gp[esp]+0x30,4,u(_mm_cvtss_f32(x[7])));
        store(0x41862,gp[esp]+0x40,4,u(_mm_cvtss_f32(x[1])));
    }

    bool in_range(Dispatch dispatch) {
        gp[edx]=read(0x418aa,gp[esp]+0x2c);
        gp[esi]=read(0x418ae,gp[edx]+9,1);
        at(0x418b2); gp[eax]=gp[esp]+0x38;
        at(0x418b6); gp[ecx]=0x4c65c0;
        this->call(0x418bb,0x418c0,0x3ea20,dispatch);
        // The distance remains extended until the comparison. Equal and
        // unordered results take the same rejection branch.
        at(0x418c0); s.fp.st(0)=sub(s.fp.st(0),ext(f(r(s.memory,gp[esp]+0x30,4))));
        s.fp.push(ext(f(read(0x418c4,0x534550+gp[esi]*4u))));
        at(0x418cb); s.compare_and_pop(s.fp.st(1));
        at(0x418cd); (void)s.fp.st(0); s.fp.status&=~0x200u; s.fp.pop();
        at(0x418cf); return !flags.cf && !flags.zf;
    }

    void submit(Dispatch dispatch) {
        gp[eax]=read(0x418d1,gp[esp]+0x1c);
        gp[ecx]=read(0x418d5,gp[eax]+0x14);
        gp[edi]=read(0x418d8,gp[esp]+0x14);
        gp[eax]=read(0x418dc,gp[ebx]+4,1);
        at(0x418e0); gp[ecx]=flags.plus(gp[ecx],gp[edi],4);
        gp[edi]=read(0x418e2,gp[esp]+0x34);
        register_block(s,[&](auto step) {
            step(0x418e6); gp[ecx]=flags.shift(gp[ecx],8,4);
            step(0x418e9); gp[edx]=gp[ecx];
            step(0x418eb); gp[edx]=flags.logic(gp[edx]&0x3fffff00u,4);
            step(0x418f1); gp[esi]=flags.shift(gp[esi],30,4);
            step(0x418f4); gp[edx]=flags.logic(gp[edx]|gp[esi],4);
            step(0x418f6); gp[ebp]=flags.logic(gp[ebp]&0xffu,4);
            step(0x418fc); gp[eax]=flags.shift(gp[eax],2,4);
        });
        gp[ecx]=read(0x418ff,gp[esp]+gp[eax]+0x50);
        at(0x41903); gp[ebp]=flags.logic(gp[ebp]|gp[edx],4);
        gp[edx]=read(0x41905,gp[esp]+gp[eax]+0x68);
        push(0x41909,gp[ebp]);
        push(0x4190a,gp[ecx]);
        push(0x4190b,gp[edx]);
        push(0x4190c,0);
        push(0x4190e,~0u);
        push(0x41910,~0u);
        push(0x41912,0);
        push(0x41914,0x461c4000);
        at(0x41919); gp[eax]=flags.logic(0,4);
        this->call(0x4191b,0x41920,0x40e20,dispatch);
    }

    void visit_group(Dispatch dispatch) {
        if (!resolve_group(dispatch)) return;
        sphere(dispatch);
        at(0x41868); if (flags.zf) return;
        at(0x4186e); gp[esi]=signed_half(gp[esi]);
        push(0x41871,0x556e18);
        at(0x41876); gp[edx]=gp[esi];
        this->call(0x41878,0x4187d,0x134d00,dispatch);
        at(0x4187d); flags.logic(gp[eax],1);
        at(0x4187f); if (flags.zf) return;
        gp[eax]=signed_byte(read(0x41885,0x556e34+gp[esi],1));
        gp[edi]=read(0x4188c,0x556e18);
        at(0x41892); gp[edx]=gp[esp]+0x13;
        push(0x41896,gp[edx]);
        at(0x41897); gp[ecx]=gp[esp]+0x3c;
        push(0x4189b,gp[ecx]);
        store(0x4189c,gp[esp]+0x1b,1,0);
        this->call(0x418a1,0x418a6,0x167ef0,dispatch);
        at(0x418a6); flags.logic(gp[eax],1);
        at(0x418a8);
        if (!flags.zf && in_range(dispatch)) submit(dispatch);
        gp[edi]=read(0x41920,gp[esp]+0x18);
    }

    bool next_group() {
        gp[eax]=read(0x41924,gp[esp]+0x1c);
        gp[ecx]=read(0x41928,gp[esp]+0x14);
        gp[edx]=signed_half(read(0x4192c,gp[eax]+0x12,2));
        gp[ebx]=read(0x41930,gp[esp]+0x24);
        at(0x41934); gp[ecx]=flags.increment(gp[ecx],4,false);
        at(0x41935); flags.minus(gp[ecx],gp[edx],4);
        gp[edx]=read(0x41937,gp[esp]+0x20);
        store(0x4193b,gp[esp]+0x14,4,gp[ecx]);
        at(0x4193f); return less();
    }

    bool next_cell() {
        gp[eax]=read(0x41949,0x515f18);
        at(0x4194e); gp[esi]=flags.increment(gp[esi],4,false);
        at(0x4194f); gp[edi]=flags.plus(gp[edi],0x10,4);
        at(0x41952); flags.minus(gp[esi],gp[eax],4);
        store(0x41954,gp[esp]+0x28,4,gp[esi]);
        store(0x41958,gp[esp]+0x18,4,gp[edi]);
        at(0x4195c); return less();
    }

    void visit_cells(Dispatch dispatch) {
        push(0x416c1,gp[ebp]);
        gp[ebp]=read(0x416c2,gp[esp]+0x30);
        push(0x416c6,gp[edi]);
        at(0x416c7); gp[edi]=0x4d1f20;
        store(0x416cc,gp[esp]+0x18,4,gp[edi]);
        do {
            if (begin_cell()) {
                at(0x416fb);
                do { visit_group(dispatch); } while (next_group());
                gp[esi]=read(0x41945,gp[esp]+0x28);
            }
        } while (next_cell());
        pop(0x41962,edi);
        pop(0x41963,ebp);
    }

    void run(Dispatch dispatch) {
        if (initialize()) {
            gp[eax]=read(0x416a2,0x515f18);
            push(0x416a7,gp[ebx]);
            gp[ebx]=read(0x416a8,0x4ecc20);
            push(0x416ae,gp[esi]);
            at(0x416af); gp[esi]=flags.logic(0,4);
            at(0x416b1); flags.logic(gp[eax],4);
            store(0x416b3,gp[esp]+0x1c,4,gp[ebx]);
            store(0x416b7,gp[esp]+0x20,4,gp[esi]);
            at(0x416bb);
            if (!flags.zf && !less()) visit_cells(dispatch);
            pop(0x41964,esi);
            pop(0x41965,ebx);
        }
        at(0x41966); gp[esp]=flags.plus(gp[esp],0x70,4);
        finish(0x41969,0);
    }
};
} // namespace halo2::native_decorator_producer

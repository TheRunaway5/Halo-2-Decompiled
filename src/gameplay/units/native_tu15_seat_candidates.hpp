#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_register_block.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"

namespace halo2::native_seat_candidates {
using namespace native_tu15_contact;
using native_tu15_leaves::ordered_mul_ss;
enum Register : unsigned { eax,ecx,edx,ebx,esp,ebp,esi,edi };

template<class State> struct Seats : Frame<State,0> {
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

    static Word signed_word(Word v) { return Word(std::bit_cast<std::int16_t>(std::uint16_t(v))); }
    __m128 scalar(Word pc, Word address) { return _mm_set_ss(f(read(pc,address))); }
    long double real(Word pc, Word address) { return ext(f(read(pc,address))); }
    void save_real(Word pc, Word offset) {
        at(pc);
        w(s.memory,s.observe,pc,gp[esp]+offset,4,u(spill(fp.st(0))));
    }
    void add_pair(Word pc) {
        at(pc); fp.st(1)=add(fp.st(1),fp.st(0)); fp.pop();
    }
    void delta(Word load, Word subtract, Word a, Word b) {
        fp.push(real(load,a));
        const auto other=real(subtract,b);
        fp.st(0)=sub(fp.st(0),other);
    }
    void accumulate_spill(Word first, Word second, Word sum, Word offset) {
        fp.push(real(first,gp[esp]+offset));
        const auto value=real(second,gp[esp]+offset);
        fp.st(0)=mul(fp.st(0),value);
        add_pair(sum);
    }
    void normalize(Word first, Word scale, Word save, Word offset) {
        x[2]=scalar(first,gp[esp]+offset);
        at(scale); x[2]=ordered_mul_ss(x[2],x[0]);
        store(save,gp[esp]+offset,4,u(_mm_cvtss_f32(x[2])));
    }

    // CB582 measures the displacement between the marker and CD4A0's result.
    // X and Y each use *two* stack reads. Z multiplies the still-extended
    // difference by its rounded stack copy. An alias or observer may change
    // that copy. Keep the magnitude in extended precision for the epsilon test.
    void direction() {
        delta(0xcb582,0xcb584,gp[edi],gp[esp]+20);
        save_real(0xcb588,8); fp.pop();
        delta(0xcb58c,0xcb58f,gp[edi]+4,gp[esp]+24);
        save_real(0xcb593,12); fp.pop();
        delta(0xcb597,0xcb59a,gp[edi]+8,gp[esp]+28);
        save_real(0xcb59e,16);
        const auto z=real(0xcb5a2,gp[esp]+16);
        fp.st(0)=mul(fp.st(0),z);
        accumulate_spill(0xcb5a6,0xcb5aa,0xcb5ae,12);
        accumulate_spill(0xcb5b0,0xcb5b4,0xcb5b8,8);
        at(0xcb5ba); fp.st(0)=root(fp.st(0));
        save_real(0xcb5bc,0x34);
        at(0xcb5c0); fp.st(0)=std::fabs(fp.st(0));
        fp.push(real(0xcb5c2,0x46a0ec));
        at(0xcb5c8); s.compare_and_pop(fp.st(1));
        at(0xcb5ca); fp.pop();
        at(0xcb5cc);
        if (!flags.cf && !flags.zf) {
            at(0xcb611); x[1]=_mm_setzero_ps();
            return;
        }
        x[0]=scalar(0xcb5ce,0x46a0d0);
        x[1]=scalar(0xcb5d6,gp[esp]+0x34);
        at(0xcb5dc); x[0]=_mm_div_ss(x[0],x[1]);
        at(0xcb5e0); x[2]=x[0];
        x[2]=ordered_mul_ss(x[2],scalar(0xcb5e3,gp[esp]+8));
        store(0xcb5e9,gp[esp]+8,4,u(_mm_cvtss_f32(x[2])));
        normalize(0xcb5ef,0xcb5f5,0xcb5f9,12);
        normalize(0xcb5ff,0xcb605,0xcb609,16);
        at(0xcb60f);
    }

    // The parent passes both calls with their distinct source return
    // addresses. The direction-angle binding verifies each call site.
    bool in_range(Child first_angle, Child second_angle) {
        x[0]=scalar(0xcb614,gp[esi]+0x98);
        at(0xcb61c); flags.scalar_compare(x[0],x[1],false);
        at(0xcb61f); if (flags.cf || flags.zf) return false;
        gp[ecx]=read(0xcb625,gp[esp]+0x30);
        at(0xcb629); gp[ecx]=flags.plus(gp[ecx],0x168,4);
        at(0xcb62f); gp[eax]=gp[esp]+8;
        at(0xcb633); first_angle(s);
        x[1]=scalar(0xcb638,gp[esi]+0xa0);
        at(0xcb640); flags.scalar_compare(x[1],x[0],false);
        at(0xcb643); if (flags.cf) return false;
        gp[ecx]=read(0xcb649,gp[esp]+0x38);
        at(0xcb64d); gp[eax]=gp[esp]+8;
        at(0xcb651); second_angle(s);
        x[1]=scalar(0xcb656,0x46a2ec);
        at(0xcb65e); x[1]=_mm_sub_ss(x[1],x[0]);
        x[0]=scalar(0xcb662,gp[esi]+0x9c);
        at(0xcb66a); flags.scalar_compare(x[0],x[1],false);
        at(0xcb66d); return !flags.cf;
    }

    void square(Word load, Word product, unsigned lane) {
        at(load); fp.push(fp.st(lane));
        at(product); fp.st(0)=mul(fp.st(0),fp.st(lane+1));
    }
    // The same three-component reduction appears at CB1E2, CB213 and CB6A1.
    template<Word start> void length() {
        square(start,start+2,0);
        square(start+4,start+6,2);
        add_pair(start+8);
        square(start+10,start+12,3);
        add_pair(start+14);
        at(start+16); fp.st(0)=root(fp.st(0));
        at(start+18); fp.st(3)=fp.st(0); fp.pop();
        at(start+20); fp.pop();
        at(start+22); fp.pop();
    }
    bool positions(Child position) {
        push(0xcb66f,0);
        at(0xcb671); gp[ecx]=gp[esp]+12;
        at(0xcb675); gp[eax]=gp[ebp];
        push(0xcb677,0xcb67c); position(s);
        push(0xcb67c,0);
        at(0xcb67e); gp[ecx]=gp[esp]+0x24;
        at(0xcb682); gp[eax]=gp[ebx];
        push(0xcb684,0xcb689); position(s);

        // The second distance keeps all three differences on the x87 stack.
        delta(0xcb689,0xcb68d,gp[esp]+8,gp[esp]+0x20);
        delta(0xcb691,0xcb695,gp[esp]+12,gp[esp]+0x24);
        delta(0xcb699,0xcb69d,gp[esp]+16,gp[esp]+0x28);
        length<0xcb6a1>();
        fp.push(real(0xcb6b9,gp[esi]+0xa4));
        at(0xcb6bf); s.compare_and_pop(fp.st(1));
        at(0xcb6c1); fp.pop();
        at(0xcb6c3); return !flags.cf;
    }

    // CB520. Resolve both object records, then the seat through the current
    // definition. Preserve the original return PCs at all five child sites.
    void test_marker(Child center, Child first_angle, Child second_angle, Child position) {
        at(0xcb520); gp[esp]=flags.minus(gp[esp],0x24,4);
        gp[eax]=read(0xcb523,0x4ecbd0);
        gp[ecx]=read(0xcb528,gp[eax]+0x44);
        push(0xcb52b,gp[ebp]);
        gp[ebp]=read(0xcb52c,gp[esp]+0x2c);
        at(0xcb530); gp[eax]=gp[ebp];
        at(0xcb532); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0xcb537); gp[edx]=3*gp[eax];
        gp[eax]=read(0xcb53a,gp[ecx]+4*gp[edx]+8);
        store(0xcb53e,gp[esp]+0x2c,4,gp[eax]);
        push(0xcb542,gp[esi]);
        gp[esi]=signed_word(read(0xcb543,gp[esp]+0x34,2));
        at(0xcb548); gp[eax]=gp[ebx];
        at(0xcb54a); gp[esi]=flags.product(gp[esi],0xb0);
        at(0xcb550); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0xcb555); gp[edx]=3*gp[eax];
        gp[eax]=read(0xcb558,gp[ecx]+4*gp[edx]+8);
        gp[ecx]=read(0xcb55c,gp[eax]);
        gp[edx]=read(0xcb55e,0x4f0414);
        at(0xcb564); gp[ecx]=flags.logic(gp[ecx]&0xffff,4);
        at(0xcb56a); gp[ecx]=flags.shift(gp[ecx],4,4);
        gp[eax]=read(0xcb56d,gp[ecx]+gp[edx]+8);
        const Word seats=read(0xcb571,gp[eax]+0x1cc);
        gp[esi]=flags.plus(gp[esi],seats,4);
        at(0xcb577); gp[eax]=gp[esp]+20;
        at(0xcb57b); gp[ecx]=gp[ebp];
        push(0xcb57d,0xcb582); center(s);
        direction();
        if (in_range(first_angle,second_angle) && positions(position)) {
            pop(0xcb6c5,esi);
            at(0xcb6c6); s.set(eax,1,1);
            pop(0xcb6c8,ebp);
            at(0xcb6c9); gp[esp]=flags.plus(gp[esp],0x24,4);
            finish(0xcb6cc,12);
        } else {
            pop(0xcb6cf,esi);
            at(0xcb6d0); s.set(eax,flags.logic(0,1),1);
            pop(0xcb6d2,ebp);
            at(0xcb6d3); gp[esp]=flags.plus(gp[esp],0x24,4);
            finish(0xcb6d6,12);
        }
    }

    // C9490 asks BAD60 for at most four marker transforms and stops at
    // the first accepted CB520 result. Preserve the signed marker count,
    // mailbox and the 0x70-byte stride even across observing child calls.
    void any_marker(Child markers, Child test) {
        at(0xc9490); gp[esp]=flags.minus(gp[esp],0x1c8,4);
        gp[ecx]=read(0xc9496,0x4ecbd0);
        gp[edx]=read(0xc949c,gp[ecx]+0x44);
        at(0xc949f); gp[eax]=gp[esi];
        at(0xc94a1); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0xc94a6); gp[eax]*=3;
        gp[eax]=read(0xc94a9,gp[edx]+4*gp[eax]+8);
        gp[ecx]=read(0xc94ad,gp[eax]);
        gp[edx]=read(0xc94af,0x4f0414);
        at(0xc94b5); gp[ecx]=flags.logic(gp[ecx]&0xffff,4);
        at(0xc94bb); gp[ecx]=flags.shift(gp[ecx],4,4);
        gp[eax]=read(0xc94be,gp[edx]+gp[ecx]+8);
        gp[ecx]=signed_word(read(0xc94c2,gp[esp]+0x1d0,2));
        gp[edx]=read(0xc94ca,gp[eax]+0x1cc);
        at(0xc94d0); gp[ecx]=flags.product(gp[ecx],0xb0);
        gp[eax]=read(0xc94d6,gp[edx]+gp[ecx]+12);
        push(0xc94da,gp[ebx]);
        push(0xc94db,gp[ebp]);
        push(0xc94dc,gp[edi]);
        push(0xc94dd,4);
        push(0xc94df,gp[eax]);
        push(0xc94e0,gp[esi]);
        at(0xc94e1); s.set(ecx,flags.logic(0,1),1);
        at(0xc94e3); gp[ebx]=gp[esp]+32;
        store(0xc94e7,gp[esp]+27,1,0);
        push(0xc94ec,0xc94f1); markers(s);
        at(0xc94f1); gp[eax]=signed_word(gp[eax]);
        store(0xc94f4,gp[esp]+16,4,gp[eax]);
        at(0xc94f8); gp[ebp]=flags.logic(0,4);
        at(0xc94fa); gp[edi]=gp[esp]+0x74;
        at(0xc94fe);
        do {
            flags.minus(gp[ebp],read(0xc9500,gp[esp]+16),4);
            at(0xc9504); if (flags.sf==flags.of) break;
            gp[edx]=read(0xc9506,gp[esp]+0x1dc);
            gp[eax]=read(0xc950d,gp[esp]+0x1d8);
            at(0xc9514); gp[ecx]=gp[edi]-0x24;
            push(0xc9517,gp[ecx]);
            push(0xc9518,gp[edx]);
            push(0xc9519,gp[eax]);
            at(0xc951a); gp[ebx]=gp[esi];
            push(0xc951c,0xc9521); test(s);
            at(0xc9521); flags.logic(gp[eax]&255,1);
            at(0xc9523);
            if (!flags.zf) store(0xc9525,gp[esp]+15,1,1);
            s.set(eax,read(0xc952a,gp[esp]+15,1),1);
            at(0xc952e); gp[ebp]=flags.increment(gp[ebp],4,false);
            at(0xc952f); gp[edi]=flags.plus(gp[edi],0x70,4);
            at(0xc9532); flags.logic(gp[eax]&255,1);
            at(0xc9534);
        } while (flags.zf);
        s.set(eax,read(0xc9536,gp[esp]+15,1),1);
        pop(0xc953a,edi);
        pop(0xc953b,ebp);
        pop(0xc953c,ebx);
        at(0xc953d); gp[esp]=flags.plus(gp[esp],0x1c8,4);
        finish(0xc9543,8);
    }

    // CAF20 builds {object, seat index, seat address} triples. All three
    // output slots can alias the in/out count. Read it at the original
    // boundaries and stop walking children as soon as the list is full.
    bool append_seats() {
        at(0xcaf65); flags.logic(gp[edx]&3,1);
        at(0xcaf68); if (flags.zf) return true;
        s.set(eax,read(0xcaf6e,gp[ebx]+0x10a,1),1);
        at(0xcaf74); s.set(eax,flags.right(gp[eax]&255,2,1,false),1);
        at(0xcaf77); flags.logic(gp[eax]&1,1);
        at(0xcaf79); if (!flags.zf) return true;
        gp[ecx]=read(0xcaf7b,gp[ebx]);
        gp[edx]=read(0xcaf7d,0x4f0414);
        at(0xcaf83); gp[ecx]=flags.logic(gp[ecx]&0xffff,4);
        at(0xcaf89); gp[ecx]=flags.shift(gp[ecx],4,4);
        gp[edx]=read(0xcaf8c,gp[ecx]+gp[edx]+8);
        gp[ecx]=read(0xcaf90,gp[edx]+0x1c8);
        at(0xcaf96); gp[eax]=flags.logic(0,4);
        at(0xcaf98); flags.logic(gp[ecx],4);
        at(0xcaf9a); if (flags.zf || flags.sf!=flags.of) return true;
        at(0xcaf9c); gp[ebx]=flags.logic(0,4);
        at(0xcaf9e);
        do {
            s.set(ecx,read(0xcafa0,gp[esi],2),2);
            flags.minus(gp[ecx]&0xffff,read(0xcafa3,gp[esp]+36,2),2);
            at(0xcafa8); if (flags.sf==flags.of) return false;
            gp[ebp]=read(0xcafae,gp[esp]+24);
            at(0xcafb2); gp[ecx]=signed_word(gp[ecx]);
            at(0xcafb5); gp[ecx]*=3;
            store(0xcafb8,gp[edi]+gp[ecx]*4+4,2,gp[eax]&0xffff);
            gp[ecx]=signed_word(read(0xcafbd,gp[esi],2));
            at(0xcafc0); gp[ecx]*=3;
            store(0xcafc3,gp[edi]+gp[ecx]*4,4,gp[ebp]);
            gp[ecx]=signed_word(read(0xcafc6,gp[esi],2));
            gp[ebp]=read(0xcafc9,gp[edx]+0x1cc);
            at(0xcafcf); gp[ebp]=flags.plus(gp[ebp],gp[ebx],4);
            at(0xcafd1); gp[ecx]*=3;
            store(0xcafd4,gp[edi]+gp[ecx]*4+8,4,gp[ebp]);
            const auto count=read(0xcafd8,gp[esi],2);
            w(s.memory,s.observe,0xcafd8,gp[esi],2,flags.increment(count,2,false));
            gp[ecx]=read(0xcafdb,gp[edx]+0x1c8);
            at(0xcafe1); gp[eax]=flags.increment(gp[eax],4,false);
            at(0xcafe2); gp[ebx]=flags.plus(gp[ebx],0xb0,4);
            at(0xcafe8); flags.minus(gp[eax],gp[ecx],4);
            at(0xcafea);
        } while (flags.sf!=flags.of);
        gp[ebx]=read(0xcafec,gp[esp]+16);
        return true;
    }

    void visit_children(Child visit) {
        s.set(edx,read(0xcaff0,gp[esp]+36,2),2);
        flags.minus(read(0xcaff5,gp[esi],2),gp[edx]&0xffff,2);
        at(0xcaff8); if (flags.sf==flags.of) return;
        gp[edx]=read(0xcaffa,gp[ebx]+16);
        at(0xcaffd); flags.minus(gp[edx],~0u,4);
        at(0xcb000); if (flags.zf) return;
        do {
            gp[ecx]=read(0xcb002,0x4ecbd0);
            gp[ecx]=read(0xcb008,gp[ecx]+0x44);
            at(0xcb00b); gp[eax]=gp[edx];
            at(0xcb00d); gp[eax]=flags.logic(gp[eax]&0xffff,4);
            at(0xcb012); gp[eax]*=3;
            gp[ebp]=read(0xcb015,gp[ecx]+4*gp[eax]+8);
            s.set(ecx,read(0xcb019,gp[ebp]+0xaa,1),1);
            at(0xcb01f); gp[eax]=1;
            at(0xcb024); gp[eax]=flags.shift(gp[eax],gp[ecx]&255,4);
            at(0xcb026); flags.logic(gp[eax]&3,1);
            at(0xcb028);
            if (!flags.zf) {
                gp[ecx]=read(0xcb02a,gp[ebp]+4);
                at(0xcb02d); gp[ecx]=flags.right(gp[ecx],26,4,false);
                at(0xcb030); flags.logic(gp[ecx]&1,1);
                at(0xcb033);
                if (!flags.zf) {
                    gp[eax]=read(0xcb035,gp[esp]+36);
                    push(0xcb039,gp[eax]);
                    push(0xcb03a,gp[esi]);
                    push(0xcb03b,gp[edi]);
                    push(0xcb03c,gp[edx]);
                    push(0xcb03d,0xcb042); visit(s);
                }
            }
            gp[edx]=read(0xcb042,gp[ebp]+12);
            at(0xcb045); flags.minus(gp[edx],~0u,4);
            at(0xcb048);
        } while (!flags.zf);
    }

    void collect(Child visit) {
        push(0xcaf20,gp[ecx]);
        gp[eax]=read(0xcaf21,gp[esp]+8);
        gp[ecx]=read(0xcaf25,0x4ecbd0);
        gp[edx]=read(0xcaf2b,gp[ecx]+0x44);
        at(0xcaf2e); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        push(0xcaf33,gp[ebx]);
        push(0xcaf34,gp[esi]);
        gp[esi]=read(0xcaf35,gp[esp]+24);
        s.set(ecx,read(0xcaf39,gp[esi],2),2);
        flags.minus(gp[ecx]&0xffff,read(0xcaf3c,gp[esp]+28,2),2);
        at(0xcaf41); gp[eax]*=3;
        gp[ebx]=read(0xcaf44,gp[edx]+4*gp[eax]+8);
        at(0xcaf48); gp[eax]=gp[edx]+4*gp[eax];
        store(0xcaf4b,gp[esp]+8,4,gp[ebx]);
        at(0xcaf4f);
        if (flags.sf!=flags.of) {
            s.set(ecx,read(0xcaf55,gp[eax]+3,1),1);
            at(0xcaf58); gp[edx]=1;
            at(0xcaf5d); gp[edx]=flags.shift(gp[edx],gp[ecx]&255,4);
            push(0xcaf5f,gp[ebp]);
            push(0xcaf60,gp[edi]);
            gp[edi]=read(0xcaf61,gp[esp]+28);
            if (append_seats()) visit_children(visit);
            pop(0xcb04a,edi);
            pop(0xcb04b,ebp);
        }
        pop(0xcb04c,esi);
        pop(0xcb04d,ebx);
        pop(0xcb04e,ecx);
        finish(0xcb04f,16);
    }

    // CB090. Each candidate can reach six regular child boundaries, all
    // with their original stack arguments. Keep both distance calculations
    // in order: the first is rounded before comparison with the second.
    bool eligible() {
        gp[edi]=read(0xcb130,gp[esi]-4);
        gp[ecx]=read(0xcb133,0x4ecbd0);
        gp[edx]=read(0xcb139,gp[ecx]+0x44);
        at(0xcb13c); gp[eax]=gp[edi];
        at(0xcb13e); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0xcb143); gp[eax]*=3;
        gp[ebx]=read(0xcb146,gp[edx]+4*gp[eax]+8);
        gp[eax]=read(0xcb14a,gp[ebp]+0x13c);
        at(0xcb150); flags.minus(gp[eax],~0u,4);
        at(0xcb153);
        if (!flags.zf) {
            gp[ecx]=read(0xcb155,gp[ebx]+0x134);
            at(0xcb15b); gp[ecx]=flags.right(gp[ecx],12,4,false);
            at(0xcb15e); flags.logic(gp[ecx]&1,1);
            at(0xcb161); if (!flags.zf) return false;
        }
        at(0xcb167); flags.minus(gp[eax],~0u,4);
        gp[ecx]=read(0xcb16a,gp[esi]+4);
        s.set(ebp,read(0xcb16d,gp[esi],2),2);
        store(0xcb170,gp[esp]+28,4,gp[ecx]);
        at(0xcb174);
        if (flags.zf) {
            gp[edx]=read(0xcb176,gp[ecx]);
            at(0xcb178); gp[edx]=flags.right(gp[edx],17,4,false);
            at(0xcb17b); flags.logic(gp[edx]&1,1);
            at(0xcb17e); if (flags.zf) return true;
            at(0xcb180); return false;
        }
        flags.logic(read(0xcb185,gp[ecx]+2,1)&1,1);
        at(0xcb189); return flags.zf;
    }

    void closer_distance() {
        gp[eax]=read(0xcb1c9,gp[esp]+44);
        delta(0xcb1cd,0xcb1d0,gp[eax]+48,gp[esp]+68);
        delta(0xcb1d4,0xcb1d7,gp[eax]+52,gp[esp]+72);
        delta(0xcb1db,0xcb1de,gp[eax]+56,gp[esp]+76);
        length<0xcb1e2>();
        save_real(0xcb1fa,20); fp.pop();
        delta(0xcb1fe,0xcb201,gp[eax]+48,gp[esp]+56);
        delta(0xcb205,0xcb208,gp[eax]+52,gp[esp]+60);
        delta(0xcb20c,0xcb20f,gp[eax]+56,gp[esp]+64);
        length<0xcb213>();
        save_real(0xcb22b,36);
        fp.push(real(0xcb22f,gp[esp]+20));
        x[0]=scalar(0xcb233,gp[esp]+36);
        at(0xcb239); s.compare_and_pop(fp.st(1));
        at(0xcb23b); fp.pop();
        at(0xcb23d);
        if (flags.cf || flags.zf) x[0]=scalar(0xcb23f,gp[esp]+20);
    }

    bool marker_distance(Child marker, Child endpoints) {
        gp[eax]=read(0xcb18f,gp[esp]+0x354);
        push(0xcb196,gp[ebp]);
        push(0xcb197,gp[eax]);
        at(0xcb198); gp[esi]=gp[edi];
        push(0xcb19a,0xcb19f); marker(s);
        at(0xcb19f); flags.logic(gp[eax]&255,1);
        at(0xcb1a1); if (flags.zf) return false;
        gp[edx]=read(0xcb1a7,gp[esp]+0x354);
        at(0xcb1ae); gp[ecx]=gp[esp]+68;
        push(0xcb1b2,gp[ecx]);
        push(0xcb1b3,gp[ebp]);
        push(0xcb1b4,gp[edx]);
        at(0xcb1b5); gp[eax]=gp[esp]+68;
        at(0xcb1b9); gp[edx]=gp[edi];
        push(0xcb1bb,0xcb1c0); endpoints(s);
        at(0xcb1c0); flags.minus(gp[eax],~0u,4);
        at(0xcb1c3); if (flags.zf) return false;
        closer_distance();
        gp[eax]=read(0xcb245,gp[esp]+28);
        gp[ecx]=read(0xcb249,gp[eax]);
        at(0xcb24b); gp[ecx]=flags.right(gp[ecx],9,4,false);
        at(0xcb24e); flags.logic(gp[ecx]&1,1);
        store(0xcb251,gp[esp]+24,4,u(_mm_cvtss_f32(x[0])));
        at(0xcb257);
        if (!flags.zf) {
            flags.minus(read(0xcb259,gp[ebx]+0x248),~0u,4);
            at(0xcb260); if (flags.zf) return false;
        }
        gp[esi]=read(0xcb266,gp[eax]+4);
        at(0xcb269); flags.minus(gp[esi],~0u,4);
        at(0xcb26c); return !flags.zf;
    }

    bool alternate(Child check) {
        gp[eax]=read(0xcb389,gp[esp]+20);
        at(0xcb38d); flags.minus(gp[eax],~0u,4);
        at(0xcb390); if (flags.zf) return false;
        at(0xcb392); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0xcb397); gp[edx]=gp[eax]*3;
        gp[eax]=read(0xcb39a,0x4ecbd0);
        gp[ecx]=read(0xcb39f,gp[eax]+0x44);
        gp[eax]=read(0xcb3a2,gp[ecx]+gp[edx]*4+8);
        gp[eax]=read(0xcb3a6,gp[eax]+0x12c);
        at(0xcb3ac); flags.minus(gp[eax],~0u,4);
        at(0xcb3af); if (flags.zf) return false;
        gp[ecx]=read(0xcb3b1,gp[esp]+0x354);
        push(0xcb3b8,0);
        push(0xcb3ba,gp[eax]);
        push(0xcb3bb,0xcb3c0); check(s);
        at(0xcb3c0); flags.logic(gp[eax]&255,1);
        at(0xcb3c2); if (flags.zf) return false;
        at(0xcb3c4); gp[ecx]=1;
        at(0xcb3c9); return true;
    }

    bool priority(Child permitted, Child entry, Child check) {
        gp[edx]=read(0xcb272,0x4ecbd0);
        gp[eax]=read(0xcb278,gp[edx]+0x44);
        gp[ecx]=read(0xcb27b,gp[esp]+52);
        gp[ecx]=read(0xcb27f,gp[eax]+gp[ecx]+8);
        gp[eax]=signed_word(read(0xcb283,gp[ecx]+0x12a,2));
        at(0xcb28a); gp[eax]=flags.plus(gp[eax],gp[ecx],4);
        push(0xcb28c,0xcb291); permitted(s);
        at(0xcb291); flags.logic(gp[eax]&255,1);
        at(0xcb293); if (flags.zf) return false;

        gp[ecx]=read(0xcb299,gp[esp]+0x354);
        at(0xcb2a0); gp[edx]=gp[esp]+19;
        push(0xcb2a4,gp[edx]);
        at(0xcb2a5); gp[eax]=gp[esp]+24;
        push(0xcb2a9,gp[eax]);
        push(0xcb2aa,gp[ebp]);
        push(0xcb2ab,gp[edi]);
        push(0xcb2ac,gp[ecx]);
        store(0xcb2ad,gp[esp]+40,4,~0u);
        store(0xcb2b5,gp[esp]+39,1,0);
        push(0xcb2ba,0xcb2bf); entry(s);
        at(0xcb2bf); flags.logic(gp[eax]&255,1);
        at(0xcb2c1); if (flags.zf) return alternate(check);

        s.set(edx,read(0xcb2c7,gp[esp]+19,1),1);
        at(0xcb2cb); gp[ecx]=flags.logic(0,4);
        at(0xcb2cd); flags.logic(gp[edx]&255,1);
        at(0xcb2cf); s.set(ecx,!flags.zf,1);
        at(0xcb2d2); gp[ecx]=flags.plus(gp[ecx],2,4);
        at(0xcb2d5); flags.logic(gp[ecx]&0xffff,2);
        at(0xcb2d8); return !flags.zf && flags.sf==flags.of;
    }

    void consider() {
        gp[edx]=read(0xcb2de,gp[esp]+28);
        gp[eax]=read(0xcb2e2,gp[edx]);
        gp[edx]=read(0xcb2e4,gp[esp]+0x368);
        s.set(ebx,read(0xcb2eb,gp[edx],1),1);
        x[0]=scalar(0xcb2ed,0x46a0d0);
        at(0xcb2f5); gp[eax]=flags.right(gp[eax],2,4,false);
        at(0xcb2f8); s.set(eax,flags.logic(gp[eax]&1,1),1);
        at(0xcb2fa); flags.logic(gp[ebx]&255,1);
        at(0xcb2fc);
        if (!flags.zf) {
            at(0xcb2fe); flags.logic(gp[eax]&255,1);
            at(0xcb300); if (flags.zf) x[0]=scalar(0xcb302,0x449fd4);
        }
        // Prefer a higher priority. Otherwise compare the weighted distance
        // and write the original, unweighted value on acceptance.
        gp[esi]=read(0xcb30a,gp[esp]+0x35c);
        flags.minus(read(0xcb311,gp[esi],2),~0u,2);
        at(0xcb315);
        if (!flags.zf) {
            gp[ebx]=read(0xcb317,gp[esp]+0x360);
            flags.minus(gp[ecx]&0xffff,read(0xcb31e,gp[ebx],2),2);
            at(0xcb321);
            if (flags.zf || flags.sf!=flags.of) {
                gp[ebx]=read(0xcb323,gp[esp]+0x364);
                x[0]=ordered_mul_ss(x[0],scalar(0xcb32a,gp[esp]+24));
                x[1]=scalar(0xcb330,gp[ebx]);
                at(0xcb334); flags.scalar_compare(x[1],x[0],false);
                at(0xcb337); if (flags.cf || flags.zf) return;
            }
        }
        gp[ebx]=read(0xcb339,gp[esp]+0x358);
        x[0]=scalar(0xcb340,gp[esp]+24);
        store(0xcb346,gp[ebx],4,gp[edi]);
        store(0xcb348,gp[esi],2,gp[ebp]&0xffff);
        gp[esi]=read(0xcb34b,gp[esp]+0x360);
        store(0xcb352,gp[esi],2,gp[ecx]&0xffff);
        gp[ecx]=read(0xcb355,gp[esp]+0x364);
        store(0xcb35c,gp[ecx],4,u(_mm_cvtss_f32(x[0])));
        store(0xcb360,gp[edx],1,gp[eax]&255);
    }

    bool begin(Child gather) {
        gp[eax]=read(0xcb096,gp[esp]+0x344);
        gp[ecx]=read(0xcb09d,0x4ecbd0);
        gp[ecx]=read(0xcb0a3,gp[ecx]+0x44);
        at(0xcb0a6); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0xcb0ab); gp[eax]*=3;
        at(0xcb0ae); gp[eax]=flags.shift(gp[eax],2,4);
        push(0xcb0b1,gp[ebp]);
        gp[ebp]=read(0xcb0b2,gp[ecx]+gp[eax]+8);
        store(0xcb0b6,gp[esp]+40,4,gp[eax]);
        at(0xcb0ba); gp[eax]=gp[edx];
        push(0xcb0bc,gp[esi]);
        at(0xcb0bd); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        at(0xcb0c2); gp[eax]*=3;
        gp[esi]=read(0xcb0c5,gp[ecx]+4*gp[eax]+8);
        push(0xcb0c9,64);
        at(0xcb0cb); gp[ecx]=gp[esp]+44;
        push(0xcb0cf,gp[ecx]);
        at(0xcb0d0); gp[eax]=gp[esp]+80;
        push(0xcb0d4,gp[eax]);
        push(0xcb0d5,gp[edx]);
        store(0xcb0d6,gp[esp]+52,4,gp[ebp]);
        store(0xcb0da,gp[esp]+56,4,0);
        push(0xcb0e2,0xcb0e7); gather(s);
        flags.minus(read(0xcb0e7,gp[ebp]+0x13c),~0u,4);
        at(0xcb0ee);
        if (!flags.zf) {
            gp[ecx]=read(0xcb0f0,gp[esi]+0x134);
            at(0xcb0f6); gp[ecx]=flags.right(gp[ecx],12,4,false);
            at(0xcb0f9); flags.logic(gp[ecx]&1,1);
            at(0xcb0fc); if (!flags.zf) return false;
        }
        gp[eax]=read(0xcb102,gp[esp]+40);
        at(0xcb106); flags.logic(gp[eax]&0xffff,2);
        at(0xcb109); return !flags.zf && flags.sf==flags.of;
    }

    void choose(Child gather, Child marker, Child endpoints, Child permitted, Child entry, Child check) {
        at(0xcb090); gp[esp]=flags.minus(gp[esp],0x340,4);
        if (begin(gather)) {
            at(0xcb10f); gp[edx]=gp[eax]&0xffff;
            push(0xcb112,gp[ebx]);
            at(0xcb113); gp[esi]=gp[esp]+80;
            push(0xcb117,gp[edi]);
            store(0xcb118,gp[esp]+40,4,gp[esi]);
            store(0xcb11c,gp[esp]+32,4,gp[edx]);
            at(0xcb120);
            for (;;) {
                if (eligible() && marker_distance(marker,endpoints) && priority(permitted,entry,check))
                    consider();
                gp[esi]=read(0xcb362,gp[esp]+40);
                gp[eax]=read(0xcb366,gp[esp]+32);
                at(0xcb36a); gp[esi]=flags.plus(gp[esi],12,4);
                at(0xcb36d); gp[eax]=flags.increment(gp[eax],4,true);
                store(0xcb36e,gp[esp]+40,4,gp[esi]);
                store(0xcb372,gp[esp]+32,4,gp[eax]);
                at(0xcb376); if (flags.zf) break;
                gp[ebp]=read(0xcb122,gp[esp]+44);
                at(0xcb126);
            }
            pop(0xcb37c,edi);
            pop(0xcb37d,ebx);
        }
        pop(0xcb37e,esi);
        pop(0xcb37f,ebp);
        at(0xcb380); gp[esp]=flags.plus(gp[esp],0x340,4);
        finish(0xcb386,24);
    }
};
} // namespace halo2::native_seat_candidates

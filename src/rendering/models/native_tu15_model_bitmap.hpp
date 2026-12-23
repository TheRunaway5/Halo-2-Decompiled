#pragma once

#include "halo2/native_d5610_bitmap_row_tu15.hpp"
#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_register_block.hpp"
#include "rendering/models/source_model_inline_cpu_bitmap_tu15.hpp"

namespace halo2::native_model_bitmap {
using namespace native_tu15_contact;
enum Register : unsigned { eax,ecx,edx,ebx,esp,ebp,esi,edi };

// The light probes in Model and CombatAction have the same arithmetic.
// Their provider boundaries differ. Preserve each dispatch site even when
// multiple sites request the same conversion.
template<class State> struct ColorCall {
    using Direct=void (*)(State&);
    using Dispatch=void (*)(State&,Word,Word,bool);
    Direct direct{};
    Dispatch dispatch{};
    Word target{};
    constexpr ColorCall(Direct child):direct(child) {}
    constexpr ColorCall(Dispatch route,Word entry):dispatch(route),target(entry) {}
    void operator()(State& state,Word site) const {
        if (direct) direct(state);
        else dispatch(state,target,site,false);
    }
};

// The private model adapter observes the caller and the exact directory
// lookup before the parent instruction. All other services keep their normal
// callback ordering, including the unmodified full-interposition build.
template<class State> void bitmap_instruction(State& s, Word pc) {
    private_cpu_bitmap::BitmapInstructions::observe_routed(s.memory,s.services,pc);
    s.instruction_literal(pc);
}

template<class State> struct Bitmap : Frame<State,0> {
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

    using Dispatch=void (*)(State&,Word,Word,bool);
    using Canonical=Word (*)(Word,SourcePhysicsContactImage);

    // D3B20, D3B70 and D3BC0 share the stamped resource lookup. The
    // ordinary request keeps the incoming XMM2. The two explicit modes
    // clear it and supply their own request number to both children.
    template<Word mode> void resource(Dispatch dispatch) {
        static_assert(mode==0 || mode==4 || mode==6);
        constexpr Word pc=mode==0 ? 0xd3b20 : mode==6 ? 0xd3b70 : 0xd3bc0;
        constexpr Word lookup=mode==0 ? 0xd3b54 : pc+0x3a;
        constexpr Word retry=mode==0 ? 0xd3b62 : pc+0x49;
        gp[edx]=read(pc,0x4f2d58);
        push(pc+6,gp[esi]);
        at(pc+7); gp[esi]=gp[eax];
        gp[ecx]=read(pc+9,gp[esi]+0x70);
        at(pc+12); gp[eax]=flags.logic(0,4);
        at(pc+14); flags.minus(gp[ecx],gp[edx],4);
        at(pc+16);
        if (!flags.zf && flags.sf==flags.of)
            gp[eax]=read(pc+18,gp[esi]+0x50);
        at(pc+21); flags.logic(gp[eax],4);
        at(pc+23);
        if (flags.zf) {
            gp[eax]=read(pc+25,gp[esi]+0x50);
            register_block(s,[&](auto step) {
                if constexpr (mode!=0) {
                    step(pc+28); s.xmm[2]=_mm_setzero_ps();
                }
                // Four descriptor prefetches followed by the resource
                // prefetch are observable sites, never mandatory reads.
                constexpr Word hint=pc+(mode==0 ? 28 : 31);
                step(hint); step(hint+4); step(hint+8); step(hint+12); step(hint+16);
                step(hint+19);
                if constexpr (mode==0) gp[edx]=flags.logic(0,4);
                else gp[edx]=mode;
                step(lookup-3); s.xmm[1]=s.xmm[2];
            });
            this->call(lookup,lookup+5,0x12f800,dispatch);
            at(lookup+5); flags.logic(gp[eax],4);
            at(lookup+7);
            if (flags.zf) {
                push(lookup+9,mode==0 ? gp[eax] : mode);
                push(retry-4,gp[esi]);
                at(retry-3); s.xmm[1]=s.xmm[2];
                this->call(retry,retry+5,0x12f910,dispatch);
            }
        }
        pop(retry+5,esi);
        finish(retry+6,0);
    }

    // 1404D0 reads the actual branch table. A changed or invalid target
    // must follow the same canonical dispatch check as the original.
    void mode_flag(Canonical canonical) {
        at(0x1404d0); gp[eax]=flags.increment(gp[eax],4,true);
        at(0x1404d1); flags.minus(gp[eax],4,4);
        at(0x1404d4);
        Word target=0x1404e9;
        if (flags.cf || flags.zf)
            target=canonical(read(0x1404d6,0x1404f8+4*gp[eax]),s.image);
        if (target!=0x1404dd && target!=0x1404e9)
            throw std::runtime_error("Required original solver dispatch target unavailable");
        register_block(s,[&](auto step) {
            step(target); s.set(eax,target==0x1404dd ? flags.logic(0,1) : 1,1);
            step(target+2); gp[ecx]=flags.logic(0,4);
            step(target+4); flags.logic(gp[eax]&255,1);
            step(target+6); s.set(ecx,flags.zf,1);
            step(target+9); s.set(eax,gp[ecx],1);
        });
        finish(target+11,0);
    }

    void section_handle() {
        at(0x140510); gp[eax]=flags.logic(0xffffffffu,4);
        at(0x140513); flags.logic(gp[ecx],4);
        at(0x140515); if (flags.zf) return finish(0x140548,0);
        gp[ecx]=read(0x140517,gp[ecx]+12);
        at(0x14051a); flags.minus(gp[ecx],0xffffffffu,4);
        at(0x14051d); if (flags.zf) return finish(0x140548,0);
        gp[eax]=read(0x14051f,0x4f0414);
        at(0x140524); gp[ecx]=flags.logic(gp[ecx]&0xffff,4);
        at(0x14052a); gp[ecx]=flags.shift(gp[ecx],4,4);
        gp[ecx]=read(0x14052d,gp[eax]+gp[ecx]+8);
        gp[ecx]=read(0x140531,gp[ecx]+0x24);
        gp[edx]=read(0x140534,gp[ecx]+0x60);
        const Word index=read(0x140537,gp[edx],2);
        gp[eax]=(index^0x8000u)-0x8000u; // MOVSX from the signed 16-bit index.
        at(0x14053a); flags.minus(gp[eax],0xffffffffu,4);
        at(0x14053d);
        if (!flags.zf) {
            gp[ecx]=read(0x14053f,gp[ecx]+8);
            at(0x140542); gp[eax]*=3;
            gp[eax]=read(0x140545,gp[ecx]+4*gp[eax]);
        }
        finish(0x140548,0);
    }

    void return_scene() {
        at(0xd5567); gp[eax]=gp[edi];
        pop(0xd5569,edi);
        at(0xd556a); gp[esp]=flags.plus(gp[esp],0x7c,4);
        finish(0xd556d,20);
    }

    void clear_scene_color() {
        at(0xd5555); s.xmm[0]=_mm_setzero_ps();
        store(0xd5558,gp[ebx]+8,4,0);
        store(0xd555d,gp[ebx]+4,4,0);
        store(0xd5562,gp[ebx],4,0);
        pop(0xd5566,esi);
        return_scene();
    }

    // D54D0 follows the scene's first bitmap. The absent-directory
    // return leaves the caller's color untouched. Missing resources
    // after the lookup instead clear three color words in reverse order.
    void scene_sample(Dispatch dispatch, Child check, Child request, Child fetch, Child missing,
                      Child prepare, Child unpack, Child lookup, Child convert, ColorCall<State> color) {
        gp[eax]=read(0xd54d0,0x4ecc14);
        at(0xd54d5); gp[esp]=flags.minus(gp[esp],0x7c,4);
        at(0xd54d8); flags.logic(gp[eax],4);
        push(0xd54da,gp[edi]);
        at(0xd54db); gp[edi]=1;
        at(0xd54e0); if (flags.zf) return return_scene();
        gp[ecx]=read(0xd54e6,gp[eax]+0x80);
        at(0xd54ec); flags.logic(gp[ecx],4);
        at(0xd54ee); if (flags.zf || flags.sf!=flags.of) return return_scene();
        gp[eax]=read(0xd54f0,gp[eax]+0x84);
        gp[eax]=read(0xd54f6,gp[eax]+0x1c);
        at(0xd54f9); flags.minus(gp[eax],0xffffffffu,4);
        at(0xd54fc); if (flags.zf) return return_scene();

        gp[ecx]=read(0xd54fe,gp[esp]+0x88);
        push(0xd5505,gp[esi]);
        this->call(0xd5506,0xd550b,0x13a030,dispatch);
        at(0xd550b); gp[esi]=gp[eax];
        flags.logic(read(0xd550d,gp[esp]+0x88,1)&2,1);
        at(0xd5515);
        if (!flags.zf) {
            at(0xd5517); flags.logic(gp[esi],4);
            at(0xd5519); if (flags.zf) return clear_scene_color();
            at(0xd551b); gp[eax]=gp[esi];
            push(0xd551d,0xd5522); check(s);
            at(0xd5522); flags.logic(gp[eax],4);
            at(0xd5524);
            if (flags.zf) {
                at(0xd5526); gp[eax]=gp[esi];
                push(0xd5528,0xd552d); request(s);
            }
        }
        at(0xd552d); flags.logic(gp[esi],4);
        at(0xd552f); if (flags.zf) return clear_scene_color();
        at(0xd5531); s.xmm[2]=_mm_setzero_ps();
        at(0xd5534); gp[eax]=gp[esi];
        push(0xd5536,0xd553b); fetch(s);
        at(0xd553b); flags.logic(gp[eax],4);
        at(0xd553d);
        bool unpack_row=false;
        if (flags.zf) {
            gp[eax]=read(0xd553f,gp[esi]+0x54);
            at(0xd5542); flags.logic(gp[eax],4);
            at(0xd5544);
            if (flags.zf) {
                at(0xd5546); s.xmm[2]=_mm_setzero_ps();
                at(0xd5549); gp[eax]=gp[esi];
                push(0xd554b,0xd5550); missing(s);
                at(0xd5550); gp[edi]=1;
                return clear_scene_color();
            }
        } else {
            at(0xd5570); gp[eax]=gp[esi];
            push(0xd5572,0xd5577); check(s);
            at(0xd5577); flags.logic(gp[eax],4);
            at(0xd5579); unpack_row=flags.zf;
        }
        if (unpack_row) {
            at(0xd557f); gp[eax]=gp[esi];
            push(0xd5581,0xd5586); prepare(s);
            at(0xd5586); s.xmm[2]=_mm_setzero_ps();
            at(0xd5589); gp[eax]=gp[esp]+16;
            push(0xd558d,gp[eax]);
            at(0xd558e); gp[eax]=gp[esi];
            push(0xd5590,0xd5595); fetch(s);
            push(0xd5595,gp[eax]);
            push(0xd5596,0xd559b); unpack(s);
            at(0xd559b); flags.logic(gp[eax]&255,1);
            at(0xd559d); if (flags.zf) return clear_scene_color();
            at(0xd559f); gp[edi]=3;
            at(0xd55a4); gp[esi]=gp[esp]+16;
        } else {
            at(0xd557b); gp[edi]=flags.logic(0,4);
            at(0xd557d);
        }

        s.xmm[0]=_mm_set_ss(f(read(0xd55a8,gp[esp]+0x94)));
        s.xmm[1]=_mm_set_ss(f(read(0xd55b1,0x46a0d0)));
        at(0xd55b9); gp[ecx]=gp[esp]+8;
        store(0xd55bd,gp[esp]+8,4,u(_mm_cvtss_f32(s.xmm[0])));
        s.xmm[0]=_mm_set_ss(f(read(0xd55c3,gp[esp]+0x98)));
        push(0xd55cc,gp[ecx]);
        at(0xd55cd); gp[eax]=gp[esi];
        store(0xd55cf,gp[esp]+16,4,u(_mm_cvtss_f32(s.xmm[0])));
        push(0xd55d5,0xd55da); lookup(s);
        flags.minus(read(0xd55da,gp[esi]+12,2),0x12,2);
        at(0xd55df); gp[ecx]=gp[eax];
        at(0xd55e1);
        if (flags.zf) {
            at(0xd55e3); gp[edx]=gp[ecx];
            gp[ecx]=read(0xd55e5,gp[esp]+0x90);
            push(0xd55ec,0xd55f1); convert(s);
            at(0xd55f1); gp[ecx]=gp[eax];
        }
        at(0xd55f3); gp[eax]=gp[ebx];
        push(0xd55f5,0xd55fa); color(s,0xd55f5);
        pop(0xd55fa,esi);
        at(0xd55fb); gp[eax]=gp[edi];
        pop(0xd55fd,edi);
        at(0xd55fe); gp[esp]=flags.plus(gp[esp],0x7c,4);
        finish(0xd5601,20);
    }

    // D5610 starts with an EAX full-salt bitmap handle. ESI remains zero
    // through each absent-row exit. The adapter may project exactly the
    // directory's first row, so keep the read through the caller's memory.
    template<bool Gameplay=false> void directory() {
        const auto step=[&](Word pc) {
            if constexpr (Gameplay) at(pc);
            else bitmap_instruction(s,pc);
        };
        step(0xd5610);
        const auto bitmap=gp[eax];
        gp[esp]=flags.minus(gp[esp],0x7c,4);
        step(0xd5613); s.push(0xd5613,gp[ebx]);
        step(0xd5614); s.push(0xd5614,gp[esi]);
        step(0xd5615); gp[esi]=flags.logic(0,4);
        step(0xd5617); flags.minus(gp[eax],0xffffffffu,4);
        step(0xd561a); s.set(ebx,1,1);
        step(0xd561c); if (flags.zf) return;

        step(0xd561e); gp[ecx]=r(s.memory,0x4f0414,4);
        step(0xd5624); gp[eax]=flags.logic(gp[eax]&0xffff,4);
        step(0xd5629); gp[eax]=flags.shift(gp[eax],4,4);
        step(0xd562c); gp[eax]=r(s.memory,gp[ecx]+gp[eax]+8,4);
        step(0xd5630); flags.logic(gp[eax],4);
        step(0xd5632); if (flags.zf) return;

        step(0xd5634); gp[ecx]=r(s.memory,gp[eax]+0x44,4);
        step(0xd5637); flags.logic(gp[ecx],4);
        step(0xd5639); if (flags.zf || flags.sf!=flags.of) return;
        step(0xd563b);
        const auto first=r(s.memory,gp[eax]+0x48,4);
        if constexpr (Gameplay)
            gp[esi]=NativeD5610BitmapRowBindingTu15::read(s.memory,bitmap,gp[eax],first,gp[esp]);
        else gp[esi]=first;
    }

    void no_sample() {
        at(0xd5681); s.xmm[0]=_mm_setzero_ps();
        pop(0xd5684,esi);
        store(0xd5685,gp[edi]+8,4,0);
        store(0xd568a,gp[edi]+4,4,0);
        store(0xd568f,gp[edi],4,0);
        at(0xd5693); s.set(eax,flags.logic(0,1),1);
        pop(0xd5695,ebx);
        at(0xd5696); gp[esp]=flags.plus(gp[esp],0x7c,4);
        finish(0xd5699,12);
    }

    // Keep every original child boundary, including the second resource
    // lookup. Only the successful path has a pair of coordinates to sample.
    template<bool Gameplay=false>
    void sample(Child check, Child request, Child resource, Child missing,
                Child unpack, Child lookup, ColorCall<State> color) {
        directory<Gameplay>();
        if constexpr (Gameplay) at(0xd563e);
        else bitmap_instruction(s,0xd563e);
        flags.logic(r(s.memory,gp[esp]+0x88,1)&2,1);
        at(0xd5646);
        if (!flags.zf) {
            at(0xd5648); flags.logic(gp[esi],4);
            at(0xd564a); if (flags.zf) return no_sample();
            at(0xd564c); gp[eax]=gp[esi];
            push(0xd564e,0xd5653); check(s);
            at(0xd5653); flags.logic(gp[eax],4);
            at(0xd5655);
            if (flags.zf) {
                at(0xd5657); gp[eax]=gp[esi];
                push(0xd5659,0xd565e); request(s);
            }
        }
        at(0xd565e); flags.logic(gp[esi],4);
        at(0xd5660); if (flags.zf) return no_sample();
        at(0xd5662); s.xmm[2]=_mm_setzero_ps();
        at(0xd5665); gp[eax]=gp[esi];
        push(0xd5667,0xd566c); resource(s);
        at(0xd566c); flags.logic(gp[eax],4);
        at(0xd566e);
        if (flags.zf) {
            gp[eax]=read(0xd5670,gp[esi]+0x54);
            at(0xd5673); flags.logic(gp[eax],4);
            at(0xd5675); gp[eax]=gp[esi];
            at(0xd5677);
            if (flags.zf) {
                at(0xd5679); s.xmm[2]=_mm_setzero_ps();
                push(0xd567c,0xd5681); missing(s);
                return no_sample();
            }
        } else {
            at(0xd569c); s.xmm[2]=_mm_setzero_ps();
            at(0xd569f); gp[edx]=gp[esp]+16;
            push(0xd56a3,gp[edx]);
            at(0xd56a4); gp[eax]=gp[esi];
            push(0xd56a6,0xd56ab); resource(s);
            push(0xd56ab,gp[eax]);
            push(0xd56ac,0xd56b1); unpack(s);
            at(0xd56b1); flags.logic(gp[eax]&255,1);
            at(0xd56b3); if (flags.zf) return no_sample();
            at(0xd56b5); gp[eax]=gp[esp]+16;
        }
        s.xmm[0]=_mm_set_ss(f(read(0xd56b9,gp[esp]+0x8c)));
        s.xmm[1]=_mm_set_ss(f(read(0xd56c2,0x46a0d0)));
        at(0xd56ca); gp[ecx]=gp[esp]+8;
        store(0xd56ce,gp[esp]+8,4,u(_mm_cvtss_f32(s.xmm[0])));
        s.xmm[0]=_mm_set_ss(f(read(0xd56d4,gp[esp]+0x90)));
        push(0xd56dd,gp[ecx]);
        store(0xd56de,gp[esp]+16,4,u(_mm_cvtss_f32(s.xmm[0])));
        push(0xd56e4,0xd56e9); lookup(s);
        at(0xd56e9); gp[ecx]=gp[eax];
        at(0xd56eb); gp[eax]=gp[edi];
        push(0xd56ed,0xd56f2); color(s,0xd56ed);
        pop(0xd56f2,esi);
        at(0xd56f3); s.set(eax,gp[ebx],1);
        pop(0xd56f5,ebx);
        at(0xd56f6); gp[esp]=flags.plus(gp[esp],0x7c,4);
        finish(0xd56f9,12);
    }

    // 138FC0 computes the texel count of one mip. Width and height share
    // the same signed shift / minimum-one block and optional 4-texel padding.
    // Preserve the unpadded stores as the caller can observe both versions.
    template<Word pc, unsigned saved> void dimension() {
        register_block(s,[&](auto step) {
            step(pc); s.set(ecx,gp[edx],2);
            step(pc+3); gp[saved]=gp[eax];
            step(pc+5); s.set(saved,flags.right(gp[saved]&0xffff,gp[ecx]&255,2,true),2);
            step(pc+8); flags.minus(gp[saved]&0xffff,1,2);
            step(pc+12);
            if (flags.zf || flags.sf!=flags.of) {
                step(pc+19); gp[eax]=1;
            } else {
                step(pc+14); s.set(eax,flags.right(gp[eax]&0xffff,gp[ecx]&255,2,true),2);
                step(pc+17);
            }
        });
    }
    template<Word site, Word offset> void save_dimension() {
        store(site,gp[esp]+offset,4,gp[eax]);
        at(site+4);
        if (flags.zf) return;
        register_block(s,[&](auto step) {
            step(site+6); gp[ecx]=flags.logic(0,4);
            step(site+8); s.set(ecx,gp[eax],1);
            step(site+10); s.set(ecx,flags.minus(0,gp[ecx]&255,1),1);
            step(site+12); gp[ecx]=flags.logic(gp[ecx]&3,4);
            step(site+15); gp[eax]=flags.plus(gp[eax],gp[ecx],4);
        });
        store(site+17,gp[esp]+offset,4,gp[eax]);
    }
    static Word signed_word(Word v) {
        return Word(std::bit_cast<std::int16_t>(std::uint16_t(v)));
    }
    void texel_count() {
        at(0x138fc0); gp[eax]=flags.logic(0,4);
        s.set(eax,read(0x138fc2,gp[esi]+4,2),2);
        at(0x138fc6); gp[esp]=flags.minus(gp[esp],8,4);
        push(0x138fc9,gp[ebx]);
        push(0x138fca,gp[edi]);
        dimension<0x138fcb,edi>();
        s.set(edi,read(0x138fe3,gp[esi]+14,2),2);
        at(0x138fe7); s.set(edi,flags.logic(gp[edi]&2,2),2);
        save_dimension<0x138feb,12>();
        at(0x139000); gp[eax]=flags.logic(0,4);
        s.set(eax,read(0x139002,gp[esi]+6,2),2);
        dimension<0x139006,ebx>();
        at(0x13901e); flags.logic(gp[edi]&0xffff,2);
        save_dimension<0x139021,8>();

        // Depth has an 8-bit signed source. Its shift may be larger than
        // the field width. Use the World flag rules even for those inputs.
        s.set(eax,read(0x139036,gp[esi]+8,1),1);
        at(0x139039); s.set(ebx,gp[eax],1);
        at(0x13903b); s.set(ecx,gp[edx],1);
        at(0x13903d); s.set(ebx,flags.right(gp[ebx]&255,gp[ecx]&255,1,true),1);
        pop(0x13903f,edi);
        at(0x139040); flags.minus(gp[ebx]&255,1,1);
        pop(0x139043,ebx);
        at(0x139044);
        if (flags.zf || flags.sf!=flags.of) {
            at(0x13904e); gp[ecx]=1;
        } else {
            at(0x139046); s.set(eax,flags.right(gp[eax]&255,gp[ecx]&255,1,true),1);
            at(0x139048); s.set(ecx,Word(std::bit_cast<std::int8_t>(std::uint8_t(gp[eax]))),2);
            at(0x13904c);
        }
        gp[eax]=signed_word(read(0x139053,gp[esp],2));
        gp[edx]=signed_word(read(0x139057,gp[esp]+4,2));
        at(0x13905c); gp[eax]=flags.product(gp[eax],gp[edx]);
        at(0x13905f); gp[ecx]=signed_word(gp[ecx]);
        at(0x139062); gp[eax]=flags.product(gp[eax],gp[ecx]);
        flags.minus(read(0x139065,gp[esi]+10,2),2,2);
        at(0x13906a);
        if (flags.zf) { // Cubemap
            at(0x13906c); gp[eax]*=3u;
            at(0x13906f); gp[eax]=flags.shift(gp[eax],1,4);
        }
        at(0x139071); gp[esp]=flags.plus(gp[esp],8,4);
        finish(0x139074,0);
    }
};
} // namespace halo2::native_model_bitmap

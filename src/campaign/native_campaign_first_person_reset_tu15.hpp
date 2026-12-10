#pragma once

#include "gameplay/weapons/native_tu15_effect_slot_scan.hpp"
#include "physics/runtime/native_tu15_datum_delete_abi.hpp"
#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_first_person_reset_tu15 {

template<class State> class Reset {
    using Word=std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word none=0xffffffffu;
    static constexpr Word views=0x4f6498u;
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {
        return physics_step_detail::r(s.memory,address,width);
    }
    void store(Word pc,Word address,Word value,unsigned width=4) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void push(Word pc,Word value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    }
    void ret(unsigned cleanup=0) {
        s.pop();
        g[esp]+=cleanup;
    }

    void hide_slot(Word user,Word slot) {
        g[eax]=flags.plus(user*0x20ccu,read(views),4);
        g[ecx]=slot*0x1010u;
        push(0x16b1ceu,g[esi]);
        g[esi]=g[eax]+g[ecx]+0xcu;
        g[eax]=read(g[esi]);
        g[ecx]=flags.logic(g[eax]&1u,4);
        flags.minus(0,g[ecx],1);
        if(g[ecx]) {
            g[eax]=flags.logic(g[eax]&~1u,4);
            store(0x16b1efu,g[esi],g[eax]);
        }
        g[esi]=s.pop();
        ret(4);
    }

    // The event table has 0x3C-byte datums. Flagged links are deleted in
    // place. Unflagged events remain in their original chain.
    void detach_event_chains() {
        g[ebx]=g[ebp]+0x7cu;
        do {
            const auto first=read(g[ebx]);
            flags.minus(first,none,4);
            g[esi]=g[ebx];
            if(first!=none) {
                do {
                    g[eax]=read(g[esi]);
                    g[edi]=read(g[edx]+0x44u);
                    g[ecx]=flags.plus(flags.product(flags.logic(g[eax]&0xffffu,4),0x3cu),g[edi],4);
                    flags.logic(0,4);
                    g[edi]=read(g[ecx]+2u,2);
                    flags.minus(g[edi],0xffffu,2);
                    if(g[edi]!=0xffffu && flags.logic(g[edi]&0x8000u,4)) {
                        g[edi]=read(g[ecx]+4u);
                        push(0x17a6a0u,0x17a6a5u);
                        native_datum_delete_detail::run_source_abi(s);
                        store(0x17a6a5u,g[esi],g[edi]);
                    } else g[esi]=g[ecx]+4u;
                    flags.minus(read(g[esi]),none,4);
                } while(!flags.zf);
                g[edi]=read(g[esp]+0x18u);
                g[eax]=read(g[esp]+0x1cu);
            }
            g[ecx]=flags.increment(read(g[esp]+0x14u),4,false);
            g[esi]=read(g[eax]+0xcu);
            g[ebx]=flags.plus(g[ebx],4u,4);
            flags.minus(g[ecx],g[esi],4);
            store(0x17a6c6u,g[esp]+0x14u,g[ecx]);
        } while(flags.sf!=flags.of);
        g[esi]=read(0x4f720cu);
        g[ebx]=read(g[esp]+0x10u);
    }

    void detach_live_effect() {
        g[ecx]=read(g[esi]+0x44u);
        g[eax]&=0xffffff00u; // The 16B1F5 caller supplies detach, AL=0.
        g[edi]=flags.logic(g[ebx]&0xffffu,4);
        g[ebp]=flags.plus(flags.product(g[edi],0x190u),g[ecx],4);
        flags.logic(0,1);
        store(0x17a5dbu,g[esp]+0x18u,g[edi]);
        g[eax]=read(g[esp]+0x24u);
        flags.minus(read(g[ebp]+0x58u),g[eax],4);
        if(!flags.zf)return;
        g[ecx]=read(g[esp]+0x28u);
        flags.minus(read(g[ebp]+0x48u),g[ecx],4);
        if(!flags.zf)return;

        const auto tag=read(g[ebp]+4u)&0xffffu;
        g[eax]=read(read(0x4f0414u)+tag*16u+8u);
        g[ecx]=flags.logic(read(g[eax]+0xcu),4);
        store(0x17a659u,g[esp]+0x1cu,g[eax]);
        store(0x17a65du,g[esp]+0x14u,0u);
        if(!flags.zf&&!flags.sf)detach_event_chains();
        store(0x17a6d6u,g[ebp]+0x58u,none);
    }

    // 17A6DD scans from the previous live index, crossing bitmap words
    // without rewriting the bitmap or the effect pool's occupancy.
    void next_live_effect() {
        g[eax]=g[edi]+1u;
        g[edi]=none;
        if(std::bit_cast<std::int32_t>(g[eax])>=0) {
            g[ebp]=read(g[esi]+0x38u);
            if(std::bit_cast<std::int32_t>(g[eax])<std::bit_cast<std::int32_t>(g[ebp])) {
                g[esi]=read(g[esi]+0x48u);
                do {
                    g[ecx]=g[eax]>>5u;
                    g[ebx]=1u<<(g[eax]&31u);
                    if(read(g[esi]+g[ecx]*4u)&g[ebx]) {
                        g[edi]=g[eax];
                        break;
                    }
                } while(++g[eax]!=g[ebp]);
                g[esi]=read(0x4f720cu);
            }
        }
        g[eax]=none;
        if(g[edi]!=none) {
            const auto stride=read(g[esi]+0x24u);
            g[ecx]=read(g[esi]+0x44u);
            const auto salt=read(g[ecx]+stride*g[edi],2);
            g[eax]=(salt<<16u)|g[edi];
        }
        flags.minus(g[eax],none,4);
        store(0x17a742u,g[esp]+0x10u,g[eax]);
    }

    void detach_effects() {
        g[esp]=flags.minus(g[esp],0x10u,4);
        push(0x17a573u,g[ebx]);push(0x17a574u,g[esi]);
        g[esi]=read(0x4f720cu);
        g[edx]=flags.logic(0,4);g[ecx]=g[esi];
        push(0x17a57fu,0x17a584u);
        auto eflags=flags.bits();
        native_effect_slot_scan_detail::run(s.memory,g,eflags,s.observe);
        flags.load(eflags);
        g[ecx]=flags.logic(none,4);
        flags.minus(g[eax],none,4);
        if(g[eax]!=none) {
            const auto stride=read(g[esi]+0x24u);
            g[edx]=read(g[esi]+0x44u);
            const auto salt=read(g[edx]+stride*g[eax],2);
            g[ecx]=flags.logic((salt<<16u)|g[eax],4);
        }
        flags.minus(g[ecx],none,4);
        g[ebx]=g[ecx];
        store(0x17a5a3u,g[esp]+8u,g[ebx]);
        if(g[ebx]!=none) {
            s.instruction_literal(0x17a5adu);
            g[edx]=read(0x4f7208u);
            push(0x17a5b3u,g[ebp]);push(0x17a5b4u,g[edi]);
            do {
                detach_live_effect();
                next_live_effect();
                g[ebx]=g[eax];
            } while(g[eax]!=none);
            g[edi]=s.pop();g[ebp]=s.pop();
        }
        g[esi]=s.pop();g[ebx]=s.pop();
        g[esp]=flags.plus(g[esp],0x10u,4);
        ret(12);
    }

    // 16B1F5's new weapon is NONE during map unload. The old weapon still
    // owns a real 17A570 detach call when one is registered in the slot.
    void clear_weapon() {
        const auto user=read(g[esp]+4u);
        g[eax]=g[eax]*0x1010u;
        g[ecx]=flags.plus(user*0x20ccu,read(views),4);
        push(0x16b20bu,g[esi]);
        g[esi]=g[eax]+g[ecx]+0xcu;
        g[eax]=read(g[esi]+4u);
        flags.minus(none,g[eax],4);
        if(g[eax]!=none) {
            push(0x16b21cu,0);
            push(0x16b21eu,g[eax]);
            push(0x16b21fu,user);
            push(0x16b223u,0x16b228u);
            detach_effects();
            flags.minus(none,none,4);
            store(0x16b22bu,g[esi]+4u,none);
        }
        g[esi]=s.pop();
        ret(4);
    }

    // 16B2B9 publishes the prediction delay after clearing the weapon.
    void reset_prediction(Word user,Word slot) {
        g[ecx]=slot*0x1010u;
        g[eax]=flags.plus(user*0x20ccu,read(views),4);
        push(0x16b2cbu,g[esi]);
        g[esi]=g[ecx]+g[eax]+0xcu;
        g[eax]=read(g[esi]+4u);
        flags.minus(g[eax],none,4);
        store(0x16b310u,g[esi]+0xf0u,30u,2);
        g[esi]=s.pop();
        ret();
    }

public:
    explicit Reset(State &state):s(state),g(state.gp),flags(state.flags) {}

    bool run() {
        const auto user=read(g[esp]+4u),slot=read(g[esp]+8u);
        if(user>=4u || slot>=2u)return false;
        const auto view=read(views)+user*0x20ccu;
        if(read(view+4u)!=none)return false;
        const auto weapon_slot=view+0xcu+slot*0x1010u;

        push(0x16ad45u,g[ebp]);g[ebp]=g[esp];
        g[esp]=flags.minus(g[esp],0x1cu,4);
        g[eax]=read(0x4ecc1cu);
        push(0x16ad50u,g[ebx]);push(0x16ad51u,g[esi]);
        store(0x16ad55u,g[ebp]-8u,g[eax]);
        g[esi]=view;g[ebx]=weapon_slot;
        const auto visible=read(g[ebx],1)&1u;
        g[eax]=(slot*0x1010u&0xffffff00u)|visible;
        flags.logic(visible,1);
        push(0x16ad75u,g[edi]);
        store(0x16ad76u,g[ebp]-0xcu,g[esi]);
        store(0x16ad79u,g[ebp]-0x1cu,g[ebx]);
        store(0x16ad7cu,g[ebp]-1u,visible,1);
        if(visible) {
            g[ecx]=slot;g[eax]=user;
            push(0x16ad87u,0);push(0x16ad89u,0x16ad8eu);
            hide_slot(user,slot);
        }
        push(0x16ad8eu,user);
        g[eax]=slot;g[edi]=flags.logic(none,4);
        push(0x16ad97u,0x16ad9cu);
        clear_weapon();

        store(0x16ad9cu,view,flags.logic(read(view)&~2u,4));
        const auto one=read(0x46a0d0u);
        s.xmm[0]=_mm_setzero_ps();s.xmm[1]=_mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(one)));
        constexpr std::array matrix{true,true,false,false,false,true,false,false,false,true,false,false,false};
        for(unsigned lane=0;lane<matrix.size();++lane)
            store(0x16adaau+lane*8u,view+0x2098u+lane*4u,matrix[lane]?one:0u);
        store(0x16ae12u,view,flags.logic(read(view)&~4u,4));
        store(0x16ae15u,g[ebx]+0x304u,flags.logic(0,4));
        store(0x16ae1cu,g[ebx],flags.logic(read(g[ebx])&~6u,4));

        g[ecx]=slot;g[eax]=user;
        push(0x16b14eu,0x16b153u);
        reset_prediction(user,slot);
        g[edi]=s.pop();g[esi]=s.pop();g[ebx]=s.pop();
        g[esp]=g[ebp];g[ebp]=s.pop();
        ret(8);
        return true;
    }
};

template<class State> bool reset_detached_slot(State &state) {
    return Reset(state).run();
}

} // namespace halo2::native_campaign_first_person_reset_tu15

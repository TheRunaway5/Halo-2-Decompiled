#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

template<class State> class MapDspEffect {
    using Word=std::uint32_t;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void store(Word pc,Word address,Word value) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,4,value);
    }
    void push(Word pc,Word value) {s.instruction_literal(pc);s.push(pc,value);}
    void ret(unsigned args=0) {s.pop();g[esp]+=args;}

    // The map sends exactly eight bytes. Each destination receives two
    // architecturally ordered dword writes and the source cursor advances.
    void copy_packet(Word pc) {
        g[eax]=g[ecx];g[ecx]=flags.right(g[ecx],2u,4,false);
        do {
            store(pc,g[edi],read(g[esi]));g[edi]+=4u;g[esi]+=4u;
        } while(--g[ecx]);
        g[ecx]=flags.logic(g[eax]&3u,4);
    }

    // 38DE59 places the payload into the SDK's CPU staging bank.
    void write_staging_packet() {
        g[eax]=read(g[ecx]+0x10u);g[ecx]=read(g[esp]+0xcu);
        push(0x38de62u,g[esi]);g[esi]=read(g[esp]+0xcu);
        push(0x38de67u,g[edi]);g[edi]=read(g[eax]);g[edi]=flags.plus(g[edi],read(g[esp]+0xcu),4);
        copy_packet(0x38de73u);
        g[edi]=s.pop();g[esi]=s.pop();ret(12);
    }

    void resolve_effect() {
        g[eax]=read(g[ecx]+0x20u);g[edx]=read(g[eax]);g[ecx]=read(g[esp]+4u);
        g[edx]=flags.increment(g[edx],4,true);flags.minus(g[ecx],g[edx],4);
        if(flags.cf || flags.zf) {
            g[ecx]=flags.shift(g[ecx],5u,4);g[eax]+=g[ecx]+8u;g[ecx]=read(g[esp]+8u);
            store(0x38849eu,g[ecx],g[eax]);g[eax]=flags.logic(0,4);
        } else g[eax]=0x88780032u;
        ret(8);
    }

    // 38860F publishes directly when the packet's deferred flag is clear.
    void publish_effect() {
        push(0x38860fu,g[ebp]);g[ebp]=g[esp];push(0x388612u,g[edi]);g[eax]=g[ebp]+8u;
        push(0x388616u,g[eax]);push(0x388617u,read(g[ebp]+8u));g[edi]=g[ecx];
        push(0x38861cu,0x388621u);resolve_effect();
        flags.logic(g[eax],4);
        if(!flags.sf) {
            g[ecx]=read(g[edi]+8u);g[eax]=read(g[ecx]+0x10u);g[eax]=read(g[eax]);
            g[edx]=read(g[ebp]+8u);g[eax]=read(g[eax]+0x804u);g[edx]=read(g[edx]+8u);
            push(0x38863du,g[ebx]);g[ebx]=read(g[ebp]+0x14u);push(0x388641u,g[esi]);
            push(0x388642u,g[ebx]);push(0x388643u,read(g[ebp]+0x10u));
            g[esi]=g[edx]+g[eax]*4u+0x17d0618u;g[esi]=flags.plus(g[esi],read(g[ebp]+0xcu),4);
            push(0x388650u,g[esi]);push(0x388651u,0x388656u);write_staging_packet();
            g[eax]=read(g[ebp]+8u);g[edi]=read(g[eax]+8u);g[edi]=flags.plus(g[edi],read(g[ebp]+0xcu),4);
            g[esi]=read(g[ebp]+0x10u);g[ecx]=g[ebx];copy_packet(0x3886a6u);
            g[esi]=s.pop();g[eax]=flags.logic(0,4);g[ebx]=s.pop();
        }
        g[edi]=s.pop();g[ebp]=s.pop();ret(20);
    }

    void sdk_effect_data() {
        push(0x3843cdu,g[ebp]);g[ebp]=g[esp];push(0x3843d0u,g[esi]);push(0x3843d1u,0x3843d6u);
        g[eax]=flags.logic(0,4);ret();
        flags.minus(read(0x390becu),0u,4);g[esi]=0;
        if(flags.zf) {
            g[eax]=read(g[ebp]+8u);g[eax]=read(g[eax]+0xcu);g[ecx]=read(g[eax]+0x14u);
            push(0x384401u,g[edi]);
            constexpr Word sites[]{0x384402u,0x384405u,0x384408u,0x38440bu,0x38440eu};
            for(unsigned i=0;i<5u;++i)push(sites[i],read(g[ebp]+0x1cu-i*4u));
            push(0x384411u,0x384416u);publish_effect();
            flags.logic(g[esi],4);g[edi]=s.pop();
        } else {
            flags.logic(g[esi],4);g[eax]=0x80004005u;
        }
        g[esi]=s.pop();g[ebp]=s.pop();ret(24);
    }

public:
    explicit MapDspEffect(State &state):s(state),g(state.gp),flags(state.flags) {}
    bool write() {
        // Passive-level callers require the SDK's actual exclusion service.
        if(!s.fs_base || !read(s.fs_base+0x24u,1) || (s.other_flags&0x400u) ||
           read(g[esp]+0x14u)!=8u || read(g[esp]+0x18u))return false;
        if(!read(0x390becu) && !read(g[esp]+4u))return false;
        push(0x3856edu,g[ebp]);g[ebp]=g[esp];
        push(0x3856f0u,read(g[ebp]+0x1cu));g[eax]=read(g[ebp]+8u);
        push(0x3856f6u,read(g[ebp]+0x18u));g[ecx]=g[eax];
        push(0x3856fbu,read(g[ebp]+0x14u));g[eax]=flags.plus(g[eax],-8u,4);
        push(0x385701u,read(g[ebp]+0x10u));g[ecx]=flags.minus(0,g[ecx],4);
        push(0x385706u,read(g[ebp]+0xcu));g[ecx]=flags.borrow(g[ecx],g[ecx],4);
        g[ecx]=flags.logic(g[ecx]&g[eax],4);push(0x38570du,g[ecx]);
        push(0x38570eu,0x385713u);sdk_effect_data();
        g[ebp]=s.pop();ret(24);
        return true;
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15

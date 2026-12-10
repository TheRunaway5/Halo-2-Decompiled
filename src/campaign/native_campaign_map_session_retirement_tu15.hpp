#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

template<class State> class MapSessionRetirement {
    using Word=std::uint32_t;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    static constexpr Word none=0xffffffffu;
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void store(Word pc,Word address,Word value,unsigned width=4) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void push(Word pc,Word value) {s.instruction_literal(pc);s.push(pc,value);}
    void ret(unsigned args=0) {s.pop();g[esp]+=args;}
    void al(Word value) {g[eax]=(g[eax]&0xffffff00u)|value;}

    bool admits_session() {
        const auto session=read(0x4dc04cu);
        if(!session)return false;
        const auto status=read(session+0x18u),kind=read(session+8u);
        if((status>=3u && status<=6u) || std::bit_cast<std::int32_t>(read(session+0x40u))>0 ||
           kind==4u || kind==5u)return false;
        for(unsigned i=0;i<15u;++i)if(read(session+0x44u+i*4u))return false;
        const auto game=read(0x4f63b8u);
        if(!game || !read(0x4dc050u))return false;
        const auto rules=read(0x56dfa0u+read(game+0xc14u)*4u);
        return !rules || read(0x51dfb1u,1);
    }

    // The empty 6A890 iterator still advances all fifteen registration slots.
    void skip_unregistered_channels() {
        g[esp]=flags.minus(g[esp],0xcu,4);push(0x6a7c3u,g[esi]);push(0x6a7c4u,g[edi]);
        g[edi]=read(g[esp]+0x18u);g[eax]=g[esp]+8u;push(0x6a7cdu,g[eax]);g[esi]=g[esp]+0x10u;
        store(0x6a7d2u,g[esp]+0x10u,none);store(0x6a7dau,g[esp]+0x14u,0u);
        push(0x6a7e2u,0x6a7e7u);
        g[ecx]=read(g[esi]+4u);al(flags.logic(0,1));flags.logic(g[ecx],4);push(0x6a899u,g[ebx]);
        do {
            g[ecx]=read(g[esi]+4u);flags.minus(g[ecx],15u,4);
            if(flags.zf)break;
            g[edx]=read(g[edi]+g[ecx]*4u+0x44u);g[ecx]=flags.increment(g[ecx],4,false);
            flags.logic(g[edx],4);store(0x6a8afu,g[esi]+4u,g[ecx]);
            g[ecx]=read(g[esi]+4u);flags.logic(g[ecx],4);
        } while(!flags.sf);
        g[ebx]=s.pop();ret(4);
        flags.logic(g[eax]&0xffu,1);g[edi]=s.pop();g[esi]=s.pop();g[esp]=flags.plus(g[esp],0xcu,4);ret(4);
    }

    void clear_first_records() {
        push(0x6bc90u,g[esi]);g[eax]=flags.plus(g[eax],0x88u,4);
        g[ecx]=flags.logic(none,4);g[esi]=4u;g[edx]=flags.logic(0,4);
        constexpr Word offsets[]{-8u,0x80u,0x108u,0x190u};
        constexpr Word sites[][4]={{0x6bca5u,0x6bca8u,0x6bcabu,0x6bcadu},{0x6bcb8u,0x6bcbeu,0x6bcc4u,0x6bccau},
                                   {0x6bcd8u,0x6bcdeu,0x6bce4u,0x6bceau},{0x6bcf8u,0x6bcfeu,0x6bd04u,0x6bd0au}};
        do {
            for(unsigned slot=0;slot<4u;++slot) {
                const auto record=g[eax]+offsets[slot];
                if(!flags.minus(read(record),g[ecx],4))continue;
                store(sites[slot][0],record,g[ecx]);store(sites[slot][1],record+4u,g[ecx]);
                store(sites[slot][2],record+8u,g[ecx]);store(sites[slot][3],record+0x20u,g[edx]);
            }
            g[eax]=flags.plus(g[eax],0x220u,4);g[esi]=flags.increment(g[esi],4,true);
        } while(g[esi]);
        g[esi]=s.pop();ret();
    }

    void clear_second_records() {
        push(0x6bd80u,g[esi]);g[eax]=flags.plus(g[eax],0x908u,4);
        g[ecx]=flags.logic(none,4);g[esi]=4u;g[edx]=flags.logic(0,4);
        constexpr Word offsets[]{-8u,0x88u,0x118u,0x1a8u};
        constexpr Word sites[][3]={{0x6bd95u,0x6bd98u,0x6bd9bu},{0x6bda5u,0x6bdabu,0x6bdb1u},
                                   {0x6bdbfu,0x6bdc5u,0x6bdcbu},{0x6bdd9u,0x6bddfu,0x6bde5u}};
        do {
            for(unsigned slot=0;slot<4u;++slot) {
                const auto record=g[eax]+offsets[slot];
                if(!flags.minus(read(record),g[ecx],4))continue;
                store(sites[slot][0],record,g[ecx]);store(sites[slot][1],record+4u,g[ecx]);
                store(sites[slot][2],record+8u,g[edx]);
            }
            g[eax]=flags.plus(g[eax],0x240u,4);g[esi]=flags.increment(g[esi],4,true);
        } while(g[esi]);
        g[esi]=s.pop();ret();
    }

    void retire_local_session() {
        push(0x6a210u,g[ebx]);push(0x6a211u,g[ebp]);g[ebp]=read(g[esp]+0xcu);
        push(0x6a216u,g[ebp]);push(0x6a217u,0x6a21cu);skip_unregistered_channels();
        g[eax]=read(g[ebp]+0x18u);g[ebx]=flags.logic(0,4);flags.minus(read(g[ebp]+0x40u),g[ebx],4);
        g[eax]=g[ebp];push(0x6a2dfu,0x6a2e4u);clear_first_records();
        g[eax]=g[ebp];push(0x6a2e6u,0x6a2ebu);clear_second_records();
        g[eax]=read(g[ebp]+8u);flags.minus(g[eax],5u,4);
        store(0x6a338u,g[ebp],g[ebx]);store(0x6a33bu,g[ebp]+4u,g[ebx]);store(0x6a33eu,g[ebp]+8u,g[ebx]);
        g[ebp]=s.pop();g[ebx]=s.pop();ret(4);
    }

    // 69350 tail-enters 19A7F0 after closing the local session publication.
    void retire_rule_publication() {
        g[eax]=read(0x4f63b8u);g[ecx]=read(g[eax]+0xc14u);
        g[eax]=read(0x56dfa0u+g[ecx]*4u);
        if(flags.logic(g[eax],4)) {
            al(read(0x51dfa0u,1));
            if(flags.logic(g[eax]&0xffu,1))store(0x19a80fu,0x51dfa0u,0u,1);
            al(read(0x51dfb1u,1));flags.logic(g[eax]&0xffu,1);
        }
        ret();
    }

public:
    explicit MapSessionRetirement(State &state):s(state),g(state.gp),flags(state.flags) {}
    bool run() {
        const auto suppressed=read(0x4f9c6cu,1);
        if(!suppressed && !admits_session())return false;
        al(suppressed);
        if(flags.logic(g[eax]&0xffu,1)) {ret();return true;}
        g[eax]=read(0x4dc050u);g[ecx]=read(g[eax]+8u);g[edx]=g[eax];
        g[eax]=flags.plus(g[eax],8u,4);
        if(flags.logic(g[ecx],4)) {store(0x6936au,g[ecx]+0x80u,0u);store(0x69374u,g[eax],0u);}
        store(0x6937au,g[edx]+0xcu,0u);store(0x69381u,g[edx]+4u,0u);
        g[eax]=read(0x4dc04cu);push(0x6938du,g[eax]);push(0x6938eu,0x69393u);
        retire_local_session();retire_rule_publication();
        return true;
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15

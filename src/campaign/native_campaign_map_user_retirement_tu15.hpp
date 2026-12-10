#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

template<class State> class MapUserRetirement {
    using Word=std::uint32_t;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    static constexpr Word none=0xffffffffu,users=0x4f54f0u,user_pool=0x4f54f4u,devices=0x55d770u;
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void store(Word pc,Word address,Word value) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,4,value);
    }
    void push(Word pc,Word value) {s.instruction_literal(pc);s.push(pc,value);}

    bool admitted(Word published) {
        if(s.other_flags&0x400u)return false;
        for(unsigned slot=0;slot<4u;++slot) {
            const auto handle=read(published+0xcu+slot*4u);
            if(handle==none)continue;
            const auto record=read(read(user_pool)+0x44u)+(handle&0xffffu)*0x21cu;
            const auto device_index=read(record+0x24u);
            if(device_index==none)continue;
            if(device_index>=4u)return false;
            const auto device=devices+device_index*0xc74u;
            if(!(read(device,1)&0x10u))continue;
            const auto identity=read(device+0x1f8u);
            if(identity!=none && identity==read(read(0x52be64u)+slot*0x1b0u+0x190u))return false;
        }
        return true;
    }

    bool find_user(Word comparison) {
        do {
            if(flags.minus(read(g[ecx]),none,4))return true;
            g[eax]=flags.increment(g[eax],4,false);
            g[ecx]=flags.plus(g[ecx],4u,4);
            flags.minus(g[eax],comparison,4);
        } while(flags.sf!=flags.of);
        return false;
    }

    void copy_user_snapshot() {
        g[esi]=g[eax]+0x18u;g[eax]=read(g[eax]+0x1f8u);
        flags.minus(g[eax],none,4);
        g[ecx]=0x78u;g[edi]=g[esp]+0x20u;
        do {
            store(0x1ef939u,g[edi],read(g[esi]));
            g[edi]+=4u;g[esi]+=4u;
        } while(--g[ecx]);
        store(0x1ef93bu,g[esp]+0x18u,g[eax]);
        if(g[eax]!=none) {
            g[ecx]=read(0x52be64u);g[ebx]=flags.product(g[edx],0x1b0u);
            flags.minus(read(g[ebx]+g[ecx]+0x190u),g[eax],4);
        }
    }

    void clear_user_snapshot() {
        g[ecx]=0x78u;g[eax]=flags.logic(0,4);g[edi]=g[esp]+0x20u;
        do {
            store(0x1ef9b6u,g[edi],g[eax]);g[edi]+=4u;
        } while(--g[ecx]);
    }

    void retire_user() {
        flags.minus(g[edx],none,4);
        g[eax]=read(read(users)+g[edx]*4u+0xcu);
        if(!flags.minus(g[eax],none,4))return;
        g[ecx]=read(user_pool);g[esi]=read(g[ecx]+0x44u);
        g[eax]=flags.logic(g[eax]&0xffffu,4);g[eax]=flags.product(g[eax],0x21cu);
        g[ecx]=read(g[eax]+g[esi]+0x24u);g[eax]=flags.plus(g[eax],g[esi],4);
        flags.minus(g[ecx],none,4);store(0x1ef8fdu,g[esp]+0x1cu,g[eax]);
        if(flags.zf)return;
        g[ecx]=flags.product(g[ecx],0xc74u);g[ecx]=flags.plus(g[ecx],devices,4);g[eax]=g[ecx];
        if(g[eax] && flags.logic(read(g[eax],1)&0x10u,1))copy_user_snapshot();
        else clear_user_snapshot();
    }

    void retire_users() {
        push(0x1ef880u,g[ebp]);g[ebp]=g[esp];g[esp]=flags.logic(g[esp]&~7u,4);
        g[esp]=flags.minus(g[esp],0x1f4u,4);g[ecx]=read(users);
        push(0x1ef892u,g[ebx]);push(0x1ef893u,g[esi]);
        g[edx]=flags.logic(none,4);g[eax]=flags.logic(0,4);push(0x1ef899u,g[edi]);
        g[ecx]=flags.plus(g[ecx],0xcu,4);
        if(find_user(4u))g[edx]=g[eax];
        flags.minus(g[edx],none,4);store(0x1ef8b5u,g[esp]+0x14u,g[edx]);
        while(g[edx]!=none) {
            retire_user();
            g[esi]=flags.logic(none,4);
            if(flags.minus(g[edx],none,4))g[eax]=g[edx]+1u;
            else g[eax]=flags.logic(0,4);
            flags.minus(g[eax],4u,4);
            if(flags.sf!=flags.of) {
                g[ecx]=read(users)+g[eax]*4u+0xcu;
                if(find_user(4u))g[esi]=g[eax];
            }
            flags.minus(g[esi],none,4);store(0x1efa55u,g[esp]+0x14u,g[esi]);
            if(flags.zf)break;
            g[edx]=read(g[esp]+0x14u);
        }
        g[edi]=s.pop();g[esi]=s.pop();g[ebx]=s.pop();g[esp]=g[ebp];g[ebp]=s.pop();
        s.pop();g[esp]+=4u;
    }

public:
    explicit MapUserRetirement(State &state):s(state),g(state.gp),flags(state.flags) {}
    bool run() {
        const auto published=read(users);
        if(!published || !admitted(published))return false;
        push(0x1eed90u,1u);push(0x1eed92u,0x1eed97u);
        retire_users();s.pop();
        return true;
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15

#pragma once

#include "campaign/native_campaign_flock_object_delete_tu15.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include <bit>

namespace halo2::native_campaign_map_retirement_tu15 {

// 29CB10 clears each live flock's attached-object chain before disabling the
// pool. The iterator keeps its original pool, but deletion can republish the
// pool used to find each subsequent chain head.
template<class State,class Retire>
void retire_flock_members(State &s,Retire &retire) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    constexpr auto descriptor=0x5020a8u;
    constexpr auto pool=0x52d88cu;
    constexpr auto object_pool=0x4ecbd0u;
    constexpr auto none=0xffffffffu;
    auto &g=s.gp;
    const auto store=[&](auto pc,auto address,auto width,auto value) {
        s.instruction_literal(pc);
        w(s.memory,s.observe,pc,address,width,value);
    };
    const auto push=[&](auto pc,auto value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    };
    const auto signed_dword=[](std::uint32_t value){return std::bit_cast<std::int32_t>(value);};
    const auto attachment_group=[&](auto body) {
        const auto offset=std::bit_cast<std::int16_t>(std::uint16_t(r(s.memory,body+0x13au,2)));
        return s.flags.plus(body,std::uint32_t(std::int32_t(offset)),4);
    };

    s.instruction_literal(0x29cb10u);
    g[0]=r(s.memory,descriptor,4);
    const auto active=r(s.memory,g[0]+1u,1);
    g[1]=(g[1]&0xffffff00u)|active;
    g[4]=s.flags.minus(g[4],0x14u,4);
    s.flags.logic(active,1);
    push(0x29cb1du,g[3]);
    push(0x29cb1eu,g[5]);
    push(0x29cb1fu,g[6]);
    push(0x29cb20u,g[7]);
    g[7]=r(s.memory,pool,4);
    const auto cursor=g[4]+0x1cu;
    if(active) {
        g[3]=g[7];
        store(0x29cb2bu,cursor,4,none);
    } else {
        g[3]=r(s.memory,g[4]+0x14u,4);
    }

    for(;;) {
        g[1]=r(s.memory,descriptor,4);
        const auto still_active=r(s.memory,g[1]+1u,1);
        g[0]=(g[0]&0xffffff00u)|still_active;
        if(!s.flags.logic(still_active,1))break;
        g[2]=s.flags.increment(r(s.memory,cursor,4),4,false);
        if(s.flags.sf)break;
        g[6]=r(s.memory,g[3]+0x38u,4);
        s.flags.minus(g[2],g[6],4);
        if(s.flags.sf==s.flags.of)break;
        g[0]=r(s.memory,g[3]+0x48u,4);
        do {
            g[1]=s.flags.logic(g[2]&31u,4);
            g[5]=s.flags.shift(1u,g[1],4);
            g[1]=g[2]>>5u;
            if(s.flags.logic(r(s.memory,g[0]+g[1]*4u,4)&g[5],4))break;
            g[2]=s.flags.increment(g[2],4,false);
            s.flags.minus(g[2],g[6],4);
        } while(signed_dword(g[2])<signed_dword(g[6]));
        if(signed_dword(g[2])>=signed_dword(g[6]))break;
        s.flags.minus(g[2],none,4);
        if(g[2]==none)break;
        g[0]=r(s.memory,g[3]+0x24u,4);
        g[1]=r(s.memory,g[3]+0x44u,4);
        g[0]=s.flags.plus(s.flags.product(g[0],g[2]),g[1],4);
        const auto salt=r(s.memory,g[0],2);
        g[0]=s.flags.logic(((salt<<16u)|g[2])&0xffffu,4);
        store(0x29cba4u,cursor,4,g[2]);
        g[2]=g[0]*5u;
        g[0]=r(s.memory,g[7]+0x44u,4);
        g[6]=r(s.memory,g[0]+g[2]*8u+4u,4);

        for(;;) {
            s.flags.minus(g[6],none,4);
            g[5]=g[6];
            if(g[6]==none)break;
            g[2]=r(s.memory,object_pool,4);
            g[0]=r(s.memory,g[2]+0x44u,4);
            g[6]=s.flags.logic(g[6]&0xffffu,4);
            g[1]=g[6]*3u;
            g[0]=r(s.memory,g[0]+g[1]*4u+8u,4);
            const auto kind=g[2]=r(s.memory,g[0]+0x134u,4);
            s.flags.minus(kind,1u,4);
            const auto group=kind==1u?(g[1]=attachment_group(g[0])):0u;
            g[6]=group?r(s.memory,group+8u,4):s.flags.logic(none,4);
            s.flags.minus(kind,1u,4);
            if(kind==1u) {
                g[1]=attachment_group(g[0]);
                if(g[1])store(0x29cbfdu,g[1],4,none);
            }
            push(0x29cc03u,g[5]);
            push(0x29cc04u,0x29cc09u);
            if(!native_campaign_flock_object_delete_tu15::delete_flock_object(s))
                retire(s,0xba570u,0x29cc04u);
            g[7]=r(s.memory,pool,4);
        }
    }

    store(0x29cb7bu,g[7]+0x29u,1,0u);
    g[7]=s.pop();
    g[6]=s.pop();
    g[5]=s.pop();
    g[3]=s.pop();
    g[4]=s.flags.plus(g[4],0x14u,4);
    s.pop();
}

} // namespace halo2::native_campaign_map_retirement_tu15

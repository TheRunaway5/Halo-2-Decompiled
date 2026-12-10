#pragma once

#include "campaign/native_campaign_extended_resource_retirement_tu15.hpp"
#include <array>

namespace halo2::native_campaign_map_retirement_tu15 {

// 14AC85 removes an extended presentation resource from its owning record,
// releases it, and removes its other published references.
template<class State,class Retire> class PublishedResourceRetirement {
    using Word=std::uint32_t;
    State &s;
    Retire &retire;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address) {
        return physics_step_detail::r(s.memory,address,4);
    }
    void store(Word pc,Word address,Word value,unsigned width=4) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void push(Word pc,Word value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    }
    bool row_has_resource(Word site,Word row) {
        g[0]=row;
        push(site,site+5u);
        flags.minus(read(row+8u),0,4);
        if(flags.zf)flags.minus(read(row+0xcu),0,4);
        const auto in_use=!flags.zf;
        g[0]=flags.logic(0,4);
        if(in_use)g[0]=flags.increment(g[0],4,false);
        s.pop();
        return flags.logic(g[0],1)!=0;
    }
    void clear_if_no_published_resources() {
        constexpr std::array roots{0x55c45cu,0x55c460u,0x55c834u,0x55c838u,
                                    0x55c878u,0x55c87cu,0x55ca40u,0x55ca44u};
        for(const auto field:roots) {
            flags.minus(read(field),0,4);
            if(!flags.zf) {
                g[0]=(g[0]&0xffffff00u)|1u;
                return;
            }
        }
        g[0]=(g[0]&0xffffff00u)|flags.logic(0,1);
        flags.minus(0u,0u,1);
        push(0x14acf4u,g[5]);
        g[7]=0x55c714u;
        g[5]=0x55c4bcu;
        do {
            flags.minus(g[5],0x55c5fcu,4);
            if(flags.sf==flags.of)break;
            if(row_has_resource(0x14ad09u,g[5]) ||
                row_has_resource(0x14ad18u,g[7]-0x118u) ||
                row_has_resource(0x14ad23u,g[7]))
                g[0]=(g[0]&0xffffff00u)|1u;
            g[5]=flags.plus(g[5],0x40u,4);
            g[7]=flags.plus(g[7],0x38u,4);
            flags.minus(g[0]&0xffu,0,1);
        } while(flags.zf);
        flags.minus(g[0]&0xffu,0,1);
        g[5]=s.pop();
        if(flags.zf)store(0x14ad3du,0x55c42cu,0,1);
    }

public:
    PublishedResourceRetirement(State &state,Retire &callback):s(state),retire(callback),g(s.gp),flags(s.flags) {}

    bool run() {
        constexpr auto extended=0x55c870u;
        const auto resource=g[6];
        const auto type=read(resource);
        if((type!=0x4681e8u && type!=0x468258u) || read(type+0x54u)!=0x19214eu ||
            read(type+0x50u)!=0x236bcdu || read(resource+0x74u)!=4u || read(resource+0x78u)!=4u)
            return false;
        g[0]=type;
        push(0x14ac87u,g[3]);
        push(0x14ac88u,g[7]);
        g[1]=resource;
        push(0x14ac8bu,0x14ac8eu);
        g[0]=read(resource+0x78u);
        s.pop();
        g[7]=g[0];
        g[0]=read(resource);
        g[1]=resource;
        push(0x14ac94u,0x14ac97u);
        g[0]=read(resource+0x74u);
        s.pop();
        g[1]=g[0];
        g[0]=g[7];
        push(0x14ac9bu,0x14aca0u);
        g[1]=flags.minus(g[1],0u,4);
        for(unsigned i=0;i<4;++i)g[1]=flags.increment(g[1],4,true);
        g[0]=flags.minus(g[0],4u,4);
        g[0]=flags.minus(0u,g[0],4);
        g[0]=flags.borrow(g[0],g[0],4);
        g[0]=flags.logic(~g[0]&extended,4);
        s.pop();
        g[2]=read(g[0]);
        push(0x14aca2u,resource);
        g[1]=g[0];
        const auto method=read(g[2]+0x20u);
        push(0x14aca5u,0x14aca8u);
        if(method!=0x23bbcfu || !ExtendedResourceRetirement(s,retire).run())retire(s,method,0x14aca5u);
        g[3]=flags.logic(0,4);
        clear_if_no_published_resources();
        g[1]=flags.logic(0,4);
        do {
            g[0]=g[1]+0x55ca70u;
            flags.minus(read(g[0]),resource,4);
            if(flags.zf)store(0x14ad4fu,g[0],0);
            g[1]=flags.plus(g[1],4u,4);
            flags.minus(g[1],0x8cu,4);
        } while(flags.cf);
        g[7]=s.pop();
        g[3]=s.pop();
        s.pop();
        return true;
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15

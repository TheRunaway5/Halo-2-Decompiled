#pragma once

#include "halo2/native_campaign_bsp_request_tu15.hpp"
#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_bsp_trigger_detail {

// 150732..150825. The caller still owns the player iterator and the checks
// after this region. Preserve its player/frame and reach the common 150829
// join after walking matching authored rows in their source order.
template<class State,class Contains>
bool scan(State &s,Contains contains) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    constexpr auto none=0xffffffffu;
    if(s.image!=SourcePhysicsContactImage::TitleUpdate15 ||
       r(s.memory,r(s.memory,0x4f3218u,4)+8u,4)!=1u)return false;

    auto &g=s.gp;
    const auto at=[&](std::uint32_t pc){s.instruction_literal(pc);};
    const auto object_rows=[&] {return r(s.memory,r(s.memory,0x4ecbd0u,4)+0x44u,4);};
    const auto signed_row=[](std::uint32_t bits) {
        return std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(bits)));
    };
    const auto player=g[6],frame=g[4];
    at(0x150732u);
    g[0]=r(s.memory,player+0x2cu,4);
    s.flags.minus(g[0],none,4);
    if(g[0]==none)return true;

    at(0x15073eu);
    const auto headers=object_rows();
    std::uint32_t top_body;
    do {
        g[1]=(g[0]&0xffffu)*3u;
        top_body=r(s.memory,headers+g[1]*4u+8u,4);
        g[0]=r(s.memory,top_body+0x14u,4);
    } while(g[0]!=none);
    g[2]=top_body;
    at(0x150773u);
    g[0]=r(s.memory,top_body+4u,4)>>18u;
    s.flags.logic(g[0]&1u,1);
    if(g[0]&1u)return true;

    at(0x150781u);
    const auto scenario=r(s.memory,0x4ecc20u,4);
    g[2]=scenario;
    g[0]=r(s.memory,scenario+0x130u,4);
    g[5]=0;
    s.flags.logic(g[0],4);
    w(s.memory,s.observe,0x150791u,frame+0x10u,4,scenario);
    if(std::bit_cast<std::int32_t>(g[0])>0) {
        std::int32_t index=0;
        do {
            at(0x1507a0u);
            const auto rows=r(s.memory,g[2]+0x134u,4);
            const auto transition=rows+std::uint32_t(index)*0xeu;
            g[3]=transition;
            const auto source_bsp=r(s.memory,transition+2u,2);
            g[1]=(rows&0xffff0000u)|source_bsp;
            if(source_bsp==r(s.memory,0x474c24u,2)) {
                const auto unit=r(s.memory,player+0x2cu,4);
                const auto volume=signed_row(r(s.memory,transition,2));
                if(unit!=none) {
                    g[0]=std::uint32_t(volume);
                    g[1]=object_rows();
                    g[2]=(unit&0xffffu)*3u;
                    g[7]=r(s.memory,g[1]+g[2]*4u+8u,4)+0x30u;
                    at(0x1507deu);
                    s.push(0x1507deu,0x1507e3u);
                    contains(s);
                    if(g[0]&0xffu) {
                        at(0x1507e7u);
                        const auto context=r(s.memory,0x4f54f0u,4);
                        const auto datum=r(s.memory,frame+0x1cu,4);
                        w(s.memory,s.observe,0x1507f0u,context+0xa4u,2,std::uint16_t(index));
                        w(s.memory,s.observe,0x1507f7u,context+0xa6u,2,0);
                        w(s.memory,s.observe,0x150800u,context+0xa8u,4,datum);
                        at(0x15080au);
                        const auto destination=signed_row(r(s.memory,transition+4u,2));
                        s.push(0x15080au,0x15080fu);
                        native_campaign_request_bsp_tu15(s.memory,std::int16_t(destination),s.observe);
                        s.pop();
                    }
                    g[2]=r(s.memory,frame+0x10u,4);
                }
            }
            at(0x150813u);
            g[1]=r(s.memory,g[2]+0x130u,4);
            ++g[5];
            index=signed_row(g[5]);
            g[0]=std::uint32_t(index);
            s.flags.minus(g[0],g[1],4);
        } while(index<std::bit_cast<std::int32_t>(g[1]));
    }
    g[5]=r(s.memory,frame+0x1cu,4);
    return true;
}

}

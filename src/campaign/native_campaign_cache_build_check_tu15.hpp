#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_build_check_tu15 {

// 12130 checks the build string with the original case-sensitive, unsigned
// byte comparison. The source table has one row, and its first word is the
// expected build string's retained address.
template<class State> void check_build(State &state) {
    using Word=std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    auto &gp=state.gp;
    auto &flags=state.flags;
    const auto read=[&](Word address,unsigned width=4) {
        return physics_step_detail::r(state.memory,address,width);
    };
    const auto push=[&](Word site,Word value) {
        state.instruction_literal(site);
        state.push(site,value);
    };

    push(0x12130u,gp[ebx]);
    push(0x12131u,gp[ebp]);
    gp[ebp]=read(gp[esp]+0xcu);
    push(0x12136u,gp[esi]);
    push(0x12137u,gp[edi]);
    state.set(eax,flags.logic(0,1),1,0);
    gp[edi]=flags.logic(0,4);
    gp[esi]=read(0x44892cu);
    gp[ecx]=gp[ebp];

    const auto compare_byte=[&](Word offset) {
        const auto actual=read(gp[ecx]+offset,1);
        state.set(ebx,actual,1,0);
        state.set(edx,actual,1,0);
        flags.minus(actual,read(gp[esi]+offset,1),1);
    };
    for (;;) {
        compare_byte(0);
        if (!flags.zf || !flags.logic(gp[edx]&0xffu,1)) break;
        compare_byte(1);
        if (!flags.zf) break;
        gp[ecx]=flags.plus(gp[ecx],2u,4);
        gp[esi]=flags.plus(gp[esi],2u,4);
        if (!flags.logic(gp[edx]&0xffu,1)) break;
    }

    const bool equal=flags.zf;
    if (equal) {
        gp[ecx]=flags.logic(0,4);
    } else {
        gp[ecx]=flags.borrow(gp[ecx],gp[ecx],4);
        gp[ecx]=flags.borrow(gp[ecx],0xffffffffu,4);
    }
    flags.logic(gp[ecx],4);
    if (!equal) {
        gp[edi]=flags.plus(gp[edi],8u,4);
        flags.minus(gp[edi],8u,4);
    }
    gp[edi]=state.pop();
    gp[esi]=state.pop();
    gp[ebp]=state.pop();
    if (equal) state.set(eax,1u,1,0);
    gp[ebx]=state.pop();
    state.instruction_literal(equal?0x1218au:0x12181u);
    state.pop();
    gp[esp]+=4u;
}

} // namespace halo2::native_campaign_cache_build_check_tu15

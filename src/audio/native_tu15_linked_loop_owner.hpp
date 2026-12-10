#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"
#include <array>
#include <bit>

namespace halo2::native_tu15_sound {

// 18FFB0 returns the first live loop datum owned by the supplied object
// whose linked bit is set. Its callers compare EAX immediately after RET.
template<class Store,class Scan>
void find_linked_loop_owner(SourcePhysicsContactMemory &memory,
    std::array<std::uint32_t,8> &g,Store store,Scan scan) {
    using Word=std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    constexpr Word pool_address=0x4f9b5cu,none=0xffffffffu;
    const auto read=[&](Word address,unsigned width=4) {
        return physics_step_detail::r(memory,address,width);
    };
    const auto push=[&](Word site,Word value) {
        g[esp]-=4u;
        store(site,g[esp],value);
    };
    const auto pop=[&] {
        const auto value=read(g[esp]);
        g[esp]+=4u;
        return value;
    };
    const auto before=[](Word index,Word limit) {
        return std::bit_cast<std::int32_t>(index)<std::bit_cast<std::int32_t>(limit);
    };
    const auto datum=[&](Word row,Word index) {return (read(row,2)<<16u)|index;};

    push(0x18ffb0u,g[ebp]);
    g[ebp]=read(pool_address);
    g[edx]=0;
    g[ecx]=g[ebp];
    push(0x18ffbbu,0x18ffc0u);
    scan();
    g[ecx]=g[eax];
    g[eax]=none;
    if(g[ecx]!=none) {
        g[eax]=read(g[ebp]+0x24u);
        g[edx]=read(g[ebp]+0x44u);
        g[eax]=datum(g[edx]+g[eax]*g[ecx],g[ecx]);
    }
    if(g[eax]!=none) {
        push(0x18ffe5u,g[ebx]);
        push(0x18ffe6u,g[esi]);
        push(0x18ffe7u,g[edi]);
        do {
            g[edx]=read(g[ebp]+0x44u);
            g[edi]=read(g[esp]+0x14u);
            g[ecx]=g[eax]&0xffffu;
            g[esi]=g[ecx]*3u;
            g[edx]+=g[esi]*8u;
            g[esi]=read(g[edx]+0xcu);
            if(g[esi]==g[edi]) {
                g[edx]=(g[edx]&0xffffff00u)|(read(g[edx]+4u,1)>>5u);
                if(g[edx]&1u)break;
            }
            g[eax]=g[ecx]+1u;
            g[edx]=none;
            g[edi]=read(g[ebp]+0x38u);
            if(before(g[eax],g[edi])) {
                g[esi]=read(g[ebp]+0x48u);
                do {
                    g[ecx]=g[eax]&31u;
                    g[ebx]=1u<<g[ecx];
                    g[ecx]=g[eax]>>5u;
                    if(read(g[esi]+g[ecx]*4u)&g[ebx]) {
                        g[edx]=g[eax];
                        break;
                    }
                    ++g[eax];
                } while(before(g[eax],g[edi]));
            }
            g[eax]=none;
            if(g[edx]!=none) {
                g[ecx]=read(g[ebp]+0x24u)*g[edx];
                g[eax]=read(g[ebp]+0x44u);
                g[eax]=datum(g[eax]+g[ecx],g[edx]);
            }
        } while(g[eax]!=none);
        g[edi]=pop();
        g[esi]=pop();
        g[ebx]=pop();
    }
    g[ebp]=pop();
    pop();
    g[esp]+=4u;
}

} // namespace halo2::native_tu15_sound

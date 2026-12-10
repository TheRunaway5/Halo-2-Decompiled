#pragma once

#include "campaign/native_campaign_flock_light_spatial_tu15.hpp"
#include "campaign/native_campaign_flock_owned_lights_tu15.hpp"
#include "physics/runtime/physics_step_internal.hpp"
#include <vector>

namespace halo2::native_campaign_flock_object_detach_tu15 {

struct Detachment {
    std::uint32_t pool{},rows{};
};

inline constexpr std::uint32_t none=0xffffffffu;

inline std::uint32_t widen16(std::uint32_t value) {
    return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
}

inline bool supports_lights(const SourcePhysicsContactMemory &memory,std::uint32_t body,bool root) {
    const auto read=[&](std::uint32_t address,unsigned width=4) {return physics_step_detail::r(memory,address,width);};
    if(!(read(body+4u)&0x10u))return true;
    const auto size=read(body+0x11cu,2);
    if(size&0x8000u || (root && size!=8u))return false;
    auto descriptor=body+widen16(read(body+0x11eu,2));
    for(auto count=size>>3;count;--count,descriptor+=8u) {
        const auto attachment=read(descriptor+4u);
        if(read(descriptor,1) || attachment==none) {
            if(root)return false;
            continue;
        }
        const auto light_pool=read(0x4ecbdcu),light_rows=read(light_pool+0x44u);
        const auto light=light_rows+(attachment&0xffffu)*0x110u;
        if((read(light+2u,1)&2u) && read(light+0x10u)!=none &&
           !native_campaign_flock_light_spatial_tu15::partition_present(memory))return false;
    }
    return true;
}

// BA570 passes (detach, reconnect, siblings, ready) = (1, 0, 0, 0).
// Each recursive child inherits detach/reconnect and enables siblings and ready.
inline std::optional<Detachment> find_detachment(const SourcePhysicsContactMemory &memory,std::uint32_t datum) {
    const auto read=[&](std::uint32_t address,unsigned width=4) {return physics_step_detail::r(memory,address,width);};
    const auto pool=read(0x4ecbd0u),rows=read(pool+0x44u);
    const Detachment item{pool,rows};
    const auto header=rows+(datum&0xffffu)*12u,body=read(header+8u);
    if((read(header+2u,1)&0x10u) || (read(body+4u)&0x41u) || read(body+0x14u)!=none ||
       !supports_lights(memory,body,true))return std::nullopt;
    const auto first_child=read(body+0x10u);
    if(first_child==none)return item;

    struct Link {std::uint32_t datum,parent;};
    const auto limit=read(pool+0x38u);
    if(limit>0x10000u)return std::nullopt;
    std::vector<bool> visited(limit);
    std::vector<Link> pending{{first_child,datum}};
    while(!pending.empty()) {
        const auto link=pending.back();pending.pop_back();
        const auto index=link.datum&0xffffu;
        if(index>=limit || visited[index])return std::nullopt;
        visited[index]=true;
        const auto child_header=rows+index*12u;
        if(read(child_header,2)!=(link.datum>>16))return std::nullopt;
        const auto child_body=read(child_header+8u);
        if(!child_body || read(child_body+0x14u)!=link.parent)return std::nullopt;
        // A ready object's early return also skips the rest of its sibling list.
        if((read(child_header+2u,1)&0x10u) || (read(child_body+4u,1)&1u))continue;
        if(((read(child_body+4u)&0x40u) && !supports_owned_lights(memory,link.datum)) ||
           !supports_lights(memory,child_body,false))return std::nullopt;
        const auto sibling=read(child_body+0x0cu),child=read(child_body+0x10u);
        if(sibling!=none)pending.push_back({sibling,link.parent});
        if(child!=none)pending.push_back({child,link.datum});
    }
    return item;
}

template<class State> class FlockObjectDetachment {
    using Word=std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;
    const Detachment &item;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void push(Word pc,Word value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    }
    void ret(unsigned cleanup=0) {s.pop();g[esp]+=cleanup;}
    void low_byte(unsigned reg,Word value) {g[reg]=(g[reg]&0xffffff00u)|(value&0xffu);}

    void check_ancestor() {
        push(0xc0fb0u,0xc0fb5u);
        g[eax]=item.pool;
        push(0xbbd15u,g[esi]);
        g[esi]=item.rows;g[edx]=g[edi];
        g[ecx]=read(g[edi]+0x14u);
        low_byte(eax,0u);
        g[esi]=s.pop();ret();
        low_byte(ebx,g[eax]);flags.logic(g[ebx]&0xffu,1);
    }

    bool prepare_object() {
        s.instruction_literal(0xc0f70u);
        g[esi]=read(g[esp]+0x14u);g[ecx]=item.pool;g[edx]=item.rows;
        low_byte(ecx,read(g[esp]+0x24u,1));
        flags.logic(g[ecx]&0xffu,1);
        g[eax]=item.rows+(g[esi]&0xffffu)*12u;g[edi]=read(g[eax]+8u);
        if(flags.zf) {
            g[ecx]=g[esi];
            check_ancestor();
            return true;
        }
        flags.logic(read(g[eax]+2u,1)&0x10u,1);
        if(!flags.zf)return false;
        flags.logic(read(g[edi]+4u,1)&1u,1);
        if(!flags.zf)return false;
        low_byte(ebx,0);
        return true;
    }

    void refresh_lights() {
        g[eax]=flags.right(read(g[edi]+4u),4u,4,false);
        flags.logic(g[eax]&1u,1);
        if(flags.zf)return;
        g[eax]=widen16(read(g[edi]+0x11cu,2))>>3;
        g[ecx]=g[edi]+widen16(read(g[edi]+0x11eu,2));
        flags.logic(g[eax],4);
        if(flags.zf)return;
        g[esi]=g[ecx]+4u;g[ebp]=g[eax];
        do {
            low_byte(eax,read(g[esi]-4u,1));
            if(!(g[eax]&0xffu) && (g[eax]=read(g[esi]))!=none) {
                low_byte(ecx,read(g[esp]+0x18u,1));
                flags.logic(g[ecx]&0xffu,1);
                if(!flags.zf) {
                    push(0xc0fffu,0xc1004u);
                    native_campaign_flock_light_spatial_tu15::unlink_light(s);
                }
                low_byte(eax,read(g[esp]+0x1cu,1));
                flags.logic(g[eax]&0xffu,1);
            }
            g[esi]=flags.plus(g[esi],8u,4);g[ebp]=flags.increment(g[ebp],4,true);
        } while(g[ebp]);
        g[esi]=read(g[esp]+0x14u);
    }

    void detach_placed_lights() {
        g[edx]=flags.right(read(g[edi]+4u),6u,4,false);
        flags.logic(g[edx]&1u,1);
        if(flags.zf)return;
        g[eax]=read(g[esp]+0x1cu);
        g[ecx]=read(g[esp]+0x18u);
        push(0xc1031u,g[eax]);
        push(0xc1032u,g[ecx]);
        push(0xc1033u,g[esi]);
        push(0xc1034u,0xc1039u);
        const auto remove=[](State &child) {native_campaign_flock_light_spatial_tu15::remove_partition(child);};
        OwnedLightsDetachment(s,remove).run();
    }

    bool descend() {
        detach_placed_lights();
        g[eax]=read(g[edi]+0x10u);
        if(g[eax]==none)return false;
        g[ecx]=read(g[esp]+0x1cu);
        flags.logic(g[ebx]&0xffu,1);
        low_byte(edx,1u);
        push(0xc104au,g[edx]);
        g[edx]=read(g[esp]+0x1cu);
        push(0xc104fu,1u);push(0xc1051u,g[ecx]);push(0xc1052u,g[edx]);push(0xc1053u,g[eax]);
        push(0xc1054u,0xc1059u);
        return true;
    }

    bool advance_sibling() {
        low_byte(eax,read(g[esp]+0x20u,1));
        flags.logic(g[eax]&0xffu,1);
        if(flags.zf)return false;
        g[eax]=read(g[edi]+0x0cu);
        flags.minus(g[eax],none,4);
        if(flags.zf)return false;
        s.instruction_literal(0xc1069u);
        physics_step_detail::w(s.memory,s.observe,0xc1069u,g[esp]+0x14u,4,g[eax]);
        return true;
    }

    void open_frame() {
        push(0xc0f60u,g[ebx]);push(0xc0f61u,g[ebp]);push(0xc0f62u,g[esi]);push(0xc0f63u,g[edi]);
    }

public:
    FlockObjectDetachment(State &state,const Detachment &data):s(state),g(state.gp),flags(state.flags),item(data) {}
    void run() {
        unsigned descendants=0;
        open_frame();
        for(;;) {
            if(prepare_object()) {
                refresh_lights();
                if(descend()) {
                    ++descendants;
                    open_frame();
                    continue;
                }
                if(advance_sibling())continue;
            }
            // The source stack already holds the suspended parent frames.
            // Restore each frame before visiting that parent's next sibling.
            do {
                g[edi]=s.pop();g[esi]=s.pop();g[ebp]=s.pop();g[ebx]=s.pop();
                s.instruction_literal(0xc1076u);
                ret(20);
                if(!descendants)return;
                --descendants;
            } while(!advance_sibling());
        }
    }
};

template<class State> bool detach_flock_object(State &state) {
    const auto read=[&](std::uint32_t address) {return physics_step_detail::r(state.memory,address);};
    const auto stack=state.gp[4];
    if(read(stack)!=0xba5b5u || read(stack+8u)!=1u || read(stack+12u) || read(stack+16u) || read(stack+20u))return false;
    const auto item=find_detachment(state.memory,read(stack+4u));
    if(!item)return false;
    FlockObjectDetachment(state,*item).run();
    return true;
}

} // namespace halo2::native_campaign_flock_object_detach_tu15

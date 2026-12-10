#pragma once

#include "campaign/native_campaign_flock_light_spatial_tu15.hpp"
#include <bit>

namespace halo2::native_campaign_flock_object_detach_tu15 {

// The child walk can admit only the known 0x110-byte light rows. Check
// partition ownership before C0F60 or BA570 changes any caller state.
inline bool supports_owned_lights(const SourcePhysicsContactMemory &memory, std::uint32_t owner) {
    using physics_step_detail::r;
    try {
        const auto pool = r(memory, 0x4ecbdcu);
        if (!pool) return false;
        const auto limit = r(memory, pool + 0x38u);
        if (!limit) return true;
        if (limit > 0x10000u || r(memory, pool + 0x24u) != 0x110u) return false;
        const auto rows = r(memory, pool + 0x44u);
        const auto bits = r(memory, pool + 0x48u);
        if (!rows || !bits) return false;
        for (std::uint32_t base = 0; base < limit; base += 32u) {
            auto active = r(memory, bits + (base >> 5u) * 4u);
            while (active) {
                const auto index = base + std::countr_zero(active);
                if (index >= limit) break;
                active &= active - 1u;
                const auto row = rows + index * 0x110u;
                if (r(memory, row + 0x58u) == owner && (r(memory, row + 2u, 1) & 2u) &&
                    r(memory, row + 0x10u) != 0xffffffffu &&
                    !native_campaign_flock_light_spatial_tu15::partition_present(memory))
                    return false;
            }
        }
        return true;
    } catch (const std::runtime_error &) {
        return false;
    }
}

// C3750's detach path walks the live light bitmap in ascending order. The
// matching light can own partition references independent of node attachments.
template<class State,class Remove> class OwnedLightsDetachment {
    using Word=std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;
    Remove &remove;

    void at(Word pc) {s.instruction_literal(pc);}
    Word read(Word pc,Word address,unsigned width=4) {
        at(pc);
        return physics_step_detail::r(s.memory,address,width);
    }
    void write(Word pc,Word address,Word value,unsigned width=4) {
        at(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void push(Word pc,Word value) {
        at(pc);
        s.push(pc,value);
    }
    Word pop(Word pc) {at(pc);return s.pop();}
    void al(Word value) {g[eax]=(g[eax]&0xffffff00u)|(value&0xffu);}

    bool next_light() {
        g[eax]=read(0xc3770u,g[esp]+0x20u);
        at(0xc3774u);g[eax]=flags.increment(g[eax],4,false);
        at(0xc3775u);
        if(flags.sf)return false;
        g[esi]=read(0xc3777u,g[ebx]+0x38u);
        at(0xc377au);flags.minus(g[eax],g[esi],4);
        at(0xc377cu);
        if(flags.sf==flags.of)return false;
        g[edx]=read(0xc377eu,g[ebx]+0x48u);
        do {
            at(0xc3781u);g[ecx]=g[eax];
            at(0xc3783u);g[ecx]=flags.logic(g[ecx]&31u,4);
            at(0xc3786u);g[ebp]=1u;
            at(0xc378bu);g[ebp]=flags.shift(g[ebp],g[ecx],4);
            at(0xc378du);g[ecx]=g[eax];
            at(0xc378fu);g[ecx]=flags.right(g[ecx],5u,4,true);
            flags.logic(read(0xc3792u,g[edx]+g[ecx]*4u)&g[ebp],4);
            at(0xc3795u);
            if(!flags.zf)return true;
            at(0xc3797u);g[eax]=flags.increment(g[eax],4,false);
            at(0xc3798u);flags.minus(g[eax],g[esi],4);
            at(0xc379au);
        } while(flags.sf!=flags.of);
        return false;
    }

    bool same_owner() {
        g[ecx]=read(0xc37adu,g[ebx]+0x24u);
        g[ebp]=read(0xc37b0u,g[ebx]+0x44u);
        at(0xc37b3u);g[ecx]=flags.product(g[ecx],g[eax]);
        g[edx]=read(0xc37b6u,g[esp]+0x28u);
        at(0xc37bau);g[ecx]=flags.plus(g[ecx],g[ebp],4);
        const auto salt=std::uint16_t(read(0xc37bcu,g[ecx],2));
        g[ebp]=std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(salt)));
        at(0xc37bfu);g[ebp]=flags.shift(g[ebp],16u,4);
        at(0xc37c2u);g[ebp]=flags.logic(g[ebp]|g[eax],4);
        write(0xc37c4u,g[esp]+0x20u,g[eax]);
        flags.minus(read(0xc37c8u,g[ecx]+0x58u),g[edx],4);
        at(0xc37cbu);
        return flags.zf;
    }

    void detach() {
        al(read(0xc37cdu,g[esp]+0x2cu,1));
        at(0xc37d1u);flags.logic(g[eax]&0xffu,1);
        at(0xc37d3u);
        if(flags.zf)return;
        g[ecx]=read(0xc37d5u,g[ebx]+0x44u);
        at(0xc37d8u);g[esi]=g[ebp];
        at(0xc37dau);g[esi]=flags.logic(g[esi]&0xffffu,4);
        at(0xc37e0u);g[esi]=flags.product(g[esi],0x110u);
        al(read(0xc37e6u,g[esi]+g[ecx]+2u,1));
        at(0xc37eau);g[esi]=flags.plus(g[esi],g[ecx],4);
        at(0xc37ecu);flags.logic(g[eax]&2u,1);
        at(0xc37eeu);
        if(flags.zf)return;
        at(0xc37f0u);g[eax]=g[esi]+0x10u;
        push(0xc37f3u,g[eax]);
        push(0xc37f4u,g[ebp]);
        at(0xc37f5u);g[edi]=0x4ecbe0u;
        push(0xc37fau,0xc37ffu);
        at(0x1d30f0u);
        remove(s);
        const auto status=flags.logic(read(0xc37ffu,g[esi]+2u,1)&0xf7u,1);
        physics_step_detail::w(s.memory,s.observe,0xc37ffu,g[esi]+2u,1,status);
        g[edi]=read(0xc3803u,g[esp]+0x10u);
    }

public:
    OwnedLightsDetachment(State &state,Remove &child):s(state),g(state.gp),flags(state.flags),remove(child) {}

    void run() {
        at(0xc3750u);g[esp]=flags.minus(g[esp],0x14u,4);
        push(0xc3753u,g[ebx]);
        g[ebx]=read(0xc3754u,0x4ecbdcu);
        push(0xc375au,g[ebp]);
        push(0xc375bu,g[esi]);
        push(0xc375cu,g[edi]);
        at(0xc375du);g[edi]=flags.logic(0u,4);
        write(0xc375fu,g[esp]+0x20u,0xffffffffu);
        write(0xc3767u,g[esp]+0x10u,g[edi]);
        at(0xc376bu);
        while(next_light()) {
            at(0xc37a8u);flags.minus(g[eax],0xffffffffu,4);
            at(0xc37abu);
            if(flags.zf)break;
            if(!same_owner())continue;
            detach();
            al(read(0xc3807u,g[esp]+0x30u,1));
            at(0xc380bu);flags.logic(g[eax]&0xffu,1);
            at(0xc380du); // BA570's reconnect argument is zero.
            at(0xc3815u);g[edi]=flags.increment(g[edi],4,false);
            at(0xc3816u);
            write(0xc3767u,g[esp]+0x10u,g[edi]);
            at(0xc376bu);
        }
        at(0xc379cu);g[eax]=g[edi];
        g[edi]=pop(0xc379eu);
        g[esi]=pop(0xc379fu);
        g[ebp]=pop(0xc37a0u);
        g[ebx]=pop(0xc37a1u);
        at(0xc37a2u);g[esp]=flags.plus(g[esp],0x14u,4);
        at(0xc37a5u);
        s.pop();
        g[esp]+=12u;
    }
};

} // namespace halo2::native_campaign_flock_object_detach_tu15

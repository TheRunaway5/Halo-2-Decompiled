#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

template<class State> class MapCallbacks {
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
    void load_low_byte(unsigned reg,Word value) {g[reg]=(g[reg]&0xffffff00u)|value;}

    // 157FC0 clears the map's fixed table using the caller's direction flag.
    void reset_fixed_table() {
        push(0x157fc0u,g[edi]);
        g[eax]=flags.logic(0,4);
        g[ecx]=0x143u;g[edi]=0x4f5508u;
        const Word stride=(s.other_flags&0x400u)?-4u:4u;
        do {
            store(0x157fcdu,g[edi],g[eax]);
            g[edi]+=stride;
        } while(--g[ecx]);
        g[eax]=read(0x4f5504u);
        store(0x157fd4u,g[eax],0u,1);
        g[edi]=s.pop();
    }

    // 1F290 disconnects occupied slots before 226A0 clears its map handle.
    void clear_presentation_links() {
        push(0x226a0u,0x226a5u);
        load_low_byte(eax,read(0x4c2ac0u,1));
        if(flags.logic(g[eax]&0xffu,1)) {
            push(0x1f29du,g[esi]);push(0x1f29eu,g[edi]);
            constexpr Word object_sites[]{0x1f2d5u,0x1f301u,0x1f328u,0x1f353u};
            constexpr Word slot_sites[]{0x1f2d9u,0x1f305u,0x1f32cu,0x1f357u};
            g[edx]=none;
            auto slot=0x4c2ad0u;
            for(unsigned group=0;group<0x80u;++group) {
                for(unsigned index=0;index<4u;++index) {
                    const auto address=slot+index*8u;
                    if(const auto handle=read(address);handle!=none) {
                        const auto rows=read(read(0x55c404u)+0x44u);
                        const auto record=rows+(handle&0xffffu)*0x38u;
                        store(object_sites[index],record+0x34u,none);
                        store(slot_sites[index],address,none);
                    }
                }
                slot+=0x20u;
            }
            g[eax]=slot+0x10u;g[ecx]=0x200u;
            flags.minus(g[ecx],0x200u,4);
            g[edi]=s.pop();g[esi]=s.pop();
        }
        s.pop();
        store(0x226a5u,0x4922a0u,0);
    }

    void retire_record_slots() {
        load_low_byte(eax,read(0x4f9c6cu,1));
        if(flags.logic(g[eax]&0xffu,1))return;
        g[eax]=read(0x4f54f4u);
        store(0x14e13eu,g[eax]+0x29u,0u,1);
        push(0x14e142u,0x14e147u);
        g[eax]=flags.plus(read(0x5020a4u),0xau,4);
        g[edx]=flags.logic(none,4);g[ecx]=2u;
        do {
            store(0x1d02a0u,g[eax]-0xau,g[edx]);store(0x1d02a3u,g[eax]-6u,g[edx]);
            store(0x1d02a6u,g[eax],0u,2);
            g[eax]=flags.plus(g[eax],0x1cu,4);g[ecx]=flags.increment(g[ecx],4,true);
        } while(g[ecx]);
        s.pop();
        g[eax]=read(0x4f54f0u);
        store(0x14e14cu,g[eax],0u);store(0x14e152u,g[eax]+8u,0u,2);store(0x14e158u,g[eax]+0xau,0u,2);
        g[ecx]=flags.logic(none,4);g[edx]=g[eax]+0xcu;
        store(0x14e164u,g[edx],g[ecx]);store(0x14e166u,g[edx]+4u,g[ecx]);
        store(0x14e169u,g[edx]+8u,g[ecx]);store(0x14e16cu,g[edx]+0xcu,g[ecx]);
        g[eax]=flags.plus(g[eax],0x1cu,4);
        store(0x14e175u,g[eax],g[ecx]);store(0x14e177u,g[eax]+4u,g[ecx]);
        store(0x14e17au,g[eax]+8u,g[ecx]);store(0x14e17du,g[eax]+0xcu,g[ecx]);
    }

public:
    explicit MapCallbacks(State &state):s(state),g(state.gp),flags(state.flags) {}
    bool retire(Word owner) {
        switch(owner) {
        case 0x17e730u:
            g[ecx]=read(0x4f7210u);g[edx]=read(0x4f7214u);
            load_low_byte(eax,flags.logic(0,1));
            store(0x17e73eu,g[ecx]+0x29u,0u,1);store(0x17e741u,g[edx]+0x29u,0u,1);
            break;
        case 0x157fc0u:
            reset_fixed_table();
            break;
        case 0x2b580u:
            g[eax]=read(0x515f14u);
            if(flags.logic(g[eax],4)) {
                load_low_byte(ecx,read(g[eax]+0x29u,1));
                if(flags.logic(g[ecx]&0xffu,1))store(0x2b590u,g[eax]+0x29u,0u,1);
            }
            break;
        case 0x226a0u:
            clear_presentation_links();
            break;
        case 0x1f4790u:
            g[eax]=read(0x52be6cu);
            store(0x1f4795u,g[eax]+0x20u,0u,1);
            break;
        case 0x10fb60u:
            g[eax]=read(0x51daf4u);
            store(0x10fb65u,g[eax]+0x300u,0u,1);
            break;
        case 0x14e130u:
            retire_record_slots();
            break;
        case 0x21c130u:
            store(0x21c130u,0x56aff8u,none);
            break;
        default:
            return false;
        }
        s.pop();
        return true;
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15

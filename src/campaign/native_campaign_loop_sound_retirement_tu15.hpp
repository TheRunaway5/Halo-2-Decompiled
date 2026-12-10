#pragma once

#include "audio/native_tu15_linked_loop_owner.hpp"
#include "gameplay/weapons/native_tu15_effect_slot_scan.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include <bit>

namespace halo2::native_campaign_map_retirement_tu15 {

// 18B730 retires the active looping-sound pool. 18B7C0 walks the live
// datums and checks ownership before clearing each loop's linked flag.
template<class State> class LoopSoundRetirement {
    using Word=std::uint32_t;
    static constexpr Word pool=0x4f9b5cu, none=0xffffffffu;
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void store(Word pc,Word address,unsigned width,Word value) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void push(Word pc,Word value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    }
    static bool before(Word index,Word limit) {
        return std::bit_cast<std::int32_t>(index)<std::bit_cast<std::int32_t>(limit);
    }
    void scan_first() {
        auto eflags=s.other_flags|flags.bits();
        native_effect_slot_scan_detail::run(s.memory,g,eflags,s.observe);
        s.other_flags=eflags&~0x8d5u;
        flags.load(eflags);
    }
    void first_slot() {
        g[2]=flags.logic(0,4);
        g[1]=g[5];
        push(0x18b7ccu,0x18b7d1u);
        scan_first();
        g[1]=flags.logic(none,4);
        flags.minus(g[0],none,4);
        if(g[0]!=none) {
            g[1]=read(g[5]+0x24u);
            g[2]=read(g[5]+0x44u);
            g[1]=flags.product(g[1],g[0]);
            g[1]=flags.logic(flags.shift(read(g[1]+g[2],2),16,4)|g[0],4);
        }
        flags.minus(g[1],none,4);
        g[3]=g[1];
    }
    void find_owner() {
        native_tu15_sound::find_linked_loop_owner(s.memory,g,[&](auto site,auto address,auto value) {
            store(site,address,4,value);
        },[&] {
            flags.logic(0,4);
            scan_first();
        });
    }
    void check_owner() {
        g[1]=read(g[5]+0x44u);
        g[6]=flags.logic(g[3]&0xffffu,4);
        g[0]=g[6]*3u;
        g[2]=read(g[1]+g[0]*8u+0xcu);
        g[7]=g[1]+g[0]*8u;
        push(0x18b815u,g[2]);
        push(0x18b816u,0x18b81bu);
        find_owner();
        flags.minus(g[0],g[3],4);
        if(g[0]!=g[3])return;
        g[7]=read(g[7]+0xcu);
        push(0x18b822u,g[7]);
        push(0x18b823u,0x18b828u);
        find_owner();
        flags.minus(g[0],none,4);
        if(g[0]==none)return;
        g[1]=read(g[5]+0x44u);
        g[0]=flags.logic(g[0]&0xffffu,4)*24u+g[1];
        flags.minus(read(g[0]+0xcu),g[7],4);
        if(flags.zf)store(0x18b840u,g[0]+4u,1,flags.logic(read(g[0]+4u,1)&0xdfu,1));
    }
    void scan_after_current_slot() {
        flags.logic(g[0],4);
        if(flags.sf)return;
        g[7]=read(g[5]+0x38u);
        flags.minus(g[0],g[7],4);
        if(!before(g[0],g[7]))return;
        g[2]=read(g[5]+0x48u);
        do {
            g[1]=flags.logic(g[0]&31u,4);
            g[3]=flags.shift(1u,g[1],4);
            g[1]=flags.right(g[0],5u,4,true);
            if(flags.logic(read(g[2]+g[1]*4u)&g[3],4)) {
                g[6]=g[0];
                return;
            }
            g[0]=flags.increment(g[0],4,false);
            flags.minus(g[0],g[7],4);
        } while(before(g[0],g[7]));
    }
    void next_slot() {
        flags.minus(g[3],none,4);
        g[0]=g[3]==none?flags.logic(0,4):g[6]+1u;
        g[6]=flags.logic(none,4);
        scan_after_current_slot();
        g[0]=flags.logic(none,4);
        flags.minus(g[6],none,4);
        if(g[6]!=none) {
            g[2]=read(g[5]+0x24u);
            g[0]=read(g[5]+0x44u);
            g[2]=flags.product(g[2],g[6]);
            g[0]=flags.logic(flags.shift(read(g[0]+g[2],2),16,4)|g[6],4);
        }
        flags.minus(g[0],none,4);
        g[3]=g[0];
    }
    void unlink_loop_sounds() {
        push(0x18b7c0u,g[3]);
        push(0x18b7c1u,g[5]);
        g[5]=read(pool);
        first_slot();
        if(g[3]!=none) {
            push(0x18b7f6u,g[6]);
            push(0x18b7f7u,g[7]);
            do {
                check_owner();
                next_slot();
            } while(g[3]!=none);
            g[7]=s.pop();
            g[6]=s.pop();
        }
        g[5]=s.pop();
        g[3]=s.pop();
        s.pop();
        g[4]+=4u;
    }

public:
    explicit LoopSoundRetirement(State &state):s(state),g(s.gp),flags(s.flags) {}
    void run() {
        push(0x18b730u,g[6]);
        g[6]=read(pool);
        if(flags.logic(g[6],4)) {
            const auto active=read(g[6]+0x29u,1);
            g[0]=(g[0]&0xffffff00u)|active;
            if(flags.logic(active,1)) {
                push(0x18b742u,0);
                push(0x18b744u,0x18b749u);
                unlink_loop_sounds();
                g[0]=read(0x4f9b58u);
                store(0x18b74eu,g[6]+0x29u,1,0);
                store(0x18b752u,g[0]+0x20u,4,0);
                store(0x18b759u,g[0]+0x24u,4,0);
            }
        }
        g[6]=s.pop();
        s.pop();
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15

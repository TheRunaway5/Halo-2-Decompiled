#pragma once

#include "gameplay/weapons/native_tu15_effect_slot_scan.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "physics/runtime/native_tu15_datum_delete_abi.hpp"
#include <bit>

namespace halo2::native_campaign_map_retirement_tu15 {

// 212AA0 shuts down the script backing for the retiring map. The record
// drains call the same bitmap iterator and datum deletion used elsewhere.
template<class State> class ScriptRetirement {
    using Word=std::uint32_t;
    static constexpr Word none=0xffffffffu;
    static constexpr Word thread_pool=0x505e5cu, syntax_pool=0x505e6cu;
    static constexpr Word runtime_pool=0x505e58u, scripts_active=0x505e60u;
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    static std::int32_t signed_word(Word value) {return std::bit_cast<std::int32_t>(value);}
    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void store(Word pc,Word address,unsigned width,Word value) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void push(Word pc,Word value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    }
    Word datum(Word rows,Word offset,Word index) {
        const auto salt=read(rows+offset,2);
        return flags.logic(flags.shift(salt,16,4)|index,4);
    }
    void scan(Word pc) {
        push(pc,pc+5u);
        auto eflags=s.other_flags|flags.bits();
        native_effect_slot_scan_detail::run(s.memory,g,eflags,s.observe);
        s.other_flags=eflags&~0x8d5u;
        flags.load(eflags);
    }
    void erase(Word pc,Word handle,Word pool) {
        g[0]=handle;
        g[2]=pool;
        push(pc,pc+5u);
        native_datum_delete_detail::run_source_abi(s);
    }

    // 212B20 first retires map-owned threads, then transient syntax records.
    void retire_threads_and_syntax() {
        const auto active=read(scripts_active,1);
        g[0]=(g[0]&0xffffff00u)|active;
        flags.logic(active,1);
        push(0x212b27u,g[3]);
        push(0x212b28u,g[5]);
        push(0x212b29u,g[6]);
        push(0x212b2au,g[7]);
        if(active) {
            g[6]=read(thread_pool);
            g[2]=flags.logic(0,4);
            g[1]=g[6];
            scan(0x212b3bu);
            g[5]=flags.logic(none,4);
            flags.minus(g[0],none,4);
            if(g[0]!=none) {
                g[1]=read(g[6]+0x24u);
                g[2]=read(g[6]+0x44u);
                g[1]=flags.product(g[1],g[0]);
                g[5]=datum(g[2],g[1],g[0]);
            }
            flags.minus(g[5],none,4);
            if(g[5]!=none) {
                g[3]=(g[3]&0xffffff00u)|2u;
                do {
                    g[1]=read(g[6]+0x44u);
                    g[7]=flags.logic(g[5]&0xffffu,4);
                    g[0]=flags.product(g[7],0x418u);
                    const auto type=read(g[0]+g[1]+2u,1);
                    flags.minus(type,g[3]&0xffu,1);
                    if(type==2u)erase(0x212b7eu,g[5],g[6]);
                    flags.minus(g[5],none,4);
                    g[2]=g[5]==none?flags.logic(0,4):g[7]+1u;
                    g[1]=g[6];
                    scan(0x212b91u);
                    g[1]=flags.logic(none,4);
                    flags.minus(g[0],none,4);
                    if(g[0]!=none) {
                        g[2]=read(g[6]+0x24u);
                        g[1]=read(g[6]+0x44u);
                        g[2]=flags.product(g[2],g[0]);
                        g[1]=datum(g[1],g[2],g[0]);
                    }
                    flags.minus(g[1],none,4);
                    g[5]=g[1];
                } while(g[5]!=none);
            }
        }

        g[5]=read(syntax_pool);
        g[2]=flags.logic(0,4);
        g[1]=g[5];
        scan(0x212bc1u);
        g[7]=flags.logic(none,4);
        flags.minus(g[0],none,4);
        if(g[0]!=none) {
            g[2]=read(g[5]+0x24u);
            g[1]=read(g[5]+0x44u);
            g[2]=flags.product(g[2],g[0]);
            g[7]=datum(g[1],g[2],g[0]);
        }
        flags.minus(g[7],none,4);
        while(g[7]!=none) {
            g[0]=read(g[5]+0x44u);
            g[6]=flags.logic(g[7]&0xffffu,4);
            g[2]=g[6]*5u;
            if(!flags.logic(read(g[0]+g[2]*4u+6u,1)&8u,1))erase(0x212bfeu,g[7],g[5]);
            flags.minus(g[7],none,4);
            g[0]=g[7]==none?flags.logic(0,4):g[6]+1u;
            g[6]=flags.logic(none,4);
            if(const auto index=next_syntax_slot();index!=none)g[6]=index;
            g[0]=flags.logic(none,4);
            flags.minus(g[6],none,4);
            if(g[6]!=none) {
                g[2]=read(g[5]+0x24u);
                g[0]=read(g[5]+0x44u);
                g[2]=flags.product(g[2],g[6]);
                g[0]=datum(g[0],g[2],g[6]);
            }
            flags.minus(g[0],none,4);
            g[7]=g[0];
        }
        pop_drain_frame();
    }

    Word next_syntax_slot() {
        flags.logic(g[0],4);
        if(flags.sf)return none;
        g[7]=read(g[5]+0x38u);
        flags.minus(g[0],g[7],4);
        if(signed_word(g[0])>=signed_word(g[7]))return none;
        g[2]=read(g[5]+0x48u);
        do {
            g[1]=flags.logic(g[0]&31u,4);
            g[3]=flags.shift(1u,g[1],4);
            g[1]=flags.right(g[0],5u,4,true);
            if(flags.logic(read(g[2]+g[1]*4u)&g[3],4))return g[0];
            g[0]=flags.increment(g[0],4,false);
            flags.minus(g[0],g[7],4);
        } while(signed_word(g[0])<signed_word(g[7]));
        return none;
    }

    // 211550 retains indices below the original 0x41D cutoff.
    void retire_runtime_records() {
        g[0]=read(thread_pool);
        g[2]=read(runtime_pool);
        push(0x21155bu,g[3]);
        push(0x21155cu,g[5]);
        push(0x21155du,g[6]);
        g[3]=flags.logic(0,4);
        push(0x211560u,g[7]);
        store(0x211561u,g[0]+0x29u,1,0);
        g[6]=flags.logic(none,4);
        for(;;) {
            g[6]=flags.increment(g[6],4,false);
            flags.minus(g[6],g[3],4);
            if(flags.sf!=flags.of)break;
            g[7]=read(g[2]+0x38u);
            flags.minus(g[6],g[7],4);
            if(flags.sf==flags.of)break;
            g[0]=read(g[2]+0x48u);
            do {
                g[1]=flags.logic(g[6]&31u,4);
                g[5]=flags.shift(1u,g[1],4);
                g[1]=flags.right(g[6],5u,4,true);
                if(flags.logic(read(g[0]+g[1]*4u)&g[5],4))break;
                g[6]=flags.increment(g[6],4,false);
                flags.minus(g[6],g[7],4);
            } while(signed_word(g[6])<signed_word(g[7]));
            if(signed_word(g[6])>=signed_word(g[7]))break;
            flags.minus(g[6],none,4);
            if(g[6]==none)break;
            g[0]=read(g[2]+0x24u);
            g[5]=read(g[2]+0x44u);
            g[0]=flags.plus(flags.product(g[0],g[6]),g[5],4);
            g[0]=flags.logic(flags.shift(read(g[0],2),16,4)|g[6],4);
            g[1]=flags.logic(g[0]&0xffffu,4);
            flags.minus(g[1],0x41du,4);
            if(g[1]>=0x41du)erase(0x2115c4u,g[0],g[2]);
        }
        g[7]=s.pop();
        g[6]=s.pop();
        g[5]=s.pop();
        store(0x211594u,scripts_active,1,0);
        g[3]=s.pop();
        s.pop();
    }

    void pop_drain_frame() {
        g[7]=s.pop();
        g[6]=s.pop();
        g[5]=s.pop();
        g[3]=s.pop();
        s.pop();
    }

public:
    explicit ScriptRetirement(State &state):s(state),g(s.gp),flags(s.flags) {}
    void run() {
        push(0x212aa0u,g[3]);
        push(0x212aa1u,0x212aa6u);
        retire_threads_and_syntax();
        g[1]=read(syntax_pool);
        g[0]=flags.logic(0,4);
        g[0]=read(g[1]+0x2au,2);
        g[3]=flags.logic(0,4);
        if(!flags.logic(g[0]&2u,1)) {
            g[0]=flags.logic(g[0]|2u,4);
            store(0x212abbu,g[1]+0x2au,2,g[0]);
            store(0x212abfu,g[1]+0x44u,4,0);
            store(0x212ac2u,g[1]+0x29u,1,0);
        }
        push(0x212ac5u,0x212acau);
        retire_runtime_records();
        g[0]=read(0x5020b0u);
        g[1]=read(0x5020acu);
        store(0x212ad5u,g[0]+0x29u,1,0);
        store(0x212ad8u,g[1]+0x29u,1,0);
        g[3]=s.pop();
        s.pop();
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15

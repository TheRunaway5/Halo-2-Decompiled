#pragma once

#include "campaign/native_campaign_published_resource_retirement_tu15.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "runtime/native_tu15_memory_pool_release.hpp"
#include <array>

namespace halo2::native_campaign_map_retirement_tu15 {

// 14A45D retires the map's three presentation record arrays and the extra
// records associated with the fifth index. The vtables are still read from
// the live records. The release callbacks keep their original call frames.
template<class State,class Retire> class PresentationRetirement {
    using Word=std::uint32_t;
    static constexpr Word none=0xffffffffu;
    State &s;
    Retire &retire;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void store(Word pc,Word address,Word value,unsigned width=4) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void clear(Word pc,Word address) {store(pc,address,flags.logic(read(address)&0u,4));}
    void push(Word pc,Word value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    }
    void external(Word pc,Word return_pc,Word target) {
        push(pc,return_pc);
        retire(s,target,pc);
    }
    void release_extended(Word pc,Word return_pc,Word target) {
        push(pc,return_pc);
        if(target!=0x23bbcfu || !ExtendedResourceRetirement(s,retire).run())retire(s,target,pc);
    }
    Word string_stride() const {return s.other_flags&0x400u?0xfffffffcu:4u;}
    void zero_words(Word pc,Word address) {
        g[7]=address;
        const auto stride=string_stride();
        while(g[1]) {
            store(pc,g[7],g[0]);
            g[7]+=stride;
            --g[1];
        }
    }

    // 23B866 releases each published resource and clears the trailing state.
    void retire_resources() {
        push(0x23b866u,g[6]);
        push(0x23b867u,g[7]);
        g[7]=g[1];
        constexpr std::array<std::array<Word,3>,3> resources{{
            {8u,0x23b871u,0x23b876u},{0xcu,0x23b881u,0x23b886u},{0x30u,0x23b891u,0x23b896u}}};
        for(const auto &[offset,release,reset]:resources) {
            g[6]=read(g[7]+offset);
            if(!flags.logic(g[6],4))continue;
            push(release,release+5u);
            if(!PublishedResourceRetirement(s,retire).run())retire(s,0x14ac85u,release);
            clear(reset,g[7]+offset);
        }
        clear(0x23b89au,g[7]+0x34u);
        g[7]=s.pop();
        g[6]=s.pop();
        s.pop();
    }

    void retire_primary() {
        push(0x23b698u,g[6]);
        push(0x23b699u,g[7]);
        g[6]=g[1];
        push(0x23b69cu,0x23b6a1u);
        retire_resources();
        push(0x23b6a1u,10u);
        g[1]=s.pop();
        g[0]=flags.logic(0,4);
        zero_words(0x23b6a9u,g[6]+0x38u);
        store(0x23b6abu,g[6]+0x64u,flags.logic(read(g[6]+0x64u)|none,4));
        g[7]=s.pop();
        g[6]=s.pop();
        s.pop();
    }

    // 23C00B removes and copies the old head before handing its block to
    // the original allocator entry. The caller rechecks the published head.
    void retire_pending_record() {
        g[0]=read(g[2]+0x38u);
        push(0x23c00eu,g[6]);
        push(0x23c00fu,g[7]);
        g[7]=read(g[4]+0xcu);
        push(0x23c014u,8u);
        g[1]=s.pop();
        g[6]=g[0]+4u;
        const auto stride=string_stride();
        while(g[1]) {
            store(0x23c01au,g[7],read(g[6]));
            g[6]+=stride;
            g[7]+=stride;
            --g[1];
        }
        g[1]=read(g[0]);
        push(0x23c01eu,g[0]);
        store(0x23c01fu,g[2]+0x38u,g[1]);
        push(0x23c022u,0x23c027u);
        native_tu15_memory_pool_release::release_presentation_block(s);
        g[7]=s.pop();
        g[6]=s.pop();
        s.pop();
        g[4]+=4u;
    }

    void retire_pending_records() {
        g[4]=flags.minus(g[4],0x20u,4);
        for(;;) {
            const auto head=read(g[6]+0x38u);
            flags.minus(head,0,4);
            if(!head)break;
            g[0]=g[4];
            push(0x23c034u,g[0]);
            g[2]=g[6];
            push(0x23c037u,0x23c03cu);
            retire_pending_record();
        }
        g[4]=flags.plus(g[4],0x20u,4);
        s.pop();
    }

    void retire_queued_resources() {
        push(0x23be74u,g[6]);
        g[6]=g[1];
        const auto retained=read(g[6]+0x3du,1);
        flags.minus(retained,0,1);
        if(!retained) {
            push(0x23be7du,0x23be82u);
            retire_pending_records();
        }
        g[1]=g[6];
        push(0x23be84u,0x23be89u);
        retire_resources();
        store(0x23be89u,g[6]+0x3du,0,1);
        g[6]=s.pop();
        s.pop();
    }

    void retire_extended_resources() {
        push(0x23c1e6u,g[6]);
        g[6]=g[1];
        push(0x23c1e9u,0x23c1eeu);
        g[0]=read(g[6]+0x38u);
        if(flags.logic(g[0],4)) {
            g[2]=read(g[6]);
            push(0x23c2f4u,g[0]);
            g[1]=g[6];
            release_extended(0x23c2f7u,0x23c2fau,read(g[2]+0x20u));
            clear(0x23c2fau,g[6]+0x38u);
        }
        s.pop();
        push(0x23c1eeu,0x23c1f3u);
        g[0]=read(g[6]+0x3cu);
        if(flags.logic(g[0],4)) {
            g[2]=read(g[6]);
            push(0x23c397u,g[7]);
            push(0x23c398u,g[0]);
            g[1]=g[6];
            release_extended(0x23c39bu,0x23c39eu,read(g[2]+0x20u));
            push(0x23c39eu,0x60u);
            g[0]=flags.logic(0,4);
            g[1]=s.pop();
            zero_words(0x23c3a6u,g[6]+0x40u);
            clear(0x23c3a8u,g[6]+0x3cu);
            clear(0x23c3abu,g[6]+0x1c0u);
            g[7]=s.pop();
        }
        s.pop();
        g[1]=g[6];
        g[6]=s.pop();
        retire_resources();
    }

    void retire_indexed_record(Word address,Word pc,Word return_pc) {
        g[1]=address;
        g[0]=read(address);
        const auto method=read(g[0]+0xcu);
        push(pc,return_pc);
        if(method==0x23b866u)retire_resources();
        else if(method==0x23be74u)retire_queued_resources();
        else retire(s,method,pc);
    }

public:
    PresentationRetirement(State &state,Retire &callback):s(state),retire(callback),g(s.gp),flags(s.flags) {}
    void run() {
        push(0x14a45du,g[3]);
        push(0x14a45eu,g[6]);
        push(0x14a45fu,g[7]);
        g[1]=0x55c454u;
        push(0x14a465u,0x14a46au);
        retire_primary();
        g[3]=flags.logic(0,4);
        store(0x14a46cu,0x55c438u,0xffu,1);
        g[7]=flags.logic(0,4);
        do {
            g[0]=flags.shift(g[7],6,4);
            retire_indexed_record(0x55c4bcu+g[0],0x14a482u,0x14a485u);
            g[6]=flags.product(g[7],0x38u);
            retire_indexed_record(0x55c5fcu+g[6],0x14a492u,0x14a495u);
            retire_indexed_record(0x55c714u+g[6],0x14a49du,0x14a4a0u);
            flags.minus(g[7],4u,4);
            if(g[7]==4u) {
                g[1]=0x55c82cu;
                push(0x14a4aau,0x14a4afu);
                retire_resources();
                g[1]=0x55c870u;
                push(0x14a4b4u,0x14a4b9u);
                retire_extended_resources();
                g[1]=0x55ca38u;
                push(0x14a4beu,0x14a4c3u);
                retire_resources();
            }
            g[7]=flags.increment(g[7],4,false);
            flags.minus(g[7],5u,4);
        } while(flags.sf!=flags.of);
        store(0x14a4c9u,0x55d32cu,flags.logic(read(0x55d32cu)|none,4));
        store(0x14a4d0u,0x55d464u,flags.logic(read(0x55d464u)|none,4));
        store(0x14a4d7u,0x55d680u,flags.logic(read(0x55d680u)|none,4));
        g[7]=s.pop();
        g[6]=s.pop();
        store(0x14a4e0u,0x55c42cu,g[3]&255u,1);
        store(0x14a4e6u,0x55d670u,g[3]);
        store(0x14a4ecu,0x55d674u,g[3]);
        store(0x14a4f2u,0x55d67cu,g[3]);
        store(0x14a4f8u,0x55d678u,g[3]);
        g[3]=s.pop();
        s.pop();
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15

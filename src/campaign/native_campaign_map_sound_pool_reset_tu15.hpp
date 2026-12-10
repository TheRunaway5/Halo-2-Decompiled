#pragma once

#include "physics/runtime/native_tu15_live_support_leaves.hpp"
#include "physics/runtime/native_tu15_datum_delete_abi.hpp"

namespace halo2::native_campaign_map_retirement_tu15 {

// 220AD0 and 220550 allocate the actual 128 looping rows and 64 controller
// rows. The map dispatcher only owns those initialized audio arrays.
inline bool matches_map_sound_pool(const SourcePhysicsContactMemory &memory,std::uint32_t pool,bool looping) {
    using physics_step_detail::r;
    return r(memory,pool+0x20u,4)==(looping?128u:64u) && r(memory,pool+0x24u,4)==(looping?0xd4u:0x1cu);
}

// The source audio shutdown passes the selected array in ESI. Its reset
// and embedded strncpy both use the shared native data-array ABI owners.
template<class State> void reset_map_sound_pool(State &s) {
    using Word=std::uint32_t;
    struct Io {
        State &state;
        void at(Word site) {state.instruction_literal(site);}
        Word rd(Word site,Word address,unsigned width) {
            at(site);
            return physics_step_detail::r(state.memory,address,width);
        }
        void st(Word site,Word address,unsigned width,std::uint64_t value) {
            at(site);
            physics_step_detail::w(state.memory,state.observe,site,address,width,value);
        }
    } io{s};
    native_tu15_leaves::Machine<decltype(s.flags)> machine{s.gp,{},s.flags};
    machine.other_flags=s.other_flags;
    native_tu15_leaves::kernel_16e600(io,machine);
    s.gp=machine.gp;s.flags=machine.flags;
}

template<class State> class SourceLoopPoolRetirement {
    using Word=std::uint32_t;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    static constexpr Word none=0xffffffffu;
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void push(Word site,Word value) {s.instruction_literal(site);s.push(site,value);}
    void store(Word site,Word address,Word value,unsigned width) {
        s.instruction_literal(site);
        physics_step_detail::w(s.memory,s.observe,site,address,width,value);
    }

    // 221A80 drops the controller's seven-bit reference count while keeping
    // its upper flag. It then releases the controller if its last link left.
    void retire_loop() {
        g[eax]=flags.product(flags.logic(g[edi]&0xffffu,4),0xd4u);
        push(0x221a8du,g[ebp]);g[ebp]=read(0x50ebe8u);g[ecx]=read(g[ebp]+0x44u);
        push(0x221a97u,g[esi]);g[esi]=read(g[eax]+g[ecx]+0x54u);
        if(flags.minus(g[esi],none,4)) {
            g[edx]=read(0x52d668u);g[ecx]=flags.product(flags.logic(g[esi]&0xffffu,4),0x1cu);
            push(0x221ab2u,g[ebx]);g[ebx]=read(g[edx]+0x44u);
            const auto old=read(g[ecx]+g[ebx]+2u,1);
            g[eax]=(g[eax]&0xffffff00u)|old;g[ecx]=flags.plus(g[ecx],g[ebx],4);
            const auto updated=(old&0x80u)|((old-1u)&0x7fu);
            g[ebx]=(g[ebx]&0xffffff00u)|flags.logic(updated,1);
            store(0x221ac7u,g[ecx]+2u,updated,1);
            flags.logic(updated&0x7fu,1);g[ebx]=s.pop();
            if(flags.zf) {
                g[eax]=g[esi];push(0x221ad2u,0x221ad7u);
                native_datum_delete_detail::run_source_abi(s);
            }
        }
        g[esi]=s.pop();g[edx]=g[ebp];g[eax]=g[edi];g[ebp]=s.pop();
        native_datum_delete_detail::run_source_abi(s);
    }

    bool next_loop() {
        g[eax]=g[esi]+1u;flags.logic(g[eax],4);
        if(flags.sf)return false;
        g[esi]=read(g[ebx]+0x38u);flags.minus(g[eax],g[esi],4);
        if(flags.sf==flags.of)return false;
        g[edx]=read(g[ebx]+0x48u);
        do {
            g[ecx]=flags.logic(g[eax]&31u,4);g[edi]=flags.shift(1u,g[ecx],4);
            g[ecx]=flags.right(g[eax],5u,4,true);
            if(flags.logic(read(g[edx]+g[ecx]*4u)&g[edi],4))return true;
            g[eax]=flags.increment(g[eax],4,false);flags.minus(g[eax],g[esi],4);
        } while(flags.sf!=flags.of);
        return false;
    }

public:
    explicit SourceLoopPoolRetirement(State &state):s(state),g(s.gp),flags(s.flags) {}
    // 220BF0 walks the actual bitmap and rereads its extent after each free.
    void run() {
        push(0x220bf0u,g[ebx]);g[ebx]=read(0x50ebe8u);
        if(flags.logic(g[ebx],4)) {
            push(0x220bfbu,g[esi]);g[esi]=flags.logic(none,4);push(0x220bffu,g[edi]);
            while(next_loop()) {
                flags.minus(g[eax],none,4);
                g[ecx]=read(g[ebx]+0x24u);g[esi]=read(g[ebx]+0x44u);
                g[ecx]=flags.product(g[ecx],g[eax]);
                const auto salt=std::bit_cast<std::int16_t>(std::uint16_t(read(g[ecx]+g[esi],2)));
                g[ecx]=flags.plus(g[ecx],g[esi],4);
                g[edi]=flags.logic(flags.shift(Word(std::int32_t(salt)),16u,4)|g[eax],4);g[esi]=g[eax];
                push(0x220c4bu,0x220c50u);retire_loop();
            }
            g[edi]=s.pop();g[esi]=s.pop();
        }
        g[ebx]=s.pop();s.pop();
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15

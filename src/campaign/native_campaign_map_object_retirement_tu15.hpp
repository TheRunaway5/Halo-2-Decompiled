#pragma once

#include "physics/runtime/native_tu15_datum_delete_abi.hpp"
#include "gameplay/weapons/native_tu15_effect_slot_scan.hpp"
#include <vector>

namespace halo2::native_campaign_map_retirement_tu15 {

template<class State> class MapObjectRetirement {
    using Word=std::uint32_t;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    static constexpr Word none=0xffffffffu,objects=0x4ecbd0u,types=0x4ecc00u;
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {return physics_step_detail::r(s.memory,address,width);}
    void store(Word pc,Word address,Word value,unsigned width=4) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void push(Word pc,Word value) {s.instruction_literal(pc);s.push(pc,value);}
    void ret(unsigned args=0) {s.pop();g[esp]+=args;}

    bool admitted() {
        constexpr Word callbacks[]{0x118450u,0x119150u,0xc5ad0u};
        for(unsigned i=0;i<3u;++i) {
            const auto owner=read(0x473a08u+i*0x38u);
            if(owner && owner!=callbacks[i])return false;
        }
        std::vector<Word> seen;
        for(auto type=read(types);type;type=read(type+0xc4u)) {
            if(std::ranges::find(seen,type)!=seen.end())return false;
            seen.push_back(type);
            const auto owner=read(type+0x1cu);
            if(owner && owner!=0x31d400u && owner!=0x10b5b0u)return false;
        }
        return true;
    }

    void invalidate_pool(Word address,Word site) {
        g[eax]=read(address);store(site,g[eax]+0x29u,0u,1);
    }

    // The pinned D6E10 table retires the three collision-related pools.
    void retire_collision_pools() {
        push(0xd6e10u,g[esi]);push(0xd6e11u,g[edi]);
        g[esi]=0x473a08u;g[edi]=3u;
        constexpr Word globals[]{0x4ecc04u,0x4ecc08u,0x4ecbecu};
        constexpr Word sites[]{0x118455u,0x119155u,0xc5ad5u};
        for(unsigned slot=0;slot<3u;++slot) {
            g[eax]=read(g[esi]);
            if(flags.logic(g[eax],4)) {
                push(0xd6e26u,0xd6e28u);invalidate_pool(globals[slot],sites[slot]);ret();
            }
            g[esi]=flags.plus(g[esi],0x38u,4);g[edi]=flags.increment(g[edi],4,true);
        }
        g[eax]=read(0x4ecbf0u);g[edi]=s.pop();
        store(0xd6e34u,g[eax]+0x29u,0u,1);g[esi]=s.pop();ret();
    }

    void retire_types() {
        g[esi]=read(types);g[ebx]=flags.logic(0,4);
        while(flags.minus(g[esi],g[ebx],4)) {
            g[eax]=read(g[esi]+0x1cu);
            if(flags.minus(g[eax],g[ebx],4)) {
                push(0xb8afau,0xb8afcu);
                if(g[eax]==0x10b5b0u)invalidate_pool(0x4ecbf8u,0x10b5b5u);
                ret();
            }
            g[esi]=read(g[esi]+0xc4u);
        }
    }

    void retire_active_pool(Word address,Word site) {
        g[eax]=read(address);
        if(flags.minus(read(g[eax]+0x29u,1),g[ebx]&0xffu,1))store(site,g[eax]+0x29u,0u,1);
    }

    void next_slot(Word call,Word follow) {
        push(call,follow);
        auto eflags=s.other_flags|flags.bits();
        native_effect_slot_scan_detail::run(s.memory,g,eflags,s.observe);
        s.other_flags=eflags&~0x8d5u;flags.load(eflags);
    }

    void make_object_datum(Register output) {
        g[ecx]=read(g[edi]+0x24u);g[edx]=read(g[edi]+0x44u);
        g[ecx]=flags.product(g[ecx],g[eax]);
        const auto salt=std::bit_cast<std::int16_t>(std::uint16_t(read(g[ecx]+g[edx],2)));
        g[output]=flags.logic(flags.shift(Word(std::int32_t(salt)),16u,4)|g[eax],4);
    }

    // BE330 unlinks the physical object allocation, then releases its datum.
    void retire_object() {
        push(0xbe330u,g[ebp]);g[ebp]=read(g[esp]+8u);
        g[ecx]=flags.logic(g[ebp]&0xffffu,4);g[eax]=g[ecx]*3u;
        g[ecx]=read(objects);g[edx]=read(g[ecx]+0x44u);
        g[ecx]=read(g[edx]+g[eax]*4u+8u);push(0xbe34du,g[esi]);
        g[esi]=g[edx]+g[eax]*4u;g[eax]=flags.logic(0,4);
        flags.minus(g[ecx],g[eax],4);store(0xbe355u,g[esi]+2u,0u,1);
        if(!flags.zf) {
            g[edx]=read(g[ecx]-0x10u);push(0xbe35du,g[ebx]);g[ebx]=read(0x4eabbcu);
            push(0xbe364u,g[edi]);
            const auto free_bytes=g[ebx]+0x30u;
            store(0xbe365u,free_bytes,flags.plus(read(free_bytes),g[edx],4));
            g[edi]=read(g[ecx]-4u);flags.minus(g[edi],g[eax],4);g[edx]=read(g[ecx]-8u);
            if(flags.zf)store(0xbe377u,g[ebx]+0x34u,g[edx]);
            else store(0xbe372u,g[edi]+8u,g[edx]);
            g[edi]=read(g[ecx]-8u);
            if(flags.minus(g[edi],g[eax],4)) {
                g[ecx]=read(g[ecx]-4u);store(0xbe384u,g[edi]+0xcu,g[ecx]);
            } else {
                g[edx]=read(g[ecx]-4u);store(0xbe38cu,g[ebx]+0x38u,g[edx]);
            }
            g[edi]=s.pop();store(0xbe390u,g[esi]+8u,g[eax]);g[ebx]=s.pop();
        }
        g[edx]=read(objects);g[eax]=g[ebp];push(0xbe39cu,0xbe3a1u);
        native_datum_delete_detail::run_source_abi(s);
        g[esi]=s.pop();g[ebp]=s.pop();ret(4);
    }

    void retire_live_objects() {
        g[edx]=flags.logic(0,4);g[ecx]=g[edi];next_slot(0xb8b38u,0xb8b3du);
        g[esi]=flags.logic(none,4);
        if(flags.minus(g[eax],none,4))make_object_datum(esi);
        while(flags.minus(g[esi],none,4)) {
            push(0xb8b60u,g[esi]);push(0xb8b61u,0xb8b66u);retire_object();
            if(flags.minus(g[esi],none,4)) {
                g[esi]=flags.logic(g[esi]&0xffffu,4);g[esi]=flags.increment(g[esi],4,false);g[edx]=g[esi];
            } else g[edx]=flags.logic(0,4);
            g[ecx]=g[edi];next_slot(0xb8b7au,0xb8b7fu);
            g[ecx]=flags.logic(none,4);
            if(flags.minus(g[eax],none,4))make_object_datum(ecx);
            g[esi]=g[ecx];
        }
        store(0xb8ba0u,g[edi]+0x29u,0u,1);
    }

public:
    explicit MapObjectRetirement(State &state):s(state),g(state.gp),flags(state.flags) {}
    bool run() {
        if(!admitted())return false;
        push(0xb8ae0u,g[ebx]);push(0xb8ae1u,g[esi]);push(0xb8ae2u,0xb8ae7u);
        retire_collision_pools();retire_types();
        invalidate_pool(0x4ecbdcu,0xb8b0bu);
        retire_active_pool(0x4ecbe8u,0xb8b18u);retire_active_pool(0x4ecbe4u,0xb8b25u);
        push(0xb8b28u,g[edi]);g[edi]=read(objects);
        if(flags.minus(read(g[edi]+0x29u,1),g[ebx]&0xffu,1))retire_live_objects();
        g[eax]=read(0x4eabb8u);
        const auto physics_active=flags.minus(read(g[eax]+0x29u,1),g[ebx]&0xffu,1);
        g[edi]=s.pop();if(physics_active)store(0xb8baeu,g[eax]+0x29u,0u,1);
        retire_active_pool(0x4eabb4u,0xb8bbbu);retire_active_pool(0x4eabacu,0xb8bc8u);
        retire_active_pool(0x4eaba8u,0xb8bd5u);
        g[esi]=s.pop();g[ebx]=s.pop();ret();
        return true;
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15

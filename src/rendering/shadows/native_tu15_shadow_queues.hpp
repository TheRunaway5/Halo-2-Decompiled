#pragma once
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "rendering/shadows/source_shadow_collection_stats.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_shadow_queues {
using State=physics_world_runtime_detail::WorldState;
using Word=std::uint32_t;

// 168900 classifies the secondary view after 134C00. It has no children or
// floating-point instructions. A traced call keeps the full instruction body.
inline bool admitted(const State& s) {
    static const bool reference=[] {
        const auto* p=std::getenv("HALO2_REFERENCE_SHADOW_QUEUES");return p && *p;
    }();
    if(reference || s.image!=SourcePhysicsContactImage::TitleUpdate15 || s.active_mmx || s.observe ||
       !native_required_owner_policy_detail::preserves_instruction_policy(s.services))return false;
    if(!s.services.instruction)return !s.instruction_cursor && !s.literal_service_sites;
    const auto* cursor=s.live_instruction_cursor();
    return cursor && s.literal_service_sites && State::has_literal_service_sites(*cursor) &&
        !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
}

// Memory may change between consecutive stores. Keep all queue/header reloads,
// including the signed counts, and publish the caller's register state at
// every fallible access. The retained ABI also exposes partial failure state.
class Classifier {
    static constexpr Word none=~0u,receive=0x1000u,cast=0x2000u;
    State& s;
    Word* cursor;
    Word &value,&index,&data,&owner,&sp,&header,&row,&view;
    void at(Word pc)const {if(cursor)*cursor=pc;}
    Word load(Word pc,Word address,unsigned size=4)const {
        at(pc);
        return physics_step_detail::r(s.memory,address,size);
    }
    void store(Word pc,Word address,Word bits,unsigned size=4)const {
        at(pc);
        const auto bytes=std::bit_cast<std::array<std::byte,4>>(bits);
        if(!s.memory.try_callback_free_write(address,std::span(bytes).first(size)))
            physics_step_detail::w(s.memory,s.observe,pc,address,size,bits);
    }
    void push(Word pc,Word bits) {sp-=4;store(pc,sp,bits);}
    Word pop(Word pc) {at(pc);return s.pop();}
    static Word signed_short(Word bits) {
        return Word(std::bit_cast<std::int16_t>(std::uint16_t(bits)));
    }
    bool more(Word count)const {
        s.flags.minus(count,0,2);
        return std::int32_t(signed_short(count))>0;
    }
    bool has_model() {
        index=load(0x168911,0x4ecbd0);
        data=load(0x168917,index+0x44);
        value=s.flags.logic(owner&65535u,4)*3;
        value=load(0x168924,data+8+value*4);
        index=load(0x168928,value);
        data=load(0x16892a,0x4f0414);
        index=s.flags.shift(s.flags.logic(index&65535u,4),4,4);
        data=load(0x168939,data+8+index);
        const auto model=load(0x16893d,data+0x38);
        s.flags.minus(model,none,4);
        store(0x168941,sp+8,data);
        return model!=none;
    }
    void classify_owner() {
        // A model without a render tag cannot participate in either pass.
        value=load(0x168971,data+0x38);
        owner=load(0x168974,0x4f0414);
        value=s.flags.shift(s.flags.logic(value&65535u,4),4,4);
        value=load(0x168982,owner+8+value);
        const auto render=load(0x168986,value+4);
        s.flags.minus(render,none,4);
        if(render==none)value=s.flags.logic(0,4);
        else {
            value=load(0x16898c,header+8);
            s.set(0,load(0x16898f,value+row*2,2),2,0);
        }
        const auto self_shadow=load(0x168997,sp+28,1);
        s.set(3,self_shadow,1,0);
        if(!s.flags.logic(self_shadow,1))value=s.flags.logic(value&~receive,4);
        owner=load(0x1689a4,header+8);
        store(0x1689a7,owner+row*2,value,2);
    }
    void classify_receiver() {
        // Non-owners never cast here. Retain receiver eligibility only for
        // types selected by the caller or the object's explicit high bit.
        value=load(0x1689ad,view+20);
        index=load(0x1689b0,value+8);
        value=load(0x1689b3,value+12);
        value=load(0x1689b6,value+row*4);
        data=signed_short(load(0x1689b9,index+row*2,2));
        value=s.flags.logic(value&65535u,4);
        index=value*3;
        value=load(0x1689c5,0x4ecbd0);
        value=load(0x1689ca,value+0x44);
        value=load(0x1689cd,value+8+index*4);
        s.set(1,load(0x1689d1,value+0xaa,1),1,0);
        owner=s.flags.shift(1,index&255u,4);
        index=load(0x1689de,sp+32);
        data=s.flags.logic(data&~cast,4);
        if(!s.flags.logic(index&owner,4)) {
            value=load(0x1689ec,value+4)>>31;
            if(!s.flags.logic(value,1))data=s.flags.logic(data&~receive,4);
        }
        index=load(0x1689fc,header+8);
        store(0x1689ff,index+row*2,data,2);
        data=load(0x168a03,sp+16);
        index=load(0x168a07,sp+12);
    }
    void objects() {
        push(0x16895f,row);
        for(;;) {
            value=load(0x168966,header+12);
            row=signed_short(index);
            if(!s.flags.minus(load(0x16896c,value+row*4),owner,4))classify_owner();
            else classify_receiver();
            header=load(0x168a0b,view+20);
            value=signed_short(load(0x168a0e,header+4,2));
            ++index;
            s.flags.minus(index,value,4);
            store(0x168a15,sp+12,index);
            if(std::int32_t(index)>=std::int32_t(value))break;
            owner=load(0x168962,sp+24);
        }
        row=pop(0x168a1f);
    }
    // The two BSP queues use the same flag layout. Clear only the caster
    // bit, using the original high-byte stores even on already-clear rows.
    template<bool Instances>void receivers() {
        constexpr Word offset=Instances?24:12;
        constexpr Word pc=Instances?0x168a60:0x168a30;
        auto& stream=Instances?data:index;
        auto& count=Instances?index:data;
        do {
            stream=load(pc,view+offset);
            stream=load(pc+3,stream+8);
            count=signed_short(value);
            const auto flags=stream+count*2+1;
            store(pc+9,flags,s.flags.logic(load(pc+9,flags,1)&~(cast>>8),1),1);
            index=flags-1;
            count=load(pc+17,view+offset);
            stream=signed_short(load(pc+20,count+4,2));
            ++value;
            s.flags.minus(value,stream,4);
        }while(std::int32_t(value)<std::int32_t(stream));
    }
    bool queues() {
        push(0x16894b,header);
        header=load(0x16894c,view+20);
        index=s.flags.logic(0,4);
        const bool have_objects=more(load(0x168951,header+4,2));
        store(0x168955,sp+8,index);
        if(have_objects)objects();
        index=load(0x168a20,view+12);
        value=s.flags.logic(0,4);
        const bool clusters=more(load(0x168a25,index+4,2));
        header=pop(0x168a29);
        if(clusters)receivers<false>();
        data=load(0x168a4d,view+24);
        value=s.flags.logic(0,4);
        if(!more(load(0x168a52,data+4,2)))return false;
        receivers<true>();
        return true;
    }
public:
    explicit Classifier(State& state):s(state),cursor(s.instruction_cursor?s.instruction_cursor->position:nullptr),
        value(s.gp[0]),index(s.gp[1]),data(s.gp[2]),owner(s.gp[3]),sp(s.gp[4]),
        header(s.gp[5]),row(s.gp[6]),view(s.gp[7]){}
    void run() {
        sp=s.flags.minus(sp,8,4);
        push(0x168903,owner);
        owner=load(0x168904,sp+16);
        s.flags.minus(owner,none,4);
        bool instances=false;
        if(owner!=none) {
            if(has_model())instances=queues();
            else {
                value=load(0x168a84,view+12);
                store(0x168a87,value+4,0,2);
            }
        }
        owner=pop(instances?0x168a7d:0x168a8d);
        sp=s.flags.plus(sp,8,4);
        pop(instances?0x168a81:0x168a91);
        sp+=12;
    }
};
inline bool bridge(State& state) {
    const bool native=admitted(state);
    if(auto* stats=detail::shadow_collection_stats())
        (native?stats->native_queues:stats->reference_queues).fetch_add(1,std::memory_order_relaxed);
    if(!native)return false;
    Classifier(state).run();
    return true;
}
}

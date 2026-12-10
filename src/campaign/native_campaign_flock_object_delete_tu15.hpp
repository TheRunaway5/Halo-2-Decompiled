#pragma once

#include "campaign/native_campaign_flock_object_detach_tu15.hpp"
#include "halo2/native_tu15_object_deletion.hpp"
#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_flock_object_delete_tu15 {

// BA570's synchronous call from flock retirement. Its caller retains the
// prepared next group member in ESI and observes the actual RET 4 frame.
template<class State> class FlockObjectDeletion {
    using Word=std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word none=0xffffffffu;
    static constexpr Word object_pool=0x4ecbd0u;
    State &s;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;
    Word datum{},pool{},rows{},header{},body{},definition{},scenario{},schedule{};
    std::optional<native_campaign_flock_object_detach_tu15::Detachment> detachment;

    Word read(Word address,unsigned width=4) {
        return physics_step_detail::r(s.memory,address,width);
    }
    void store(Word pc,Word address,Word value,unsigned width=4) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,width,value);
    }
    void push(Word pc,Word value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    }
    void ret(unsigned cleanup=0) {s.pop();g[esp]+=cleanup;}
    void low_byte(unsigned reg,Word value) {g[reg]=(g[reg]&0xffffff00u)|(value&0xffu);}
    SourcePhysicsContactRecordObserver data_observer() {
        return [&](const SourcePhysicsContactRecordStore &event) {
            s.instruction_literal(event.instruction);
            if(s.observe)s.observe(event);
        };
    }

    // Select complete source branches before touching the BA570 frame.
    bool admitted() {
        if(read(g[esp])!=0x29cc09u)return false;
        datum=read(g[esp]+4u);
        if(datum==none)return false;
        pool=read(object_pool);rows=read(pool+0x44u);
        header=rows+(datum&0xffffu)*12u;body=read(header+8u);
        if(read(body+0x14u)!=none || read(body+0xafu,1)!=0xffu || read(body+0xd4u)!=none ||
           (read(header+3u,1)&31u)==6u)return false;
        const auto header_flags=read(header+2u,1),body_flags=read(body+4u);
        const bool deleting=(header_flags&0x10u) || (body_flags&1u);
        if(header_flags&0x40u) {
            if(body_flags&0x200u)return false;
            if(!deleting) {
                detachment=native_campaign_flock_object_detach_tu15::find_detachment(s.memory,datum);
                if(!detachment)return false;
            }
        }
        definition=read(read(0x4f0414u)+(read(body)&0xffffu)*16u+8u);
        if(read(definition+2u,1)&0x40u)return false;
        if(read(body+0xacu,2)!=0xffffu) {
            scenario=read(0x4ecc20u);
            if(std::bit_cast<std::int32_t>(read(scenario+0x48u))>0)return false;
        }
        if(body_flags&0x4000u) {
            schedule=read(0x4eabc4u);
            if(read(schedule+8u)!=datum)return false;
        }
        return true;
    }

    void ancestor_deletion() {
        push(0xba593u,0xba598u);
        g[eax]=pool;
        push(0xbbd15u,g[esi]);
        g[esi]=rows;low_byte(eax,1u);g[ecx]=header;g[edx]=body;
        const bool deleting=(read(header+2u,1)&0x10u) || (read(body+4u,1)&1u);
        if(!deleting) {
            g[ecx]=none;low_byte(eax,0u);
        }
        g[esi]=s.pop();ret();
        flags.logic(g[eax]&0xffu,1);
        if(deleting)return;

        g[eax]=datum;
        push(0xba59eu,0xba5a3u);
        push(0xbbd56u,g[esi]);
        g[esi]=pool;g[edx]=rows;g[ecx]=(datum&0xffffu)*3u;
        g[eax]=flags.logic((read(header+2u,1)>>6u)&1u,4);
        g[esi]=s.pop();ret();
        flags.logic(g[eax]&0xffu,1);
    }

    void spatial_visibility() {
        push(0xba5b9u,0xba5beu);
        g[ecx]=pool;low_byte(ecx,read(header+2u,1));g[edx]=rows;g[eax]=header;
        g[esp]=flags.minus(g[esp],0x14u,4);
        flags.logic(g[ecx]&0x40u,1);
        push(0xbabc0u,g[ebp]);
        g[ebp]=body;
        if(g[ecx]&0x40u) {
            g[eax]=flags.right(read(body+4u),9u,4,false);
            flags.logic(g[eax]&1u,1);
        }
        g[ebp]=s.pop();g[esp]=flags.plus(g[esp],0x14u,4);ret();
        low_byte(ecx,read(header+3u,1));
        g[eax]=flags.shift(1u,g[ecx]&31u,4);
        flags.logic(g[eax]&0x40u,1);
    }

    void clear_tracking() {
        g[edi]=datum;
        push(0xba5d4u,0xba5d9u);
        g[ecx]=pool;g[edx]=rows;g[eax]=body;
        flags.minus(read(body+0xacu,2),0xffffu,2);
        if(!flags.zf) {
            push(0xc10e1u,g[esi]);
            g[esi]=scenario;
            native_tu15_clear_object_tracking(s.memory,datum,data_observer());
            g[eax]=read(scenario+0x48u);g[ecx]=0;
            flags.logic(g[eax],4);
            g[esi]=s.pop();
        }
        ret();
    }

    void check_dependents() {
        push(0xba608u,datum);push(0xba609u,0xba60eu);
        push(0x10e4b0u,g[ebx]);g[ebx]=pool;
        g[ecx]=rows;push(0x10e4bau,g[edi]);g[edi]=datum;
        g[edx]=body;g[eax]=definition;g[ecx]=read(0x4f0414u);
        low_byte(ecx,read(definition+2u,1)>>6u);
        flags.logic(g[ecx]&1u,1);
        g[edi]=s.pop();g[ebx]=s.pop();ret(4);
    }

    void clear_schedule() {
        push(0xba60eu,none);push(0xba610u,0);g[eax]=datum;
        push(0xba614u,0xba619u);
        push(0xbd980u,g[esi]);g[esi]=datum;g[edx]=rows;
        g[eax]=datum&0xffffff00u;
        push(0xbd999u,g[edi]);g[edi]=header;g[ecx]=body;
        g[eax]=flags.right(read(body+4u),14u,4,false);
        flags.logic(g[eax]&1u,1);
        if(schedule) {
            push(0xbd9fcu,g[ebx]);g[ebx]=schedule;g[eax]=schedule+8u;
            push(0xbda06u,g[ebp]);g[edx]=read(body+0x1cu);
            native_tu15_update_object_delete_schedule(s.memory,datum,false,none,data_observer());
            flags.logic(read(header+2u,1)&1u,1);
            g[ebp]=s.pop();g[ebx]=s.pop();
        }
        g[edi]=s.pop();g[esi]=s.pop();ret(8);
    }

    void release_actor() {
        g[eax]=datum;push(0xba61bu,0xba620u);
        push(0xb1c90u,g[ebx]);g[ebx]=datum;
        push(0xb1c98u,g[esi]);g[esi]=(datum&0xffffu)*12u;
        g[ecx]=rows;g[edx]=body;g[eax]=read(body+0xd4u);
        flags.minus(g[eax],none,4);
        g[esi]=s.pop();g[ebx]=s.pop();ret();
    }

    void clear_references() {
        g[edx]=datum;push(0xba622u,0xba627u);
        g[ecx]=rows;g[eax]=(datum&0xffffu)*3u;
        push(0x10fda8u,g[esi]);g[esi]=body;
        g[eax]=flags.right(read(body+0xc0u,2),9u,4,false);
        flags.logic(g[eax]&1u,1);
        if(g[eax]&1u) {
            const auto reference_state=read(0x51daf4u);
            native_tu15_clear_object_references(s.memory,datum,data_observer());
            g[eax]=reference_state+0x300u;g[ecx]=0;
            flags.logic(read(body+0xc1u,1),1);
        }
        g[esi]=s.pop();ret();
    }

public:
    explicit FlockObjectDeletion(State &state):s(state),g(state.gp),flags(state.flags) {}
    bool run() {
        if(!admitted())return false;
        s.instruction_literal(0xba570u);
        g[ecx]=pool;g[edx]=rows;
        push(0xba579u,g[ebp]);push(0xba57au,g[esi]);
        g[esi]=datum;g[eax]=(datum&0xffffu)*3u;g[ebp]=body;
        push(0xba58du,g[edi]);g[edi]=header;g[ecx]=datum;
        ancestor_deletion();
        if(detachment) {
            push(0xba5a7u,0);push(0xba5a9u,0);push(0xba5abu,0);push(0xba5adu,1);
            push(0xba5afu,datum);push(0xba5b0u,0xba5b5u);
            native_campaign_flock_object_detach_tu15::FlockObjectDetachment(s,*detachment).run();
        }
        store(0xba5b5u,header+2u,flags.logic(read(header+2u,1)|0x10u,1),1);
        spatial_visibility();
        clear_tracking();
        store(0xba5d9u,body+0xabu,0xffu,1);
        store(0xba5e0u,body+0xa8u,0xffffu,2);
        store(0xba5e9u,body+0xa4u,none);
        low_byte(eax,read(body+0xafu,1));flags.minus(g[eax]&0xffu,0xffu,1);
        check_dependents();clear_schedule();release_actor();clear_references();
        g[edi]=s.pop();g[esi]=s.pop();g[ebp]=s.pop();ret(4);
        return true;
    }
};

template<class State> bool delete_flock_object(State &state) {
    return FlockObjectDeletion(state).run();
}

} // namespace halo2::native_campaign_flock_object_delete_tu15

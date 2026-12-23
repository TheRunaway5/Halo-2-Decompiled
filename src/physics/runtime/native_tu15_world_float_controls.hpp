#pragma once
#include "platform/native_mappack11_crt_float_initialize.hpp"
#include <cstdlib>

namespace halo2::native_world_float_controls {
using Word = std::uint32_t;
inline bool reference() {
    static const bool enabled=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_WORLD_FLOAT_CONTROLS");
        return value && *value;
    }();
    return enabled;
}

// The two callers share the 32B26C..32B407 CRT code, but have different
// observation contracts. Vehicle math reports the canonical sites. WORLD
// optionally reports TU1.5 sites. Both push actual selected return addresses.
// These State implementations decrement ESP before calling the store owner.
template<class State> struct Call : native_tu15_crt_float::FormatterCall<State> {
    using Base=native_tu15_crt_float::FormatterCall<State>;
    using Base::state;
    explicit Call(State& s):Base{s} {}
    static constexpr Word address(Word site) {return site+0x3b70u;}
    Word site(Word pc)const {
        if constexpr(requires {state.selected_observation_pcs;})
            if(state.selected_observation_pcs)return address(pc);
        return pc;
    }
    void at(Word pc)const {
        if constexpr(requires {state.selected_observation_pcs;}) {
            // Dynamic providers still see every instruction. Only the
            // executor-certified literal cursor can skip the callback.
            if(!state.immutable_cursor.cursor) {
                if(state.services.instruction)state.services.instruction(site(pc));
                return;
            }
        }
        state.instruction_literal(site(pc));
    }
    void push(Word pc,Word value)const {
        at(pc);
        state.push(site(pc),value);
    }
    Word pop(Word pc)const {
        at(pc);
        return state.pop();
    }
    Word load(Word pc,Word p,unsigned n=4)const {
        at(pc);
        return physics_step_detail::r(state.memory,p,n);
    }
    void write(Word pc,Word p,unsigned n,Word value)const {
        physics_step_detail::w(state.memory,state.observe,site(pc),p,n,value);
    }

    void decode()const {native_mappack11_crt_float::decode_control_word<State,Call>(state);}
    void encode()const {native_mappack11_crt_float::encode_control_word<State,Call>(state);}

    // 32B38C maps the saved exception status to the CRT exception mask.
    void status()const {
        auto& flags=state.flags;
        auto& result=this->result;
        state.set(1,load(0x32781c,this->stack+4,1),1);
        at(0x327820);
        result=flags.logic(0,4);
        const auto field=[&](Word pc,Word bit,Word mask) {
            at(pc);
            flags.logic(this->scratch & bit,1);
            at(pc+3);
            if(flags.zf)return;
            if(mask==0x10) {
                push(pc+5,mask);
                result=pop(pc+7);
            } else {
                at(pc+5);
                result=flags.logic(result | mask,4);
            }
        };
        field(0x327822,1,0x10);
        field(0x32782a,4,8);
        field(0x327832,8,4);
        field(0x32783a,0x10,2);
        field(0x327842,0x20,1);
        field(0x32784a,2,0x80000);
        (void)pop(0x327854);
    }

    template<class Clear> void clear(Clear clear_exceptions)const {
        push(0x327855,this->scratch);
        at(0x327856);
        write(0x327856,this->stack,2,state.fp.word());
        at(0x327859);
        clear_exceptions();
        const auto saved=load(0x32785b,this->stack);
        state.push(site(0x32785b),saved);
        push(0x32785e,address(0x327863));
        status();
        this->scratch=pop(0x327863);
        this->scratch=pop(0x327864);
        (void)pop(0x327865);
    }

    template<class Wait,class Get,class Set> void update(Wait wait,Get get,Set set)const {
        auto& flags=state.flags;
        auto& mode=this->saved_decimal;
        auto& value=this->result;
        auto& base=this->base;
        push(0x327866,base);
        at(0x327867);
        base=this->stack;
        push(0x327869,this->scratch);
        push(0x32786a,mode);
        at(0x32786b);
        wait();
        at(0x32786c);
        write(0x32786c,base-4,2,get());
        mode=load(0x32786f,base-4);
        push(0x327872,address(0x327877));
        decode();
        at(0x327877);
        mode=value;
        value=load(0x327879,base+12);
        at(0x32787c);
        value=~value;
        at(0x32787e);
        mode=flags.logic(mode & value,4);
        value=load(0x327880,base+8);
        value=flags.logic(value & load(0x327883,base+12),4);
        at(0x327886);
        mode=flags.logic(mode | value,4);
        push(0x327888,address(0x32788d));
        encode();
        at(0x32788d);
        write(0x32788d,base+12,4,value);
        at(0x327890);
        set(base+12);
        at(0x327893);
        value=mode;
        mode=pop(0x327895);
        at(0x327896);
        this->stack=base;
        base=state.pop();
        (void)pop(0x327897);
    }
};

inline bool admitted(SourcePhysicsContactImage image) {
    return image==SourcePhysicsContactImage::TitleUpdate15 && !reference();
}
} // namespace halo2::native_world_float_controls

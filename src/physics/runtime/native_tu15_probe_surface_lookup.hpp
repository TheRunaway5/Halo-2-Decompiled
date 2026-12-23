#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"

namespace halo2::native_probe_surface {
using namespace native_tu15_contact;

// TU1.5 1F7E00. The probe needs both models, the node table and the other
// signed body-relative offset. ESI is an output pointer, including when
// the caller places the record over saved words or a live input.
template<class State> void collision_context(State& s) {
    Frame<State,0> frame{s};
    auto& [result,body,collision,model,stack,object,output,tags]=s.gp;
    auto& flags=s.flags;
    body=frame.read(0x1f7e00,0x4ecbd0);
    collision=frame.read(0x1f7e06,body+0x44);
    frame.push(0x1f7e09,object);
    object=frame.read(0x1f7e0a,stack+8);
    frame.at(0x1f7e0e); result=object;
    frame.at(0x1f7e10); result=flags.logic(result&0xffff,4);
    frame.at(0x1f7e15); result*=3;
    body=frame.read(0x1f7e18,collision+4*result+8);
    result=frame.read(0x1f7e1c,body);
    frame.at(0x1f7e1e); result=flags.logic(result&0xffff,4);
    frame.at(0x1f7e23); result=flags.shift(result,4,4);
    frame.push(0x1f7e26,tags);
    tags=frame.read(0x1f7e27,0x4f0414);
    collision=frame.read(0x1f7e2d,result+tags+8);
    collision=frame.read(0x1f7e31,collision+0x38);
    frame.at(0x1f7e34); s.set(0,flags.logic(0,1),1);
    frame.at(0x1f7e36); flags.minus(collision,~0u,4);
    frame.at(0x1f7e39);
    if (!flags.zf) {
        frame.at(0x1f7e3b); collision=flags.logic(collision&0xffff,4);
        frame.at(0x1f7e41); collision=flags.shift(collision,4,4);
        frame.push(0x1f7e44,model);
        model=frame.read(0x1f7e45,collision+tags+8);
        collision=frame.read(0x1f7e49,model+12);
        frame.at(0x1f7e4c); flags.minus(collision,~0u,4);
        frame.at(0x1f7e4f);
        if (!flags.zf) {
            const auto offset=[](Word word) { return (word^0x8000u)-0x8000u; };
            result=offset(frame.read(0x1f7e51,body+0x11a,2));
            frame.at(0x1f7e58); collision=flags.logic(collision&0xffff,4);
            frame.at(0x1f7e5e); collision=flags.shift(collision,4,4);
            collision=frame.read(0x1f7e61,collision+tags+8);
            tags=offset(frame.read(0x1f7e65,body+0x116,2));
            frame.at(0x1f7e6c); result=flags.plus(result,body,4);
            frame.at(0x1f7e6e); tags=flags.plus(tags,body,4);
            frame.store(0x1f7e70,output+12,4,result);
            frame.store(0x1f7e73,output,4,object);
            frame.store(0x1f7e75,output+4,4,model);
            frame.store(0x1f7e78,output+8,4,collision);
            frame.store(0x1f7e7b,output+16,4,tags);
            frame.at(0x1f7e7e); s.set(0,1,1);
        }
        frame.pop(0x1f7e80,3);
    }
    frame.pop(0x1f7e81,7);
    frame.pop(0x1f7e82,5);
    frame.finish(0x1f7e83,4);
}

// TU1.5 1F8040. The upper three bytes of the packed key select
// records of 12, 20 and 68 bytes. Only the first two are dereferenced.
template<class State> void shape(State& s) {
    Frame<State,0> frame{s};
    auto& [index,key,table,unused,stack,base,groups,last]=s.gp;
    auto& flags=s.flags;
    key=frame.read(0x1f8040,stack+8);
    frame.at(0x1f8044); index=key;
    frame.at(0x1f8046); index=flags.right(index,24,4,false);
    frame.at(0x1f8049); table=3*index;
    index=frame.read(0x1f804c,stack+4);
    index=frame.read(0x1f8050,index+8);
    frame.push(0x1f8053,groups);
    groups=frame.read(0x1f8054,index+0x20);
    table=frame.read(0x1f8057,groups+4*table+8);
    frame.at(0x1f805b); index=key;
    frame.at(0x1f805d); key=(key>>8)&255;
    frame.at(0x1f8060); index=flags.right(index,16,4,false);
    frame.at(0x1f8063); key=flags.product(key,0x44);
    frame.at(0x1f8066); index&=255;
    frame.at(0x1f8069); index*=5;
    table=frame.read(0x1f806c,table+4*index+8);
    frame.at(0x1f8070); index=table+key+4;
    frame.pop(0x1f8074,6);
    frame.finish(0x1f8075,8);
}

} // namespace halo2::native_probe_surface

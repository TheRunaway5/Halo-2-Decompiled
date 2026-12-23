#pragma once

#include "gameplay/objects/native_tu15_factory_reservation.hpp"
#include "halo2/source_lens_retirement_tu15.hpp"

namespace halo2::native_tu15_factory_world_registration {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::object_stride;
using native_tu15_weapon_reload::row_body;
using native_tu15_weapon_reload::tag_pool;
using native_tu15_factory_reservation::none;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using physics_step_detail::r;
using physics_step_detail::si;
using physics_step_detail::w;

// Publish nodes only when both node resources exist on the object's model.
template<class State,class MatrixBlock,class Publish>
void initialize_nodes(State& state,MatrixBlock&& matrix_block,Publish&& publish) {
    Frame frame{state};
    auto& [model, tags, rows, object, stack, base, source, end] = frame.gp;
    auto& flags = frame.flags;
    frame.push(0xc0200u,tags);
    tags = frame.read(0xc0201u,object_pool);
    rows = frame.read(0xc0207u,tags + object_rows);
    tags = frame.read(0xc020au,tag_pool);
    frame.push(0xc0210u,object);
    frame.at(0xc0211u); object = model;
    frame.at(0xc0213u); model = flags.logic(model & 0xffffu,4);
    frame.at(0xc0218u); model *= object_stride / 4u;
    model = frame.read(0xc021bu,rows + model * 4u + row_body);
    rows = frame.read(0xc021fu,model);
    frame.at(0xc0221u); rows = flags.logic(rows & 0xffffu,4);
    frame.at(0xc0227u); rows = flags.shift(rows,4,4);
    model = frame.read(0xc022au,rows + tags + row_body);
    model = frame.read(0xc022eu,model + 0x38u);
    frame.at(0xc0231u); rows = flags.logic(none,4);
    frame.at(0xc0234u); flags.minus(model,rows,4);
    frame.at(0xc0236u);
    if (model != none) {
        frame.at(0xc0238u); model = flags.logic(model & 0xffffu,4);
        frame.at(0xc023du); model = flags.shift(model,4,4);
        model = frame.read(0xc0240u,model + tags + row_body);
        flags.minus(frame.read(0xc0244u,model + 4u),rows,4);
        frame.at(0xc0247u);
        if (!flags.zf) {
            flags.minus(frame.read(0xc0249u,model + 0x14u),rows,4);
            frame.at(0xc024cu);
            if (!flags.zf) {
                frame.at(0xc024eu); model = stack + 4u;
                frame.push(0xc0252u,model);
                frame.at(0xc0253u); model = object;
                frame.child(0xc0255u,0xc025au,matrix_block);
                tags = frame.read(0xc025au,stack + 4u);
                frame.push(0xc025eu,model); frame.push(0xc025fu,tags);
                frame.child(0xc0260u,0xc0265u,publish);
            }
        }
    }
    frame.pop(0xc0265u,ebx); frame.pop(0xc0266u,ecx);
    frame.finish(0xc0267u,0);
}

template<class State,class Activate>
void defer_physics(State& state,Activate&& activate) {
    Frame frame{state};
    auto& [component, rows, data, object, stack, base, body, end] = frame.gp;
    auto& flags = frame.flags;
    component = frame.read(0xba8c0u,stack + 4u);
    rows = frame.read(0xba8c4u,object_pool);
    data = frame.read(0xba8cau,rows + object_rows);
    frame.at(0xba8cdu); component = flags.logic(component & 0xffffu,4);
    frame.at(0xba8d2u); component *= object_stride / 4u;
    frame.push(0xba8d5u,body);
    body = frame.read(0xba8d6u,data + component * 4u + row_body);
    component = frame.read(0xba8dau,body + 0xb4u);
    frame.at(0xba8e0u); flags.minus(component,none,4);
    frame.at(0xba8e3u);
    if (component != none) {
        frame.at(0xba8e5u); component = flags.logic(component & 0xffffu,4);
        frame.at(0xba8eau); rows = component * 5u;
        component = frame.read(0xba8edu,0x52be5cu);
        data = frame.read(0xba8f2u,component + object_rows);
        frame.at(0xba8f5u); rows = flags.shift(rows,5,4);
        frame.at(0xba8f8u); rows = flags.plus(rows,data,4);
        frame.child(0xba8fau,0xba8ffu,activate);
    }
    frame.at(0xba8ffu);
    const auto updated = flags.logic(r(state.memory,body + 0xc0u,1) | 0x40u,1);
    w(state.memory,state.observe,0xba8ffu,body + 0xc0u,1,updated);
    frame.pop(0xba906u,esi);
    frame.finish(0xba907u,4);
}

// Retire active lens queries owned by this object's index. The actual slot
// owner may change the live count, so each iteration reads it again.
template<class State,class Retire>
void retire_lens_queries(State& state,Retire&& retire) {
    Frame frame{state};
    auto& [value, rows, scratch, object, stack, base, index, slot] = frame.gp;
    auto& flags = frame.flags;
    frame.at(0x2e1c0u); flags.minus(value,none,4);
    frame.at(0x2e1c3u);
    if (value == none) { frame.finish(0x2e20eu,0); return; }
    const auto datum = value;
    frame.at(0x2e1c5u); value = flags.logic(value & 0xffffu,4);
    frame.push(0x2e1cau,object);
    frame.at(0x2e1cbu); object = value;
    value = frame.read(0x2e1cdu,0x531fbcu);
    frame.push(0x2e1d2u,index);
    frame.at(0x2e1d3u); index = flags.logic(0u,4);
    frame.at(0x2e1d5u); flags.logic(value,4);
    frame.at(0x2e1d7u);
    if (si(value) > 0) {
        frame.push(0x2e1d9u,slot);
        frame.at(0x2e1dau); slot = 0x52dfdcu;
        frame.at(0x2e1dfu);
        do {
            value = frame.read(0x2e1e0u,slot);
            frame.at(0x2e1e2u); flags.logic(value & 0x10u,1);
            frame.at(0x2e1e4u);
            if (!flags.zf) {
                frame.at(0x2e1e6u); flags.minus(object,none,4);
                frame.at(0x2e1e9u);
                if (object != none) {
                    frame.at(0x2e1ebu); value = flags.right(value,6,4,false);
                    frame.at(0x2e1eeu); value = flags.logic(value & 0xfffu,4);
                    frame.at(0x2e1f3u); flags.minus(object,value,4);
                    frame.at(0x2e1f5u);
                }
                if (flags.zf) {
                    frame.at(0x2e1f7u); value = index;
                    frame.child(0x2e1f9u,0x2e1feu,retire);
                }
            }
            value = frame.read(0x2e1feu,0x531fbcu);
            frame.at(0x2e203u); index = flags.increment(index,4,false);
            frame.at(0x2e204u); slot = flags.plus(slot,0x20u,4);
            frame.at(0x2e207u); flags.minus(index,value,4);
            frame.at(0x2e209u);
        } while (si(index) < si(value));
        frame.pop(0x2e20bu,edi);
    }
    frame.pop(0x2e20cu,esi); frame.pop(0x2e20du,ebx);
    frame.finish(0x2e20eu,0);
    SourceLensRetirementTu15::completed(state.memory,datum);
}

template<class State>
void queue_definition_flagged(State& state) {
    Frame frame{state};
    auto& [body, definition, object, unused, stack, base, tags, end] = frame.gp;
    auto& flags = frame.flags;
    definition = frame.read(0x10e440u,object_pool);
    definition = frame.read(0x10e446u,definition + object_rows);
    frame.at(0x10e449u); body = object;
    frame.at(0x10e44bu); body = flags.logic(body & 0xffffu,4);
    frame.at(0x10e450u); body *= object_stride / 4u;
    body = frame.read(0x10e453u,definition + body * 4u + row_body);
    definition = frame.read(0x10e457u,body);
    frame.at(0x10e459u); definition = flags.logic(definition & 0xffffu,4);
    frame.at(0x10e45fu); definition = flags.shift(definition,4,4);
    frame.push(0x10e462u,tags);
    tags = frame.read(0x10e463u,tag_pool);
    definition = frame.read(0x10e469u,definition + tags + row_body);
    state.set(ecx,frame.read(0x10e46du,definition + 2u,1),1);
    frame.at(0x10e470u); state.set(ecx,flags.right(definition & 0xffu,6,1,false),1);
    frame.at(0x10e473u); flags.logic(definition & 1u,1);
    frame.at(0x10e476u);
    if (!flags.zf) {
        definition = frame.read(0x10e478u,0x51daf0u);
        flags.minus(frame.read(0x10e47eu,definition + 0x1d80u),0x20u,4);
        frame.at(0x10e485u);
        if (flags.sf != flags.of) {
            frame.at(0x10e487u);
            const auto updated = flags.logic(r(state.memory,body + 0xc0u,1) | 8u,1);
            w(state.memory,state.observe,0x10e487u,body + 0xc0u,1,updated);
            body = frame.read(0x10e48eu,definition + 0x1d80u);
            frame.store(0x10e494u,definition + body * 4u + 0x1d00u,4,object);
            frame.at(0x10e49bu);
            const auto count = flags.increment(r(state.memory,definition + 0x1d80u,4),4,false);
            w(state.memory,state.observe,0x10e49bu,definition + 0x1d80u,4,count);
        }
    }
    frame.pop(0x10e4a1u,esi);
    frame.finish(0x10e4a2u,0);
}

}

#pragma once

#include "gameplay/objects/native_tu15_factory_reservation.hpp"

namespace halo2::native_tu15_factory_model_queries {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::object_stride;
using native_tu15_weapon_reload::row_body;
using native_tu15_weapon_reload::tag_pool;
using native_tu15_factory_reservation::none;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using physics_step_detail::si;

// The source type mask selects which object definitions require a free
// physics instance. The current physics mode selects its capacity pool.
template<class State>
void physics_capacity(State& state) {
    Frame frame{state};
    auto& [accepted, definition, type_bit, unused, stack, base, source, end] = frame.gp;
    auto& flags = frame.flags;
    type_bit = frame.read(0x1cc4d0u,tag_pool);
    frame.at(0x1cc4d6u); definition = flags.logic(definition & 0xffffu,4);
    frame.at(0x1cc4dcu); definition = flags.shift(definition,4,4);
    definition = frame.read(0x1cc4dfu,definition + type_bit + row_body);
    state.set(ecx,frame.read(0x1cc4e3u,definition,1),1);
    frame.at(0x1cc4e5u); type_bit = 1u;
    frame.at(0x1cc4eau); type_bit = flags.shift(type_bit,definition & 0xffu,4);
    frame.at(0x1cc4ecu); state.set(eax,1u,1);
    constexpr auto physics_types = 0x1883u;
    frame.at(0x1cc4eeu); flags.logic(type_bit & physics_types,4);
    frame.at(0x1cc4f4u);
    if (flags.zf) { frame.finish(0x1cc51cu,0); return; }

    state.set(eax,frame.read(0x1cc4f6u,0x48b870u,1),1);
    frame.at(0x1cc4fbu); flags.logic(accepted & 0xffu,1);
    frame.at(0x1cc4fdu);
    if (flags.zf) {
        accepted = frame.read(0x1cc4ffu,0x52be44u);
        flags.minus(frame.read(0x1cc504u,accepted),0x200u,4);
        frame.at(0x1cc50au); state.set(eax,flags.sf != flags.of,1);
        frame.finish(0x1cc50du,0);
        return;
    }
    accepted = frame.read(0x1cc50eu,0x52be5cu);
    definition = frame.read(0x1cc513u,accepted + 0x3cu);
    flags.minus(definition,frame.read(0x1cc516u,accepted + 0x20u),4);
    frame.at(0x1cc519u); state.set(eax,flags.sf != flags.of,1);
    frame.finish(0x1cc51cu,0);
}

// Resolve render/collision model references. When both references exist
// the output words are written even if the render model has empty lists.
// The factory commits ESP on a successful push. The World probe caller
// decrements it before the store, which is visible on a rejected write.
template<class State,class QueryFrame=Frame<State>>
void model_pair(State& state) {
    QueryFrame frame{state};
    auto& [accepted, model, instances, unused, stack, base, render_tag, end] = frame.gp;
    auto& flags = frame.flags;
    instances = frame.read(0xc19d0u,object_pool);
    instances = frame.read(0xc19d6u,instances + object_rows);
    frame.at(0xc19d9u); model = flags.logic(model & 0xffffu,4);
    frame.at(0xc19dfu); model *= object_stride / 4u;
    model = frame.read(0xc19e2u,instances + model * 4u + row_body);
    model = frame.read(0xc19e6u,model);
    instances = frame.read(0xc19e8u,tag_pool);
    frame.at(0xc19eeu); model = flags.logic(model & 0xffffu,4);
    frame.at(0xc19f4u); model = flags.shift(model,4,4);
    model = frame.read(0xc19f7u,instances + model + row_body);
    model = frame.read(0xc19fbu,model + 0x38u);
    frame.at(0xc19feu); state.set(eax,flags.logic(0u,1),1);
    frame.at(0xc1a00u); flags.minus(model,none,4);
    frame.at(0xc1a03u);
    if (model == none) { frame.finish(0xc1a64u,8); return; }
    frame.at(0xc1a05u); model = flags.logic(model & 0xffffu,4);
    frame.at(0xc1a0bu); model = flags.shift(model,4,4);
    model = frame.read(0xc1a0eu,instances + model + row_body);
    frame.push(0xc1a12u,render_tag);
    render_tag = frame.read(0xc1a13u,model + 4u);
    frame.at(0xc1a16u); flags.minus(render_tag,none,4);
    frame.at(0xc1a19u);
    if (render_tag != none) {
        flags.minus(frame.read(0xc1a1bu,model + 0xcu),none,4);
        frame.at(0xc1a1fu);
        if (!flags.zf) {
            frame.at(0xc1a21u); accepted = render_tag;
            frame.at(0xc1a23u); accepted = flags.logic(accepted & 0xffffu,4);
            frame.at(0xc1a28u); accepted = flags.shift(accepted,4,4);
            instances = frame.read(0xc1a2bu,instances + accepted + row_body);
            accepted = frame.read(0xc1a2fu,instances + 0x74u);
            frame.at(0xc1a32u); flags.logic(accepted,4);
            frame.at(0xc1a34u);
            if (si(accepted) > 0) {
                accepted = frame.read(0xc1a36u,instances + 0x7cu);
                frame.at(0xc1a39u); flags.logic(accepted,4);
                frame.at(0xc1a3bu);
                if (si(accepted) > 0) {
                    instances = frame.read(0xc1a3du,stack + 8u);
                    frame.store(0xc1a41u,instances,4,render_tag);
                    model = frame.read(0xc1a43u,model + 0xcu);
                    instances = frame.read(0xc1a46u,stack + 12u);
                    frame.at(0xc1a4au); state.set(eax,1u,1);
                    frame.store(0xc1a4cu,instances,4,model);
                    frame.pop(0xc1a4eu,esi);
                    frame.finish(0xc1a4fu,8);
                    return;
                }
            }
            instances = frame.read(0xc1a52u,stack + 8u);
            frame.store(0xc1a56u,instances,4,render_tag);
            model = frame.read(0xc1a58u,model + 0xcu);
            instances = frame.read(0xc1a5bu,stack + 12u);
            frame.at(0xc1a5fu); state.set(eax,flags.logic(0u,1),1);
            frame.store(0xc1a61u,instances,4,model);
        }
    }
    frame.pop(0xc1a63u,esi);
    frame.finish(0xc1a64u,8);
}

template<class State, class Lookup>
void choose_variant(State& state, Lookup&& lookup) {
    Frame frame{state};
    auto& [value, requested, rows, unused, stack, base, body, variant] = frame.gp;
    auto& flags = frame.flags;
    rows = frame.read(0xbc570u,object_pool);
    rows = frame.read(0xbc576u,rows + object_rows);
    frame.at(0xbc579u); value = flags.logic(value & 0xffffu,4);
    frame.at(0xbc57eu); value *= object_stride / 4u;
    frame.push(0xbc581u,body);
    body = frame.read(0xbc582u,rows + value * 4u + row_body);
    value = frame.read(0xbc586u,body);
    rows = frame.read(0xbc588u,tag_pool);
    frame.at(0xbc58eu); value = flags.logic(value & 0xffffu,4);
    frame.at(0xbc593u); value = flags.shift(value,4,4);
    frame.at(0xbc596u); flags.logic(requested,4);
    value = frame.read(0xbc598u,rows + value + row_body);
    frame.push(0xbc59cu,variant);
    frame.at(0xbc59du); variant = requested;
    frame.at(0xbc59fu);
    if (flags.zf) variant = frame.read(0xbc5a1u,value + 0x30u);
    requested = frame.read(0xbc5a4u,value + 0x38u);
    frame.child(0xbc5a7u,0xbc5acu,lookup);
    frame.pop(0xbc5acu,edi);
    frame.store(0xbc5adu,body + 0xb1u,1,value);
    frame.pop(0xbc5b3u,esi);
    frame.finish(0xbc5b4u,0);
}

template<class State,class Links,class Lights>
void finish_type(State& state, Links&& links, Lights&& lights) {
    Frame frame{state};
    auto& [value, type, rows, unused, stack, base, object, end] = frame.gp;
    auto& flags = frame.flags;
    type = frame.read(0xc06c0u,object_pool);
    rows = frame.read(0xc06c6u,type + object_rows);
    frame.at(0xc06c9u); value = object;
    frame.at(0xc06cbu); value = flags.logic(value & 0xffffu,4);
    frame.at(0xc06d0u); value *= object_stride / 4u;
    state.set(ecx,frame.read(0xc06d3u,rows + value * 4u + 3u,1),1);
    frame.at(0xc06d7u); flags.minus(type & 0xffu,5u,1);
    frame.at(0xc06dau); value = rows + value * 4u;
    frame.at(0xc06ddu);
    if (!flags.zf) {
        frame.push(0xc06dfu,object);
        frame.child(0xc06e0u,0xc06e5u,links);
        frame.push(0xc06e5u,object);
        frame.child(0xc06e6u,0xc06ebu,lights);
        frame.finish(0xc06ebu,0);
        return;
    }
    value = frame.read(0xc06ecu,value + row_body);
    frame.push(0xc06efu,object);
    frame.store(0xc06f0u,value + 0xdcu,4,none);
    frame.child(0xc06fau,0xc06ffu,lights);
    frame.finish(0xc06ffu,0);
}

template<class State,class Regions,class Select,class Restart,class Rebuild>
void initialize_regions(State& state,Regions&& regions,Select&& select,Restart&& restart,Rebuild&& rebuild) {
    Frame frame{state};
    auto& [model, count, scratch, rows, stack, region_count, active, destination] = frame.gp;
    auto& flags = frame.flags;
    const auto copy = [&](std::uint32_t site,unsigned width) {
        frame.at(site);
        while (count) {
            const auto entry = physics_step_detail::r(state.memory,active,width);
            physics_step_detail::w(state.memory,state.observe,site,destination,width,entry);
            const auto stride = (state.other_flags & 0x400u) ? 0u-width : width;
            active += stride;
            destination += stride;
            --count;
            frame.at(site);
        }
    };
    frame.at(0xbc5c0u); stack = flags.minus(stack,0x28u,4);
    count = frame.read(0xbc5c3u,stack + 0x2cu);
    scratch = frame.read(0xbc5c7u,object_pool);
    scratch = frame.read(0xbc5cdu,scratch + object_rows);
    frame.at(0xbc5d0u); model = count;
    frame.at(0xbc5d2u); model = flags.logic(model & 0xffffu,4);
    frame.at(0xbc5d7u); model *= object_stride / 4u;
    model = frame.read(0xbc5dau,scratch + model * 4u + row_body);
    scratch = frame.read(0xbc5deu,tag_pool);
    frame.store(0xbc5e4u,stack + 0x10u,4,model);
    model = frame.read(0xbc5e8u,model);
    frame.push(0xbc5eau,rows);
    frame.at(0xbc5ebu); model = flags.logic(model & 0xffffu,4);
    frame.push(0xbc5f0u,region_count);
    frame.push(0xbc5f1u,active);
    frame.at(0xbc5f2u); model = flags.shift(model,4,4);
    model = frame.read(0xbc5f5u,scratch + model + row_body);
    frame.push(0xbc5f9u,destination);

    frame.at(0xbc5fau); scratch = stack + 0x10u;
    frame.store(0xbc5feu,stack + 0x1cu,4,model);
    frame.push(0xbc602u,scratch);
    frame.at(0xbc603u); rows = stack + 0x28u;
    frame.at(0xbc607u); destination = stack + 0x1cu;
    frame.at(0xbc60bu); active = stack + 0x18u;
    frame.at(0xbc60fu); model = count;
    frame.child(0xbc611u,0xbc616u,regions);
    region_count = frame.read(0xbc616u,stack + 0x14u);
    rows = frame.read(0xbc61au,stack + 0x18u);
    frame.at(0xbc61eu); count = region_count;
    frame.at(0xbc620u); model = count;
    frame.at(0xbc622u); count = flags.right(count,2,4,false);
    frame.at(0xbc625u); active = rows;
    frame.at(0xbc627u); destination = stack + 0x28u;
    copy(0xbc62bu,4);
    frame.at(0xbc62du); count = model;
    frame.at(0xbc62fu); count = flags.logic(count & 3u,4);
    copy(0xbc632u,1);

    count = frame.read(0xbc634u,stack + 0x1cu);
    model = frame.read(0xbc638u,count + 0x38u);
    frame.at(0xbc63bu); flags.minus(model,none,4);
    frame.at(0xbc63eu);
    if (model != none) {
        scratch = frame.read(0xbc640u,stack + 0x40u);
        count = frame.read(0xbc644u,stack + 0x10u);
        frame.push(0xbc648u,scratch);
        scratch = frame.read(0xbc649u,stack + 0x24u);
        frame.push(0xbc64du,count);
        count = std::uint32_t(std::int32_t(std::int8_t(frame.read(0xbc64eu,scratch + 0xb1u,1))));
        frame.push(0xbc655u,rows);
        frame.push(0xbc656u,count);
        frame.push(0xbc657u,model);
        frame.child(0xbc658u,0xbc65du,select);
        frame.at(0xbc65du);
    } else {
        frame.at(0xbc65fu); scratch = flags.logic(0u,4);
        frame.at(0xbc661u); count = flags.logic(0u,4);
        frame.at(0xbc663u); flags.minus(region_count,scratch,4);
        frame.at(0xbc665u);
        if (si(region_count) > 0) {
            model = frame.read(0xbc667u,stack + 0x10u);
            frame.at(0xbc66bu); model = flags.plus(model,2,4);
            frame.at(0xbc66eu);
            do {
                frame.store(0xbc670u,rows + count,1,scratch);
                frame.store(0xbc673u,model - 2u,1,0xffu);
                frame.store(0xbc677u,model - 1u,1,scratch);
                frame.store(0xbc67au,model,1,scratch);
                frame.at(0xbc67cu); count = flags.increment(count,4,false);
                frame.at(0xbc67du); model = flags.plus(model,8,4);
                frame.at(0xbc680u); flags.minus(count,region_count,4);
                frame.at(0xbc682u);
            } while (si(count) < si(region_count));
        }
    }

    destination = frame.read(0xbc684u,stack + 0x24u);
    frame.at(0xbc688u); count = region_count;
    frame.at(0xbc68au); scratch = count;
    frame.at(0xbc68cu); count = flags.right(count,2,4,false);
    frame.at(0xbc68fu); active = rows;
    copy(0xbc691u,4);
    frame.at(0xbc693u); count = scratch;
    frame.at(0xbc695u); count = flags.logic(count & 3u,4);
    copy(0xbc698u,1);
    active = frame.read(0xbc69au,stack + 0x3cu);
    frame.at(0xbc69eu); model = active;
    frame.child(0xbc6a0u,0xbc6a5u,restart);
    frame.push(0xbc6a5u,active);
    frame.at(0xbc6a6u); model = stack + 0x2cu;
    frame.child(0xbc6aau,0xbc6afu,rebuild);
    frame.pop(0xbc6afu,edi); frame.pop(0xbc6b0u,esi);
    frame.pop(0xbc6b1u,ebp); frame.pop(0xbc6b2u,ebx);
    frame.at(0xbc6b3u); stack = flags.plus(stack,0x28u,4);
    frame.finish(0xbc6b6u,8);
}

}

#pragma once

#include "physics/runtime/native_tu15_frame_descriptor_nodes.hpp"
#include "gameplay/weapons/native_tu15_weapon_reload.hpp"
#include "physics/runtime/native_tu15_frame_wake_chain.hpp"

namespace halo2::native_tu15_weapon_body_animation_channels {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::object_stride;
using native_tu15_weapon_reload::row_body;
using native_tu15_weapon_reload::tag_pool;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;

constexpr std::uint32_t none = 0xffffffffu;
constexpr std::uint32_t any = 0x7000101u;

inline std::uint32_t signed_half(std::uint32_t value) {
    return std::uint32_t(std::int32_t(std::int16_t(value)));
}

template<class State, class Descriptor>
void channel_transition_allowed(State& state, Descriptor&& descriptor) {
    Frame frame{state};
    auto& [result, animation, argument, unused, stack, base, channel, end] = frame.gp;
    auto& flags = frame.flags;
    // An empty channel admits a transition. A populated channel delegates
    // to its graph descriptor and tests the authored blocking flag.
    animation = frame.read(0x1cf5b0u,channel);
    frame.at(0x1cf5b2u); flags.minus(animation,none,4);
    frame.at(0x1cf5b5u); state.set(eax,1,1);
    frame.at(0x1cf5b7u);
    if (animation != none) {
        flags.minus(frame.read(0x1cf5b9u,channel + 6u,2),0xffffu,2);
        frame.at(0x1cf5beu);
        if (!flags.zf) {
            result = frame.read(0x1cf5c0u,tag_pool);
            argument = frame.read(0x1cf5c5u,channel + 4u);
            frame.at(0x1cf5c8u); animation = flags.logic(animation & 0xffffu,4);
            frame.at(0x1cf5ceu); animation = flags.shift(animation,4,4);
            animation = frame.read(0x1cf5d1u,animation + result + row_body);
            if (!native_frame_descriptor_nodes::invoke(state, frame.gp, flags, {animation, argument, 0x1cf5ddu})) {
                frame.push(0x1cf5d5u,argument);
                frame.at(0x1cf5d6u); argument = animation;
                frame.child(0x1cf5d8u,0x1cf5ddu,descriptor);
            }
            state.set(eax,frame.read(0x1cf5ddu,result + 0x18u,1),1);
            frame.at(0x1cf5e0u); state.set(eax,~result,1);
            frame.at(0x1cf5e2u); state.set(eax,flags.logic(result & 1u,1),1);
        }
    }
    frame.finish(0x1cf5e4u,0);
}

template<class State, class Update, class Mark>
void apply_transition(State& state, Update&& update, Mark&& mark) {
    Frame frame{state};
    auto& [value, body, model, unused, stack, base, object, tags] = frame.gp;
    auto& flags = frame.flags;
    // These signed offsets identify the object's two node buffers and
    // its graph manager. Objects without an active hierarchy have no update.
    body = frame.read(0xbc380u,object_pool);
    model = frame.read(0xbc386u,body + object_rows);
    frame.at(0xbc389u); value = object;
    frame.at(0xbc38bu); value = flags.logic(value & 0xffffu,4);
    frame.at(0xbc390u); value *= object_stride / 4u;
    body = frame.read(0xbc393u,model + value * 4u + row_body);
    frame.at(0xbc397u); value = flags.logic(none,4);
    flags.minus(frame.read(0xbc39au,body + 0x112u,2),value,2);
    frame.at(0xbc3a1u);
    if (!flags.zf) {
        model = frame.read(0xbc3a3u,body);
        frame.at(0xbc3a5u); model = flags.logic(model & 0xffffu,4);
        frame.push(0xbc3abu,tags);
        tags = frame.read(0xbc3acu,tag_pool);
        frame.at(0xbc3b2u); model = flags.shift(model,4,4);
        model = frame.read(0xbc3b5u,model + tags + row_body);
        flags.minus(frame.read(0xbc3b9u,model + 0x38u),value,4);
        frame.pop(0xbc3bcu,edi);
        frame.at(0xbc3bdu);
        if (!flags.zf) {
            value = signed_half(frame.read(0xbc3bfu,body + 0x112u,2));
            model = signed_half(frame.read(0xbc3c6u,body + 0x10eu,2));
            frame.at(0xbc3cdu); value = flags.plus(value,body,4);
            frame.push(0xbc3cfu,value);
            value = signed_half(frame.read(0xbc3d0u,body + 0x110u,2));
            frame.at(0xbc3d7u); model = flags.plus(model,body,4);
            frame.push(0xbc3d9u,model);
            model = frame.read(0xbc3dau,stack + 0xcu);
            frame.push(0xbc3deu,model);
            model = signed_half(frame.read(0xbc3dfu,body + 0x12au,2));
            frame.at(0xbc3e6u); model = flags.plus(model,body,4);
            frame.at(0xbc3e8u); value = flags.right(value,5,4,false);
            frame.push(0xbc3ebu,model);
            frame.child(0xbc3ecu,0xbc3f1u,update);
            frame.at(0xbc3f1u); value = object;
            if (!native_frame_wake_chain::transfer_live(state, 0xbc3f3u, 0xbc3f8u, value))
                frame.child(0xbc3f3u,0xbc3f8u,mark);
        }
    }
    frame.finish(0xbc3f8u,4);
}

template<class State, class Find, class Start>
void choose_channel_animation(State& state, Find&& find, Start&& start) {
    Frame frame{state};
    auto& [result, weapon, movement, flags_value, stack, base, manager, request] = frame.gp;
    auto& flags = frame.flags;
    // The wildcard and absent keys both inherit the manager's current keys.
    // The lookup provider writes the selected graph and clip to the caller's
    // result slot. Start only when the provider returns a real clip.
    frame.push(0x1d37d0u,weapon); frame.push(0x1d37d1u,flags_value);
    frame.at(0x1d37d2u); state.set(ebx,flags.logic(0,1),1);
    frame.at(0x1d37d4u); flags.minus(weapon,any,4);
    frame.at(0x1d37dau);
    if (weapon != any) {
        frame.at(0x1d37dcu); flags.minus(weapon,none,4);
        frame.at(0x1d37dfu);
    }
    if (weapon == any || weapon == none)
        weapon = frame.read(0x1d37e1u,manager + 0x74u);
    frame.at(0x1d37e4u); flags.minus(movement,any,4);
    frame.at(0x1d37eau);
    if (movement != any) {
        frame.at(0x1d37ecu); flags.minus(movement,none,4);
        frame.at(0x1d37efu);
    }
    if (movement == any || movement == none)
        movement = frame.read(0x1d37f1u,manager + 0x78u);
    result = frame.read(0x1d37f4u,manager + 0x68u);
    frame.at(0x1d37f7u); flags.minus(result,none,4);
    frame.at(0x1d37fau);
    if (result != none) {
        frame.push(0x1d37fcu,0); frame.push(0x1d37feu,0); frame.push(0x1d3800u,0);
        frame.push(0x1d3802u,movement); frame.push(0x1d3803u,weapon);
        weapon = frame.read(0x1d3804u,manager + 0x70u);
        frame.push(0x1d3807u,weapon);
        weapon = frame.read(0x1d3808u,tag_pool);
        frame.at(0x1d380eu); result = flags.logic(result & 0xffffu,4);
        frame.at(0x1d3813u); movement = stack + 0x1cu;
        frame.at(0x1d3817u); result = flags.shift(result,4,4);
        frame.push(0x1d381au,movement);
        movement = frame.read(0x1d381bu,result + weapon + row_body);
        frame.push(0x1d381fu,movement);
        frame.at(0x1d3820u); result = request;
        frame.child(0x1d3822u,0x1d3827u,find);
        flags.minus(frame.read(0x1d3827u,stack + 6u,2),0xffffu,2);
        frame.at(0x1d382du);
        if (!flags.zf) {
            result = frame.read(0x1d382fu,stack + 4u);
            weapon = frame.read(0x1d3833u,stack + 0xcu);
            flags_value = frame.read(0x1d3837u,stack + 0x10u);
            frame.push(0x1d383bu,1); frame.push(0x1d383du,none); frame.push(0x1d383fu,none);
            frame.push(0x1d3841u,request); frame.push(0x1d3842u,result); frame.push(0x1d3843u,weapon);
            frame.at(0x1d3844u); result = manager;
            frame.child(0x1d3846u,0x1d384bu,start);
            frame.pop(0x1d384bu,ebx); frame.pop(0x1d384cu,ecx);
            frame.finish(0x1d384du,8);
            return;
        }
    }
    frame.at(0x1d3850u); state.set(eax,flags_value,1);
    frame.pop(0x1d3852u,ebx); frame.pop(0x1d3853u,ecx);
    frame.finish(0x1d3854u,8);
}

}

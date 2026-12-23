#pragma once

#include "physics/runtime/native_tu15_frame_descriptor_nodes.hpp"
#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_body_activity {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::object_stride;
using native_tu15_weapon_reload::row_body;
using native_tu15_weapon_reload::tag_pool;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using physics_step_detail::f;
using physics_step_detail::r;

constexpr std::uint32_t none = 0xffffffffu;
constexpr std::uint32_t any = 0x7000101u;
constexpr std::uint32_t weapon_type = 0x400054bu;

enum class ResultPath { channel, record, unmatched };

template<class State>
void finish(Frame<State>& frame,ResultPath result) {
    auto& stack = frame.gp[4];
    if (result == ResultPath::channel) {
        frame.pop(0x116694u,edi); frame.pop(0x116695u,esi); frame.pop(0x116696u,ebp);
        frame.at(0x116697u); frame.state.set(eax,1,1);
        frame.pop(0x116699u,ebx);
        frame.at(0x11669au); stack = frame.flags.plus(stack,0xcu,4);
        frame.finish(0x11669du,16);
    } else if (result == ResultPath::record) {
        frame.pop(0x1166fbu,edi); frame.pop(0x1166fcu,esi); frame.pop(0x1166fdu,ebp);
        frame.at(0x1166feu); frame.state.set(eax,1,1);
        frame.pop(0x116700u,ebx);
        frame.at(0x116701u); stack = frame.flags.plus(stack,0xcu,4);
        frame.finish(0x116704u,16);
    } else {
        frame.pop(0x116707u,edi); frame.pop(0x116708u,esi); frame.pop(0x116709u,ebp);
        frame.at(0x11670au); frame.state.set(eax,frame.flags.logic(0,1),1);
        frame.pop(0x11670cu,ebx);
        frame.at(0x11670du); stack = frame.flags.plus(stack,0xcu,4);
        frame.finish(0x116710u,16);
    }
}

template<class State,class OpenScope,class Invoke>
void select(State& state,OpenScope&& open_scope,Invoke&& invoke) {
    Frame frame{state};
    auto& [value, mode, key, transition, stack, body, manager, channel] = frame.gp;
    auto& flags = frame.flags;
    const auto signed_half = [](std::uint32_t value) {
        return std::uint32_t(std::int32_t(std::int16_t(value)));
    };
    const auto call = [&](std::uint32_t site,std::uint32_t resume,std::uint32_t target) {
        frame.child(site,resume,[&](State& active) { invoke(active,target); });
    };
    // The request's outer scope belongs to the caller wrapper. These inner
    // bindings identify the exact source animation lookup at each call.
    const auto scoped_call = [&](std::uint32_t site,std::uint32_t resume,std::uint32_t target,std::uint32_t request) {
        frame.at(site);
        [[maybe_unused]] auto binding = open_scope(state,resume,request);
        native_two_bone_solve::push_word(state,site,resume);
        invoke(state,target);
    };

    value = frame.read(0x116570u,stack + 4u);
    key = frame.read(0x116574u,object_pool);
    key = frame.read(0x11657au,key + object_rows);
    frame.at(0x11657du); stack = flags.minus(stack,0xcu,4);
    frame.at(0x116580u); value = flags.logic(value & 0xffffu,4);
    frame.push(0x116585u,transition);
    frame.at(0x116586u); value *= object_stride / 4u;
    frame.push(0x116589u,body);
    body = frame.read(0x11658au,key + value * 4u + row_body);
    value = signed_half(frame.read(0x11658eu,body + 0x33eu,2));
    frame.push(0x116595u,manager);
    manager = signed_half(frame.read(0x116596u,body + 0x12au,2));
    frame.at(0x11659du); value = flags.plus(value,body,4);
    frame.at(0x11659fu); manager = flags.plus(manager,body,4);
    frame.at(0x1165a1u); flags.minus(mode,3,4);
    frame.push(0x1165a4u,channel);
    frame.at(0x1165a5u);
    if (mode == 3u) {
        frame.at(0x1165a7u); channel = value + 0xbcu;
        frame.store(0x1165adu,stack + 0x10u,4,channel);
        frame.at(0x1165b1u);
    } else {
        frame.at(0x1165b3u); key = value + 0x9cu;
        frame.store(0x1165b9u,stack + 0x10u,4,key);
        frame.at(0x1165bdu); channel = key;
    }

    frame.at(0x1165bfu); flags.minus(mode,1,4);
    frame.at(0x1165c2u); key = any;
    frame.store(0x1165c7u,stack + 0x18u,4,key);
    frame.store(0x1165cbu,stack + 0x14u,4,key);
    frame.at(0x1165cfu);
    if (mode != 1u) {
        frame.at(0x1165d1u); flags.minus(mode,3,4);
        frame.at(0x1165d4u);
        if (mode != 3u) {
            frame.at(0x1165d6u); flags.minus(mode,2,4);
            frame.at(0x1165d9u);
            if (mode == 2u) {
                flags.minus(frame.read(0x1165dbu,manager + 0x74u),weapon_type,4);
                frame.at(0x1165e2u);
                if (flags.zf) {
                    value = frame.read(0x1165e4u,value + 0x94u);
                    frame.store(0x1165eau,stack + 0x18u,4,value);
                    frame.store(0x1165eeu,stack + 0x14u,4,key);
                    frame.at(0x1165f2u);
                }
            }
        }
    }
    if (mode == 1u || mode == 3u) {
        mode = frame.read(0x1165f4u,value + 0x98u);
        frame.store(0x1165fau,stack + 0x18u,4,weapon_type);
        frame.store(0x116602u,stack + 0x14u,4,mode);
    }

    value = frame.read(0x116606u,channel);
    frame.at(0x116608u); flags.minus(value,none,4);
    frame.at(0x11660bu); state.set(ebx,1,1);
    frame.at(0x11660du);
    if (value != none) {
        flags.minus(frame.read(0x11660fu,channel + 6u,2),0xffffu,2);
        frame.at(0x116614u);
        if (!flags.zf) {
            key = frame.read(0x116616u,tag_pool);
            mode = frame.read(0x11661cu,channel + 4u);
            frame.at(0x11661fu); value = flags.logic(value & 0xffffu,4);
            frame.at(0x116624u); value = flags.shift(value,4,4);
            value = frame.read(0x116627u,value + key + row_body);
            if (!native_frame_descriptor_nodes::invoke(state, frame.gp, flags, {value, mode, 0x116633u})) {
                frame.push(0x11662bu,mode);
                frame.at(0x11662cu); key = value;
                call(0x11662eu,0x116633u,0x1e3150u);
            }
            state.set(ebx,frame.read(0x116633u,value + 0x18u,1),1);
            frame.at(0x116636u); state.set(ebx,flags.right(transition & 0xffu,1,1,false),1);
            frame.at(0x116638u); state.set(ebx,~transition,1);
            frame.at(0x11663au); state.set(ebx,flags.logic(transition & 1u,1),1);
        }
    }

    key = frame.read(0x11663du,stack + 0x14u);
    mode = frame.read(0x116641u,stack + 0x18u);
    frame.push(0x116645u,0x803fu); frame.push(0x11664au,channel);
    channel = frame.read(0x11664bu,stack + 0x2cu);
    scoped_call(0x11664fu,0x116654u,0x1d37d0u,channel);
    frame.at(0x116654u); flags.logic(value,1);
    frame.at(0x116656u);
    if (!flags.zf) {
        auto& duration = state.xmm[0];
        duration = _mm_set_ss(f(frame.read(0x116658u,stack + 0x28u)));
        flags.scalar_compare(duration,_mm_set_ss(f(frame.read(0x11665eu,0x46a0e8u))),false);
        frame.at(0x116665u);
        if (!flags.cf && !flags.zf) {
            frame.at(0x116667u); flags.logic(transition,1);
            frame.at(0x116669u);
            if (!flags.zf) {
                manager = frame.read(0x11666bu,stack + 0x10u);
                call(0x11666fu,0x116674u,0x1cf5b0u);
                frame.at(0x116674u); flags.logic(value,1);
                frame.at(0x116676u);
                if (!flags.zf) {
                    key = frame.read(0x116678u,stack + 0x28u);
                    manager = frame.read(0x11667cu,stack + 0x20u);
                    frame.push(0x116680u,key);
                    call(0x116681u,0x116686u,0xbc380u);
                }
            }
        }
        value = frame.read(0x116686u,stack + 0x2cu);
        frame.at(0x11668au); flags.logic(value,4);
        frame.at(0x11668cu);
        if (value) {
            mode = frame.read(0x11668eu,stack + 0x10u);
            frame.store(0x116692u,value,4,mode);
        }
        finish(frame,ResultPath::channel);
        return;
    }

    channel = frame.read(0x1166a0u,stack + 0x20u);
    frame.at(0x1166a4u); key = stack + 0x20u;
    frame.at(0x1166a8u); manager = stack + 0x18u;
    frame.at(0x1166acu); value = channel;
    call(0x1166aeu,0x1166b3u,0x111d10u);
    frame.at(0x1166b3u); flags.logic(value,1);
    frame.at(0x1166b5u);
    bool matches = false;
    if (!flags.zf) {
        key = frame.read(0x1166b7u,stack + 0x20u);
        flags.minus(key,frame.read(0x1166bbu,stack + 0x24u),4);
        frame.at(0x1166bfu);
        matches = flags.zf;
    }
    if (!matches) {
        key = frame.read(0x1166c1u,stack + 0x28u);
        value = frame.read(0x1166c5u,stack + 0x24u);
        frame.push(0x1166c9u,0); frame.push(0x1166cbu,key); frame.push(0x1166ccu,value);
        frame.push(0x1166cdu,any); frame.push(0x1166d2u,any); frame.push(0x1166d7u,any);
        frame.push(0x1166dcu,channel);
        frame.at(0x1166ddu); value = flags.logic(0,4);
        scoped_call(0x1166dfu,0x1166e4u,0x111b10u,r(state.memory,stack + 16u,4));
        frame.at(0x1166e4u); flags.logic(value,1);
        frame.at(0x1166e6u);
        if (flags.zf) { finish(frame,ResultPath::unmatched); return; }
    }
    value = frame.read(0x1166e8u,stack + 0x2cu);
    frame.at(0x1166ecu); flags.logic(value,4);
    frame.at(0x1166eeu);
    if (value) {
        mode = signed_half(frame.read(0x1166f0u,body + 0x12au,2));
        frame.at(0x1166f7u); mode = flags.plus(mode,body,4);
        frame.store(0x1166f9u,value,4,mode);
    }
    finish(frame,ResultPath::record);
}

}

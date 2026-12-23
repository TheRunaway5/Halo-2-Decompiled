#pragma once

#include "gameplay/objects/native_tu15_factory_reservation.hpp"

namespace halo2::native_tu15_factory_colors {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::object_stride;
using native_tu15_weapon_reload::row_body;
using native_tu15_weapon_reload::tag_pool;
using native_tu15_factory_reservation::signed_short;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using physics_step_detail::si;

// Read the packed RGB bank's retained extent and start. A projectile with no
// change-color channels only forces publication. Other objects continue with
// their authored overrides and color permutation data from this same frame.
template<class State,class Publish>
bool initialize(State& state,Publish&& publish) {
    Frame frame{state};
    auto& [channels, first_color, definition, unused, stack, base, source, body] = frame.gp;
    auto& flags = frame.flags;
    frame.at(0xc0270u); stack = flags.minus(stack,0x54u,4);
    channels = frame.read(0xc0273u,stack + 0x58u);
    first_color = frame.read(0xc0277u,object_pool);
    definition = frame.read(0xc027du,first_color + object_rows);
    first_color = frame.read(0xc0280u,tag_pool);
    frame.at(0xc0286u); channels = flags.logic(channels & 0xffffu,4);
    frame.at(0xc028bu); channels *= object_stride / 4u;
    // This owner uses the source push ABI. An interrupted write already
    // exposes the decremented stack pointer in the retained TU1.5 body.
    frame.at(0xc028eu); state.push(0xc028eu,body);
    body = frame.read(0xc028fu,definition + channels * 4u + row_body);
    channels = frame.read(0xc0293u,body);
    frame.at(0xc0295u); channels = flags.logic(channels & 0xffffu,4);
    frame.at(0xc029au); channels = flags.shift(channels,4,4);
    definition = frame.read(0xc029du,channels + first_color + row_body);
    first_color = signed_short(frame.read(0xc02a1u,body + 0x126u,2));
    frame.store(0xc02a8u,stack + 0x14u,4,definition);
    definition = signed_short(frame.read(0xc02acu,body + 0x124u,2));
    frame.at(0xc02b3u); channels = 0xaaaaaaabu;
    frame.at(0xc02b8u);
    const auto extent_product = std::uint64_t(channels) * definition;
    channels = std::uint32_t(extent_product);
    definition = std::uint32_t(extent_product >> 32u);
    flags.cf = flags.of = definition != 0;
    frame.at(0xc02bau); channels = definition;
    frame.at(0xc02bcu); channels = flags.right(channels,3,4,false);
    frame.at(0xc02bfu); definition = si(channels) < 0 ? 0xffffffffu : 0u;
    frame.at(0xc02c0u); channels = flags.minus(channels,definition,4);
    frame.at(0xc02c2u); channels = flags.right(channels,1,4,true);
    frame.at(0xc02c4u); definition = flags.logic(0u,4);
    frame.at(0xc02c6u); first_color = flags.plus(first_color,body,4);
    frame.at(0xc02c8u); flags.minus(channels,definition,4);
    frame.store(0xc02cau,stack + 0x20u,4,channels);
    frame.store(0xc02ceu,stack + 8u,4,definition);
    frame.at(0xc02d2u);
    if (si(channels) > 0) return false;

    channels = frame.read(0xc0667u,stack + 0x5cu);
    frame.at(0xc066bu); state.push(0xc066bu,1u);
    frame.at(0xc066du); state.push(0xc066du,channels);
    frame.at(0xc066eu); state.push(0xc066eu,0xc0673u);
    publish(state);
    frame.pop(0xc0673u,edi);
    frame.at(0xc0674u); stack = flags.plus(stack,0x54u,4);
    frame.finish(0xc0677u,12);
    return true;
}

// Function-driven colors can be skipped by the object definition or by an
// empty color bank. Preserve the initialized frame for the existing walk
// when a caller needs to observe a positive continuation.
template<class State>
bool skip_function_colors(State& state) {
    Frame frame{state};
    auto& [channels, table, type, first_color, stack, base, definition, source] = frame.gp;
    auto& flags = frame.flags;
    frame.at(0xc0910u); stack = flags.minus(stack,0x24u,4);
    channels = frame.read(0xc0913u,stack + 0x28u);
    table = frame.read(0xc0917u,object_pool);
    type = frame.read(0xc091du,table + object_rows);
    frame.at(0xc0920u); channels = flags.logic(channels & 0xffffu,4);
    frame.at(0xc0925u); channels *= object_stride / 4u;
    channels = frame.read(0xc0928u,type + channels * 4u + row_body);
    table = frame.read(0xc092cu,channels);
    type = frame.read(0xc092eu,tag_pool);
    frame.at(0xc0934u); table = flags.logic(table & 0xffffu,4);
    frame.at(0xc093au); table = flags.shift(table,4,4);
    frame.push(0xc093du,definition);
    definition = frame.read(0xc093eu,table + type + row_body);
    state.set(edx,frame.read(0xc0942u,definition + 0x1cu,1),1);
    frame.at(0xc0945u); state.set(ecx,flags.logic(0u,1),1);
    frame.at(0xc0947u); flags.logic(type & 1u,1);
    frame.store(0xc094au,stack + 0x24u,4,definition);
    frame.at(0xc094eu);
    if (flags.zf) {
        frame.at(0xc0b4bu); state.set(eax,table,1);
        frame.pop(0xc0b4du,esi);
        frame.at(0xc0b4eu); stack = flags.plus(stack,0x24u,4);
        frame.finish(0xc0b51u,4);
        return true;
    }

    type = signed_short(frame.read(0xc0954u,channels + 0x124u,2));
    frame.push(0xc095bu,first_color);
    first_color = signed_short(frame.read(0xc095cu,channels + 0x126u,2));
    frame.at(0xc0963u); first_color = flags.plus(first_color,channels,4);
    frame.at(0xc0965u); channels = 0xaaaaaaabu;
    frame.at(0xc096au);
    const auto extent_product = std::uint64_t(channels) * type;
    channels = std::uint32_t(extent_product);
    type = std::uint32_t(extent_product >> 32u);
    flags.cf = flags.of = type != 0;
    frame.at(0xc096cu); channels = type;
    frame.at(0xc096eu); channels = flags.right(channels,3,4,false);
    frame.at(0xc0971u); type = si(channels) < 0 ? 0xffffffffu : 0u;
    frame.at(0xc0972u); channels = flags.minus(channels,type,4);
    frame.at(0xc0974u); channels = flags.right(channels,1,4,true);
    frame.at(0xc0976u); type = flags.logic(0u,4);
    frame.at(0xc0978u); flags.minus(channels,type,4);
    frame.at(0xc097au);
    if (si(channels) > 0) return false;
    frame.pop(0xc0b41u,ebx);
    frame.at(0xc0b42u); state.set(eax,table,1);
    frame.pop(0xc0b44u,esi);
    frame.at(0xc0b45u); stack = flags.plus(stack,0x24u,4);
    frame.finish(0xc0b48u,4);
    return true;
}

}

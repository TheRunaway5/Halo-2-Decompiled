#pragma once

#include "gameplay/objects/native_tu15_factory_reservation.hpp"

namespace halo2::native_tu15_factory_attachments {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::object_stride;
using native_tu15_weapon_reload::row_body;
using native_tu15_weapon_reload::tag_pool;
using native_tu15_factory_reservation::none;
using native_tu15_factory_reservation::signed_short;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using physics_step_detail::r;
using physics_step_detail::si;
using physics_step_detail::w;

template<class State>
void classify(Frame<State>& frame,std::uint32_t group) {
    auto& flags = frame.flags;
    const auto destination = frame.gp[4] + 0x10u;
    const auto test = [&](std::uint32_t pc,std::uint32_t tag,std::uint32_t branch) {
        frame.at(pc); flags.minus(group,tag,4);
        frame.at(branch);
        return flags.zf;
    };
    constexpr auto lens = 0x6c656e73u, light = 0x6c696768u, sound = 0x6c736e64u,
        detail = 0x7464746cu, geometry = 0x4d475332u, contrail = 0x636f6e74u, effect = 0x65666665u;
    frame.at(0xc0d5cu); flags.minus(group,lens,4);
    frame.at(0xc0d62u);
    if (group > lens) {
        if (test(0xc0d92u,light,0xc0d98u)) {
            frame.store(0xc0dbeu,destination,4,0u);
        } else if (test(0xc0d9au,sound,0xc0da0u)) {
            frame.store(0xc0db4u,destination,4,1u);
            frame.at(0xc0dbcu);
        } else if (test(0xc0da2u,detail,0xc0da8u)) {
            frame.store(0xc0daau,destination,4,5u);
            frame.at(0xc0db2u);
        }
        return;
    }
    frame.at(0xc0d64u);
    if (group == lens || test(0xc0d66u,geometry,0xc0d6cu)) {
        frame.store(0xc0daau,destination,4,5u);
        frame.at(0xc0db2u);
    } else if (test(0xc0d6eu,contrail,0xc0d74u)) {
        frame.store(0xc0d88u,destination,4,3u);
        frame.at(0xc0d90u);
    } else if (test(0xc0d76u,effect,0xc0d7cu)) {
        frame.store(0xc0d7eu,destination,4,2u);
        frame.at(0xc0d86u);
    }
}

template<class State,class Route,class Light,class Sound,class Effect,class Trail>
void create(State& state,Route&& route,Light&& light,Sound&& sound,Effect&& effect,Trail&& trail) {
    Frame frame{state};
    auto& [result, row, kind, definition, stack, index, data, object] = frame.gp;
    auto& flags = frame.flags;
    const auto publish_presence = [&](std::uint32_t compare,std::uint32_t branch,
                                      std::uint32_t load,std::uint32_t store,std::uint32_t resume,
                                      std::uint32_t mask) {
        frame.at(compare); flags.minus(result,none,4);
        frame.at(branch);
        if (result == none) return;
        row = frame.read(load,stack + 0x18u);
        frame.at(store);
        const auto updated = flags.logic(r(state.memory,row + 4u,4) | mask,4);
        w(state.memory,state.observe,store,row + 4u,4,updated);
        frame.at(resume);
    };

    frame.at(0xc0cd0u); stack = flags.minus(stack,0x14u,4);
    result = frame.read(0xc0cd3u,stack + 0x18u);
    row = frame.read(0xc0cd7u,object_pool);
    kind = frame.read(0xc0cddu,row + object_rows);
    frame.at(0xc0ce0u); result = flags.logic(result & 0xffffu,4);
    frame.at(0xc0ce5u); result *= object_stride / 4u;
    row = frame.read(0xc0ce8u,kind + result * 4u + row_body);
    result = frame.read(0xc0cecu,row);
    kind = frame.read(0xc0ceeu,tag_pool);
    frame.at(0xc0cf4u); result = flags.logic(result & 0xffffu,4);
    frame.at(0xc0cf9u); result = flags.shift(result,4,4);
    frame.push(0xc0cfcu,definition);
    definition = frame.read(0xc0cfdu,result + kind + row_body);
    result = frame.read(0xc0d01u,definition + 0x94u);
    frame.push(0xc0d07u,index);
    frame.at(0xc0d08u); index = flags.logic(0u,4);
    frame.at(0xc0d0au); flags.minus(result,index,4);
    frame.store(0xc0d0cu,stack + 0x10u,4,row);
    frame.store(0xc0d10u,stack + 0x14u,4,definition);
    frame.at(0xc0d14u);
    if (si(result) > 0) {
        kind = signed_short(frame.read(0xc0d1au,row + 0x11eu,2));
        frame.at(0xc0d21u); kind = flags.plus(kind,row,4);
        frame.at(0xc0d23u); flags.minus(result,index,4);
        frame.store(0xc0d25u,stack + 0x18u,4,kind);
        frame.at(0xc0d29u);
        if (si(result) > 0) {
            frame.push(0xc0d2fu,data);
            frame.store(0xc0d30u,stack + 0x10u,4,index);
            frame.push(0xc0d34u,object);
            frame.at(0xc0d35u);
            do {
                data = frame.read(0xc0d40u,stack + 0x14u);
                row = frame.read(0xc0d44u,definition + 0x98u);
                frame.at(0xc0d4au); row = flags.plus(row,data,4);
                data = frame.read(0xc0d4cu,row + 4u);
                frame.at(0xc0d4fu); result = flags.logic(none,4);
                frame.at(0xc0d52u); flags.minus(data,result,4);
                frame.store(0xc0d54u,stack + 0x10u,4,result);
                frame.at(0xc0d58u);
                if (data != none) {
                    kind = frame.read(0xc0d5au,row);
                    classify(frame,kind);
                }
                kind = signed_short(frame.read(0xc0dc6u,stack + 0x10u,2));
                frame.at(0xc0dcbu); flags.minus(kind,3u,4);
                frame.at(0xc0dceu);
                if (kind <= 3u) {
                    const auto target = route(state,frame.read(0xc0dd0u,0xc0e78u + kind * 4u));
                    switch (target) {
                    case 0xc0dd7u:
                        kind = frame.read(0xc0dd7u,stack + 0x28u);
                        frame.at(0xc0ddbu); result = flags.logic(0u,4);
                        state.set(eax,frame.read(0xc0dddu,row + 0xcu,2),2);
                        row = frame.read(0xc0de1u,row + 0x10u);
                        frame.push(0xc0de4u,result); frame.push(0xc0de5u,row);
                        frame.push(0xc0de6u,index); frame.push(0xc0de7u,kind); frame.push(0xc0de8u,data);
                        frame.child(0xc0de9u,0xc0deeu,light);
                        publish_presence(0xc0deeu,0xc0df1u,0xc0df3u,0xc0df7u,0xc0dfbu,0x10u);
                        break;
                    case 0xc0dfdu:
                        result = frame.read(0xc0dfdu,row + 0x10u);
                        object = frame.read(0xc0e00u,stack + 0x28u);
                        frame.push(0xc0e04u,result); frame.push(0xc0e05u,index);
                        frame.child(0xc0e06u,0xc0e0bu,sound);
                        publish_presence(0xc0e0bu,0xc0e0eu,0xc0e10u,0xc0e14u,0xc0e18u,0x20u);
                        break;
                    case 0xc0e1au:
                        result = frame.read(0xc0e1au,row + 0x14u);
                        frame.at(0xc0e1du); kind = flags.logic(0u,4);
                        state.set(edx,frame.read(0xc0e1fu,row + 0xcu,2),2);
                        row = frame.read(0xc0e23u,row + 0x10u);
                        frame.push(0xc0e26u,kind);
                        kind = frame.read(0xc0e27u,stack + 0x2cu);
                        frame.push(0xc0e2bu,result); frame.push(0xc0e2cu,row); frame.push(0xc0e2du,data);
                        frame.child(0xc0e2eu,0xc0e33u,effect);
                        frame.at(0xc0e33u);
                        break;
                    case 0xc0e35u:
                        definition = frame.read(0xc0e35u,stack + 0x28u);
                        frame.push(0xc0e39u,data);
                        frame.at(0xc0e3au); object = index;
                        frame.child(0xc0e3cu,0xc0e41u,trail);
                        definition = frame.read(0xc0e41u,stack + 0x1cu);
                        break;
                    default: throw std::runtime_error("Invalid original local jump target");
                    }
                }
                data = frame.read(0xc0e45u,stack + 0x20u);
                state.set(edx,frame.read(0xc0e49u,stack + 0x10u,1),1);
                row = frame.read(0xc0e4du,stack + 0x14u);
                frame.store(0xc0e51u,data + index * 8u,1,kind);
                frame.store(0xc0e54u,data + index * 8u + 4u,4,result);
                result = frame.read(0xc0e58u,definition + 0x94u);
                frame.at(0xc0e5eu); index = flags.increment(index,4,false);
                frame.at(0xc0e5fu); row = flags.plus(row,0x18u,4);
                frame.at(0xc0e62u); flags.minus(index,result,4);
                frame.store(0xc0e64u,stack + 0x14u,4,row);
                frame.at(0xc0e68u);
            } while (si(index) < si(result));
            frame.pop(0xc0e6eu,edi); frame.pop(0xc0e6fu,esi);
        }
    }
    frame.pop(0xc0e70u,ebp); frame.pop(0xc0e71u,ebx);
    frame.at(0xc0e72u); stack = flags.plus(stack,0x14u,4);
    frame.finish(0xc0e75u,4);
}

}

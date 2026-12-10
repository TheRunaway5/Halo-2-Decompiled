#pragma once

#include "gameplay/objects/native_tu15_factory_reservation.hpp"

namespace halo2::native_tu15_factory_contrail {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::object_stride;
using native_tu15_weapon_reload::row_body;
using native_tu15_weapon_reload::tag_pool;
using native_tu15_factory_reservation::none;
using native_tu15_factory_reservation::signed_short;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using physics_step_detail::r;
using physics_step_detail::si;
using physics_step_detail::w;

template<class State>
void advance_profile(State& state) {
    Frame frame{state};
    auto& [row, table, data, unused, stack, count, definition, profile] = frame.gp;
    auto& flags = frame.flags;
    table = frame.read(0x17ee10u,row + 4u);
    data = frame.read(0x17ee13u,tag_pool);
    frame.at(0x17ee19u); state.xmm[0] = _mm_setzero_ps();
    frame.at(0x17ee1cu); table = flags.logic(table & 0xffffu,4);
    frame.at(0x17ee22u); table = flags.shift(table,4,4);
    frame.push(0x17ee25u,definition);
    definition = frame.read(0x17ee26u,table + data + row_body);
    frame.store(0x17ee2au,row + 0x28u,4,0);
    table = frame.read(0x17ee2fu,definition + 0x34u);
    frame.at(0x17ee32u); flags.minus(table,none,4);
    frame.at(0x17ee35u);
    if (table == none) {
        frame.store(0x17eebbu,row + 0x1au,2,0);
        frame.store(0x17eec1u,row + 0x18u,2,0);
        frame.pop(0x17eec7u,esi);
        frame.finish(0x17eec8u,0);
        return;
    }

    frame.at(0x17ee3bu); table = flags.logic(table & 0xffffu,4);
    frame.at(0x17ee41u); table = flags.shift(table,4,4);
    table = frame.read(0x17ee44u,table + data + row_body);
    frame.at(0x17ee48u);
    const auto next = flags.increment(r(state.memory,row + 0x1au,2),2,false);
    w(state.memory,state.observe,0x17ee48u,row + 0x1au,2,next);
    state.set(edx,frame.read(0x17ee4cu,row + 0x18u,2),2);
    frame.at(0x17ee50u); flags.logic(data,2);
    frame.push(0x17ee53u,profile);
    state.set(edi,frame.read(0x17ee54u,row + 0x1au,2),2);
    frame.at(0x17ee58u);
    if (!flags.sf) {
        frame.push(0x17ee5au,count);
        count = frame.read(0x17ee5bu,table + 0x3cu);
        frame.at(0x17ee5eu); data = signed_short(data);
        frame.at(0x17ee61u); flags.minus(data,count,4);
        frame.pop(0x17ee63u,ebp);
        frame.at(0x17ee64u);
        if (flags.sf != flags.of) {
            frame.at(0x17ee66u); flags.logic(profile,2);
            frame.at(0x17ee69u);
            if (!flags.sf) {
                table = frame.read(0x17ee6bu,table + 0x40u);
                frame.at(0x17ee6eu); data = flags.product(data,0x3cu);
                flags.minus(profile,frame.read(0x17ee71u,data + table + 0x22u,2),2);
                frame.at(0x17ee76u);
                if (flags.sf != flags.of) {
                    frame.pop(0x17eeb8u,edi); frame.pop(0x17eeb9u,esi);
                    frame.finish(0x17eebau,0);
                    return;
                }
            }
        }
    }

    // A completed or invalid profile chooses another profile from its
    // authored range with the retained game random stream.
    profile = frame.read(0x17ee78u,0x4f3cd8u);
    table = frame.read(0x17ee7eu,profile + 4u);
    state.set(edx,frame.read(0x17ee81u,definition + 0x38u,2),2);
    frame.at(0x17ee85u); table = flags.product(table,0x19660du);
    state.set(esi,frame.read(0x17ee8bu,definition + 0x3au,2),2);
    frame.at(0x17ee8fu); state.set(esi,flags.plus(definition,data,2),2);
    frame.at(0x17ee92u); table = flags.plus(table,0x3c6ef35fu,4);
    frame.store(0x17ee98u,profile + 4u,4,table);
    frame.at(0x17ee9bu); definition = signed_short(definition);
    frame.at(0x17ee9eu); profile = signed_short(data);
    frame.at(0x17eea1u); definition = flags.minus(definition,profile,4);
    frame.at(0x17eea3u); table = flags.right(table,16,4,false);
    frame.at(0x17eea6u); definition = flags.product(definition,table);
    frame.at(0x17eea9u); definition = flags.right(definition,16,4,false);
    frame.at(0x17eeacu); definition = flags.plus(definition,data,4);
    frame.store(0x17eeaeu,row + 0x18u,2,definition);
    frame.store(0x17eeb2u,row + 0x1au,2,0);
    frame.pop(0x17eeb8u,edi); frame.pop(0x17eeb9u,esi);
    frame.finish(0x17eebau,0);
}

template<class State,class Allocate,class Profile,class Function,class Reset>
void create(State& state,Allocate&& allocate,Profile&& profile,Function&& function,Reset&& reset) {
    Frame frame{state};
    auto& [result, table, data, object, stack, tag, contrail, attachment] = frame.gp;
    auto& flags = frame.flags;
    frame.push(0x17e940u,tag);
    tag = frame.read(0x17e941u,stack + 8u);
    frame.at(0x17e945u); result = flags.logic(none,4);
    frame.at(0x17e948u); flags.minus(tag,none,4);
    frame.at(0x17e94bu);
    if (tag != none) {
        data = frame.read(0x17e951u,tag_pool);
        frame.at(0x17e957u); table = tag;
        frame.at(0x17e959u); table = flags.logic(table & 0xffffu,4);
        frame.at(0x17e95fu); table = flags.shift(table,4,4);
        table = frame.read(0x17e962u,table + data + row_body);
        flags.minus(frame.read(0x17e966u,table + 0x34u),none,4);
        frame.at(0x17e96au);
        if (!flags.zf) {
            data = frame.read(0x17e970u,0x4f7214u);
            frame.child(0x17e976u,0x17e97bu,allocate);
            frame.at(0x17e97bu); flags.minus(result,none,4);
            frame.store(0x17e97eu,stack + 8u,4,result);
            frame.at(0x17e982u);
            if (result != none) {
                table = frame.read(0x17e988u,data + object_rows);
                frame.at(0x17e98bu); result = flags.logic(result & 0xffffu,4);
                frame.at(0x17e990u); result *= 9u;
                frame.push(0x17e993u,contrail);
                frame.at(0x17e994u); contrail = table + result * 8u;
                frame.at(0x17e997u); result = object;
                frame.at(0x17e999u); result = flags.logic(result & 0xffffu,4);
                frame.at(0x17e99eu); data = result * (object_stride / 4u);
                result = frame.read(0x17e9a1u,object_pool);
                table = frame.read(0x17e9a6u,result + object_rows);
                data = frame.read(0x17e9a9u,table + data * 4u + row_body);
                result = frame.read(0x17e9adu,data);
                table = frame.read(0x17e9afu,tag_pool);
                frame.at(0x17e9b5u); result = flags.logic(result & 0xffffu,4);
                frame.at(0x17e9bau); result = flags.shift(result,4,4);
                data = frame.read(0x17e9bdu,result + table + row_body);
                table = frame.read(0x17e9c1u,data + 0x98u);
                frame.at(0x17e9c7u); result = signed_short(attachment);
                frame.at(0x17e9cau); result *= 3u;
                frame.at(0x17e9cdu); result = table + result * 8u;
                frame.store(0x17e9d0u,contrail + 2u,2,0);
                frame.store(0x17e9d6u,contrail + 4u,4,tag);
                frame.store(0x17e9d9u,contrail + 8u,4,object);
                frame.store(0x17e9dcu,contrail + 0xcu,2,attachment);
                data = frame.read(0x17e9e0u,result + 0x10u);
                frame.at(0x17e9e3u); result = contrail;
                frame.store(0x17e9e5u,contrail + 0x10u,4,data);
                frame.store(0x17e9e8u,contrail + 0x18u,2,none);
                frame.child(0x17e9eeu,0x17e9f3u,profile);

                frame.at(0x17e9f3u); state.xmm[0] = _mm_setzero_ps();
                frame.store(0x17e9f6u,contrail + 0x1cu,4,0);
                frame.store(0x17e9fbu,contrail + 0x20u,4,0);
                frame.at(0x17ea00u); table = contrail + 0x38u;
                frame.at(0x17ea03u); result = contrail + 0x30u;
                frame.at(0x17ea06u); data = 4;
                frame.at(0x17ea0bu);
                do {
                    frame.store(0x17ea10u,result,2,0);
                    frame.store(0x17ea15u,table,4,none);
                    frame.at(0x17ea1bu); result = flags.plus(result,2,4);
                    frame.at(0x17ea1eu); table = flags.plus(table,4,4);
                    frame.at(0x17ea21u); data = flags.increment(data,4,true);
                    frame.at(0x17ea22u);
                } while (data);

                table = frame.read(0x17ea24u,contrail + 0x10u);
                data = frame.read(0x17ea27u,contrail + 8u);
                frame.at(0x17ea2au); result = contrail + 0x14u;
                frame.push(0x17ea2du,result); frame.push(0x17ea2eu,table); frame.push(0x17ea2fu,data);
                frame.child(0x17ea30u,0x17ea35u,function);
                frame.at(0x17ea35u); flags.logic(result,1);
                frame.at(0x17ea37u);
                if (!flags.zf) {
                    frame.at(0x17ea39u);
                    const auto active = flags.logic(r(state.memory,contrail + 2u,1) | 1u,1);
                    w(state.memory,state.observe,0x17ea39u,contrail + 2u,1,active);
                    contrail = frame.read(0x17ea3du,stack + 0xcu);
                    frame.push(0x17ea41u,1u); frame.push(0x17ea43u,1u);
                    frame.at(0x17ea45u); result = contrail;
                    frame.child(0x17ea47u,0x17ea4cu,reset);
                    frame.at(0x17ea4cu); result = contrail;
                    frame.pop(0x17ea4eu,esi); frame.pop(0x17ea4fu,ebp);
                    frame.finish(0x17ea50u,4);
                    return;
                }
                result = frame.read(0x17ea53u,stack + 0xcu);
                frame.pop(0x17ea57u,esi);
            }
        }
    }
    frame.pop(0x17ea58u,ebp);
    frame.finish(0x17ea59u,4);
}

}

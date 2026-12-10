#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_factory_reservation {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::row_body;
using native_tu15_weapon_reload::tag_pool;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;

inline constexpr std::uint32_t type_table = 0x474b90u, none = 0xffffffffu;
inline constexpr unsigned type_count = 13u, type_chain = 0x84u, validate_slot = 0x28u;

inline std::uint32_t signed_short(std::uint32_t value) {
    return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
}

// Resolve the definition's group through the live object type descriptors.
template<class State>
void definition_type(State& state) {
    Frame frame{state};
    auto& [type, group, missing, unused, stack, base, descriptor, end] = frame.gp;
    auto& flags = frame.flags;
    type = signed_short(frame.read(0x10d950u,stack + 4u,2));
    group = frame.read(0x10d955u,tag_pool);
    frame.at(0x10d95bu); type = flags.shift(type,4,4);
    group = frame.read(0x10d95eu,type + group);
    frame.push(0x10d961u,descriptor);
    frame.at(0x10d962u); missing = flags.logic(none,4);
    frame.at(0x10d965u); type = flags.logic(0u,4);
    frame.at(0x10d967u);
    do {
        descriptor = frame.read(0x10d970u,type_table + type * 4u);
        flags.minus(frame.read(0x10d977u,descriptor + 4u),group,4);
        frame.at(0x10d97au);
        if (flags.zf) break;
        frame.at(0x10d97cu); type = flags.increment(type,4,false);
        frame.at(0x10d97du); flags.minus(type,type_count,4);
        frame.at(0x10d980u);
        if (type >= type_count) {
            frame.at(0x10d982u); type = missing;
            break;
        }
    } while (true);
    frame.pop(0x10d984u,esi);
    frame.finish(0x10d985u,4);
}

template<class State, class Resolve, class Invoke>
void validate_placement(State& state, Resolve&& resolve, Invoke&& invoke) {
    Frame frame{state};
    auto& [layer, entry, scratch, placement, stack, base, index, descriptor] = frame.gp;
    auto& flags = frame.flags;
    layer = frame.read(0x10daf0u,placement);
    frame.push(0x10daf2u,index);
    frame.push(0x10daf3u,descriptor);
    frame.push(0x10daf4u,layer);
    frame.child(0x10daf5u,0x10dafau,resolve);
    descriptor = frame.read(0x10dafau,type_table + layer * 4u);
    entry = frame.read(0x10db01u,descriptor + type_chain);
    frame.at(0x10db07u); layer = descriptor + type_chain;
    frame.at(0x10db0du); index = flags.logic(0u,4);
    frame.at(0x10db0fu); flags.logic(entry,4);
    frame.at(0x10db11u);
    if (entry != 0) {
        do {
            layer = frame.read(0x10db13u,layer);
            layer = frame.read(0x10db15u,layer + validate_slot);
            frame.at(0x10db18u); flags.logic(layer,4);
            frame.at(0x10db1au);
            if (layer != 0) {
                frame.push(0x10db1cu,placement);
                frame.child(0x10db1du,0x10db1fu,[&](State& active) { invoke(active,layer,0x10db1du); });
            }
            frame.at(0x10db1fu); index = flags.increment(index,4,false);
            frame.at(0x10db20u); entry = signed_short(index);
            frame.at(0x10db23u); layer = descriptor + type_chain + entry * 4u;
            flags.minus(frame.read(0x10db2au,layer),0u,4);
            frame.at(0x10db2du);
        } while (!flags.zf);
    }
    frame.pop(0x10db2fu,edi);
    frame.pop(0x10db30u,esi);
    frame.finish(0x10db31u,0);
}

enum class Reservation { missing_definition, allocation_refused, allocated };

// Prepare the real factory frame and reserve the actual datum and body.
// The three outcomes retain the stack shape expected by their continuations.
template<class State, class Validate, class Pressure, class Allocate>
Reservation reserve_object(State& state, Validate&& validate, Pressure&& pressure, Allocate&& allocate) {
    Frame frame{state};
    auto& [definition, kind, instances, validation, stack, request, descriptor, unused] = frame.gp;
    auto& flags = frame.flags;
    constexpr unsigned local_bytes = 0xb8u, request_arg = 0xc4u;
    constexpr unsigned result_slot = 0xcu, failure_slot = 0x13u, definition_slot = 0x18u;
    constexpr unsigned model_slot = 0x18u, allocation_slot = 0x10u;
    frame.at(0xb9b70u); stack = flags.minus(stack,local_bytes,4);
    frame.push(0xb9b76u,validation);
    frame.push(0xb9b77u,request);
    request = frame.read(0xb9b78u,stack + request_arg);
    flags.logic(frame.read(0xb9b7fu,request + 0x18u,1) & 0x10u,1);
    frame.store(0xb9b83u,stack + result_slot,4,none);
    frame.store(0xb9b8bu,stack + failure_slot,1,0);
    frame.at(0xb9b90u);
    if (flags.zf) {
        flags.minus(frame.read(0xb9b92u,request),none,4);
        frame.at(0xb9b96u);
        if (flags.zf) return Reservation::missing_definition;
        frame.at(0xb9b9cu); validation = request;
        frame.child(0xb9b9eu,0xb9ba3u,validate);
    }
    definition = frame.read(0xb9ba3u,request);
    frame.at(0xb9ba6u); flags.minus(definition,none,4);
    frame.at(0xb9ba9u);
    if (flags.zf) return Reservation::missing_definition;
    instances = frame.read(0xb9bafu,tag_pool);
    frame.at(0xb9bb5u); definition = flags.logic(definition & 0xffffu,4);
    frame.at(0xb9bbau); definition = flags.shift(definition,4,4);
    definition = frame.read(0xb9bbdu,definition + instances + row_body);
    kind = signed_short(frame.read(0xb9bc1u,definition,2));
    frame.store(0xb9bc4u,stack + definition_slot,4,definition);
    definition = frame.read(0xb9bc8u,definition + 0x38u);
    frame.at(0xb9bcbu); flags.minus(definition,none,4);
    frame.push(0xb9bceu,descriptor);
    descriptor = frame.read(0xb9bcfu,type_table + kind * 4u);
    frame.store(0xb9bd6u,stack + model_slot,4,0);
    frame.at(0xb9bdeu);
    if (!flags.zf) {
        frame.at(0xb9be0u); definition = flags.logic(definition & 0xffffu,4);
        frame.at(0xb9be5u); definition = flags.shift(definition,4,4);
        definition = frame.read(0xb9be8u,definition + instances + row_body);
        frame.store(0xb9becu,stack + model_slot,4,definition);
    }
    frame.at(0xb9bf0u); instances = 1u;
    frame.at(0xb9bf5u); instances = flags.shift(instances,kind & 0xffu,4);
    frame.at(0xb9bf7u); flags.logic(instances & 0x1883u,4);
    frame.at(0xb9bfdu);
    if (!flags.zf) frame.child(0xb9bffu,0xb9c04u,pressure);
    frame.at(0xb9c04u); definition = flags.logic(0u,4);
    state.set(eax,frame.read(0xb9c06u,descriptor + 8u,2),2);
    frame.push(0xb9c0au,definition);
    frame.child(0xb9c0bu,0xb9c10u,allocate);
    frame.at(0xb9c10u); flags.minus(definition,none,4);
    frame.store(0xb9c13u,stack + allocation_slot,4,definition);
    frame.at(0xb9c17u);
    return flags.zf ? Reservation::allocation_refused : Reservation::allocated;
}

}

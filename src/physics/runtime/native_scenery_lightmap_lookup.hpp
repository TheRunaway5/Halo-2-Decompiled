#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_scenery_lightmap_lookup {

// 10F960 walks the active scenery lightmap's 12-byte identity rows. The
// authored source byte controls whether the origin BSP participates in the
// match. Preserve the ordered identity, checksum and scratch accesses.
template<bool Literal, class State>
void find(State &state) {
    using Port = native_object_tick_detail::boundary::Port<State,true,Literal>;
    Port port{state,nullptr,nullptr,{}};
    constexpr auto none = 0xffffffffu;
    auto &flags = state.flags;
    auto &g = state.gp;
    auto &result = g[0], &group = g[1], &count = g[2], &match = g[3];
    auto &stack = g[4], &identifier = g[5], &row = g[6], &unique = g[7];
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        port.at(pc);
        native_crt_stack::push(state,pc,value);
    };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned size=4) {
        return port.read(pc,address,size);
    };
    const auto test = [&](std::uint32_t pc, std::uint32_t value, unsigned size=4) {
        port.at(pc);
        flags.logic(value,size);
    };
    const auto finish = [&](bool exhausted) {
        identifier = port.pop(exhausted ? 0x10fa1au : 0x10fa28u);
        port.at(exhausted ? 0x10fa1bu : 0x10fa29u);
        stack = flags.plus(stack,8u,4);
        port.ret(exhausted ? 0x10fa1eu : 0x10fa2cu,8u);
    };

    group = read(0x10f960u,0x4ecc14u);
    port.at(0x10f966u); stack = flags.minus(stack,8u,4);
    port.at(0x10f969u); result = flags.logic(none,4);
    test(0x10f96cu,group);
    push(0x10f96eu,identifier);
    identifier = read(0x10f96fu,stack+16u);
    port.at(0x10f973u);
    if (flags.zf) { finish(false); return; }
    count = read(0x10f979u,group+0x80u);
    test(0x10f97fu,count);
    port.at(0x10f981u);
    if (flags.zf || flags.sf!=flags.of) { finish(false); return; }
    group = read(0x10f987u,group+0x84u);
    count = read(0x10f98du,group+0x58u);
    test(0x10f990u,count);
    port.store(0x10f992u,stack+4u,4,0);
    port.store(0x10f99au,stack+8u,4,count);
    port.at(0x10f99eu);
    if (flags.zf || flags.sf!=flags.of) { finish(false); return; }

    state.set(2,read(0x10f9a4u,identifier+6u,1),1);
    state.set(0,read(0x10f9a7u,identifier+7u,1),1);
    push(0x10f9aau,row);
    row = read(0x10f9abu,group+0x5cu);
    push(0x10f9aeu,unique);
    unique = read(0x10f9afu,identifier);
    port.store(0x10f9b2u,stack+0x18u,1,count&255u);
    push(0x10f9b6u,match);
    port.at(0x10f9b7u);
    for (;;) {
        state.set(3,read(0x10f9c0u,row+6u,1),1);
        state.set(1,read(0x10f9c3u,stack+0x1cu,1),1);
        state.set(2,read(0x10f9c7u,row+7u,1),1);
        port.at(0x10f9cau); flags.minus(match&255u,group&255u,1);
        port.at(0x10f9ccu); state.set(1,flags.zf,1);
        port.at(0x10f9cfu); flags.minus(count&255u,result&255u,1);
        port.at(0x10f9d1u); state.set(3,flags.zf,1);
        port.at(0x10f9d4u); state.set(1,flags.logic(group&match,1),1);
        flags.minus(read(0x10f9d6u,row),unique,4);
        port.at(0x10f9d8u); state.set(3,flags.zf,1);
        port.at(0x10f9dbu); state.set(1,flags.logic(group&match,1),1);
        port.at(0x10f9ddu); state.set(1,flags.logic(group&1u,1),1);
        port.at(0x10f9e0u);
        if (!flags.zf) {
            test(0x10f9e2u,count&255u,1);
            port.at(0x10f9e4u);
            if (flags.zf) {
                state.set(2,read(0x10f9e6u,row+4u,2),2);
                flags.minus(count&0xffffu,read(0x10f9eau,identifier+4u,2),2);
                port.at(0x10f9eeu); state.set(2,flags.zf,1);
                port.at(0x10f9f1u); state.set(1,flags.logic(group&count,1),1);
            }
            test(0x10f9f3u,group&255u,1);
            port.at(0x10f9f5u);
            if (!flags.zf) {
                group = read(0x10f9f7u,stack+32u);
                flags.minus(read(0x10f9fbu,row+8u),group,4);
                port.at(0x10f9feu);
                if (flags.zf) {
                    result = read(0x10fa21u,stack+16u);
                    match = port.pop(0x10fa25u);
                    unique = port.pop(0x10fa26u);
                    row = port.pop(0x10fa27u);
                    finish(false);
                    return;
                }
            }
        }
        group = read(0x10fa00u,stack+16u);
        count = read(0x10fa04u,stack+20u);
        port.at(0x10fa08u); group = flags.increment(group,4,false);
        port.at(0x10fa09u); row = flags.plus(row,12u,4);
        port.at(0x10fa0cu); flags.minus(group,count,4);
        port.store(0x10fa0eu,stack+16u,4,group);
        port.at(0x10fa12u);
        if (flags.sf==flags.of) break;
    }
    match = port.pop(0x10fa14u);
    unique = port.pop(0x10fa15u);
    row = port.pop(0x10fa16u);
    port.at(0x10fa17u); result = flags.logic(none,4);
    finish(true);
}

} // namespace halo2::native_scenery_lightmap_lookup

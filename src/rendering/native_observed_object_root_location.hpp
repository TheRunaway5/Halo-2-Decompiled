#pragma once

#include "halo2/detail/native_object_root_location.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_observed_object_root_location {

template<bool Literal,class State>
void run(State &state, const std::uint32_t &object, const std::uint32_t &destination) {
    namespace layout=halo2::native_object_root_location;
    using Port=native_object_tick_detail::boundary::Port<State,true,Literal>;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    Port frame(state,nullptr,nullptr,{});
    auto &gp=state.gp;
    auto &flags=state.flags;
    const auto push=[&](std::uint32_t pc,unsigned reg) {
        frame.at(pc);
        native_crt_stack::push(state,pc,gp[reg]);
    };
    const auto read=[&](std::uint32_t pc,std::uint32_t address) {
        return frame.read(pc,address,4u);
    };

    frame.at(0xbc330u);
    gp[edx]=flags.logic(layout::none,4u);
    frame.at(0xbc333u);
    flags.minus(object,layout::none,4u);
    push(0xbc336u,edi);
    gp[edi]=read(0xbc337u,layout::pool);
    frame.at(0xbc33du);
    if (!flags.zf) {
        push(0xbc33fu,esi);
        gp[esi]=read(0xbc340u,gp[edi]+layout::rows_offset);
        layout::find_root(object,[&](std::uint32_t handle) {
            frame.at(0xbc343u);
            gp[edx]=handle;
            frame.at(0xbc345u);
            gp[ecx]=flags.logic(layout::index(gp[ecx]),4u);
            frame.at(0xbc34bu);
            gp[ecx]*=layout::row_stride/4u;
            gp[ecx]=read(0xbc34eu,gp[esi]+gp[ecx]*4u+layout::object_offset);
            gp[ecx]=read(0xbc352u,gp[ecx]+layout::parent_offset);
            frame.at(0xbc355u);
            flags.minus(gp[ecx],layout::none,4u);
            frame.at(0xbc358u);
            return gp[ecx];
        });
        gp[esi]=frame.pop(0xbc35au);
    }
    gp[ecx]=read(0xbc35bu,gp[edi]+layout::rows_offset);
    frame.at(0xbc35eu);
    gp[edx]=flags.logic(layout::index(gp[edx]),4u);
    frame.at(0xbc364u);
    gp[edx]*=layout::row_stride/4u;
    gp[edx]=read(0xbc367u,gp[ecx]+gp[edx]*4u+layout::object_offset);
    gp[ecx]=read(0xbc36bu,gp[edx]+layout::location_offset);
    frame.store(0xbc36eu,destination,4u,gp[ecx]);
    gp[edx]=read(0xbc370u,gp[edx]+layout::location_offset+4u);
    frame.store(0xbc373u,destination+4u,4u,gp[edx]);
    gp[edi]=frame.pop(0xbc376u);
    frame.ret(0xbc377u,0u);
}

// Retained callers may change a register during instruction callbacks.
// Keep a live reference, including across the first output store.
template<bool Literal,class State>
void run(State &state) {
    run<Literal>(state,state.gp[1],state.gp[0]);
}

} // namespace halo2::native_observed_object_root_location

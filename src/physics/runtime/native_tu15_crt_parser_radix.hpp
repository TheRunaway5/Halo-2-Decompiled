#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Select the integer radix and prefix, then hand off either the argument
// cursor or the collected wide value to the integer conversion stage.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
std::uint32_t collect_parser_integer(State& state, std::uint32_t entry) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc=native_crt_image::Addresses<Image>::crt;
    constexpr auto collect=pc(0x32d7d0u), normalize=pc(0x32d7f8u);
    constexpr std::uint32_t arguments=0x10u;
    constexpr std::uint32_t format_flags=0u-4u, high_flags=format_flags+1u;
    constexpr std::uint32_t radix=0u-0x10u;
    constexpr std::uint32_t prefix=0u-0x18u, prefix_length=0u-0x1cu;
    constexpr std::uint32_t letter_bias=0u-0x2cu;
    Port<State,true,Literal> port{state,nullptr,nullptr,{}};
    auto& g=port.gp;
    auto& flags=port.flags;
    const auto at=[&](std::uint32_t site) { port.at(pc(site)); };
    const auto read=[&](std::uint32_t address,unsigned size=4u) {
        return physics_step_detail::r(state.memory,address,size);
    };
    const auto local=[&](std::uint32_t offset,unsigned size=4u) { return read(g[ebp]+offset,size); };
    const auto write=[&](std::uint32_t site,std::uint32_t offset,std::uint32_t value,unsigned size=4u) {
        physics_step_detail::w(state.memory,state.observe,pc(site),g[ebp]+offset,size,value);
    };
    const auto set_flag=[&](std::uint32_t site,std::uint32_t offset,std::uint32_t mask,unsigned size) {
        at(site);
        auto completed=flags;
        const auto address=g[ebp]+offset;
        const auto value=completed.logic(read(address,size)|mask,size);
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit=[&](const auto& record) {
                flags=completed;
                state.observe(record);
            };
            physics_step_detail::w(state.memory,commit,pc(site),address,size,value);
        } else {
            write(site,offset,value,size);
            flags=completed;
        }
    };

    switch (entry) {
    case pc(0x32d585u):
        set_flag(0x32d585u,format_flags,0x40u,4);
        [[fallthrough]];
    case pc(0x32d589u):
        at(0x32d589u); write(0x32d589u,radix,10u);
        break;
    case pc(0x32d590u):
        break;
    case pc(0x32d760u):
        at(0x32d760u); write(0x32d760u,letter_bias,g[ecx]);
        [[fallthrough]];
    case pc(0x32d763u):
        at(0x32d763u); flags.logic(local(format_flags,1)&0x80u,1);
        at(0x32d767u); write(0x32d767u,radix,16u);
        at(0x32d76eu);
        if (!flags.zf) {
            at(0x32d774u); state.set(eax,local(letter_bias,1),1,0);
            at(0x32d777u); state.set(eax,flags.plus(g[eax],0x51u,1),1,0);
            at(0x32d779u); write(0x32d779u,prefix,'0',1);
            at(0x32d77du); write(0x32d77du,prefix+1u,g[eax],1);
            at(0x32d780u); write(0x32d780u,prefix_length,2);
            at(0x32d787u);
        }
        break;
    case pc(0x32d78cu):
        at(0x32d78cu); flags.logic(local(format_flags,1)&0x80u,1);
        at(0x32d790u); write(0x32d790u,radix,8u);
        at(0x32d797u);
        if (!flags.zf) {
            set_flag(0x32d79du,high_flags,2u,1);
            at(0x32d7a1u);
        }
        break;
    default:
        throw std::runtime_error("Unverified CRT parser radix entry");
    }

    at(0x32d590u); g[ebx]=local(format_flags);
    at(0x32d593u); g[esi]=0x8000u;
    at(0x32d598u); flags.logic(g[esi]&g[ebx],4);
    at(0x32d59au);
    if (flags.zf) return collect;
    at(0x32d5a0u); g[ecx]=local(arguments);
    at(0x32d5a3u); g[eax]=read(g[ecx]);
    at(0x32d5a5u); g[edx]=read(g[ecx]+4u);
    at(0x32d5a8u); g[ecx]=flags.plus(g[ecx],8,4);
    at(0x32d5abu); write(0x32d5abu,arguments,g[ecx]);
    at(0x32d5aeu);
    return normalize;
}

} // namespace halo2::native_tu15_crt_stdio

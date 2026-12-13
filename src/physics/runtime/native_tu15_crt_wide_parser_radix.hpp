#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Finish integer argument preparation for the wide CRT parser. The integer
// stage receives the original word pair in EDX:EAX and the flags in EBX.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
std::uint32_t collect_wide_parser_integer(State& state, std::uint32_t entry) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    constexpr auto normalize = pc(0x32e0f1u);
    constexpr std::uint32_t arguments = 0x10u;
    constexpr std::uint32_t format_flags = 0u-4u;
    constexpr std::uint32_t precision = 0u-8u;
    constexpr std::uint32_t radix = 0u-0x10u;
    constexpr std::uint32_t prefix_length = 0u-0x18u;
    constexpr std::uint32_t prefix = 0u-0x24u;
    constexpr std::uint32_t letter_bias = 0u-0x30u;
    Port<State,true,Literal> port{state,nullptr,nullptr,{}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned size=4u) {
        return physics_step_detail::r(state.memory,address,size);
    };
    const auto local = [&](std::uint32_t offset, unsigned size=4u) { return read(g[ebp]+offset,size); };
    const auto write = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t value, unsigned size=4u) {
        physics_step_detail::w(state.memory,state.observe,pc(site),g[ebp]+offset,size,value);
    };
    const auto modify = [&](std::uint32_t site, std::uint32_t offset, unsigned size, auto compute) {
        at(site);
        auto completed = flags;
        const auto address = g[ebp]+offset;
        const auto value = compute(completed,read(address,size));
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
                flags = completed;
                state.observe(record);
            };
            physics_step_detail::w(state.memory,commit,pc(site),address,size,value);
        } else {
            write(site,offset,value,size);
            flags = completed;
        }
    };

    switch (entry) {
    case pc(0x32de8eu):
        modify(0x32de8eu,format_flags,4,[](auto& f,auto v) { return f.logic(v|0x40u,4); });
        [[fallthrough]];
    case pc(0x32de92u):
        at(0x32de92u); write(0x32de92u,radix,10u);
        break;
    case pc(0x32e01bu):
        at(0x32e01bu); write(0x32e01bu,letter_bias,39u);
        at(0x32e022u);
        break;
    case pc(0x32e052u):
        at(0x32e052u); write(0x32e052u,precision,8u);
        [[fallthrough]];
    case pc(0x32e059u):
        at(0x32e059u); write(0x32e059u,letter_bias,g[ecx]);
        break;
    case pc(0x32e085u):
        at(0x32e085u); flags.logic(local(format_flags,1)&0x80u,1);
        at(0x32e089u); write(0x32e089u,radix,8u);
        at(0x32e090u);
        if (!flags.zf) {
            modify(0x32e096u,format_flags+1u,1,[](auto& f,auto v) { return f.logic(v|2u,1); });
            at(0x32e09au);
        }
        break;
    default:
        throw std::runtime_error("Unverified wide CRT parser radix entry");
    }

    if (entry == pc(0x32e01bu) || entry == pc(0x32e052u) || entry == pc(0x32e059u)) {
        at(0x32e05cu); flags.logic(local(format_flags,1)&0x80u,1);
        at(0x32e060u); write(0x32e060u,radix,16u);
        at(0x32e067u);
        if (!flags.zf) {
            at(0x32e06du); g[eax] = local(letter_bias);
            at(0x32e070u); g[eax] = flags.plus(g[eax],0x51u,4);
            at(0x32e073u); write(0x32e073u,prefix,'0',2);
            at(0x32e079u); write(0x32e079u,prefix+2u,g[eax],2);
            at(0x32e07du); write(0x32e07du,prefix_length,g[edi]);
            at(0x32e080u);
        }
    }

    at(0x32de99u); g[ebx] = local(format_flags);
    at(0x32de9cu); g[esi] = 0x8000u;
    at(0x32dea1u); flags.logic(g[esi]&g[ebx],4);
    at(0x32dea3u);
    if (!flags.zf) {
        at(0x32dea9u); g[ecx] = local(arguments);
        at(0x32deacu); g[eax] = read(g[ecx]);
        at(0x32deaeu); g[edx] = read(g[ecx]+4u);
        at(0x32deb1u); g[ecx] = flags.plus(g[ecx],8u,4);
        at(0x32deb4u); write(0x32deb4u,arguments,g[ecx]);
        at(0x32deb7u);
        return normalize;
    }

    modify(0x32e0c9u,arguments,4,[](auto& f,auto v) { return f.plus(v,4u,4); });
    at(0x32e0cdu); flags.logic(g[ebx]&0x20u,1);
    at(0x32e0d0u); g[eax] = local(arguments);
    at(0x32e0d3u);
    if (flags.zf) {
        at(0x32e0e7u); flags.logic(g[ebx]&0x40u,1);
        at(0x32e0eau); g[eax] = read(g[eax]-4u);
        at(0x32e0edu);
        if (flags.zf) {
            at(0x32e0efu); g[edx] = flags.logic(0,4);
            return normalize;
        }
    } else {
        at(0x32e0d5u); flags.logic(g[ebx]&0x40u,1);
        at(0x32e0d8u);
        if (flags.zf) {
            at(0x32e0e1u); g[eax] = read(g[eax]-4u,2);
            at(0x32e0e5u);
        } else {
            at(0x32e0dau);
            g[eax] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(read(g[eax]-4u,2))));
        }
    }
    at(0x32e0deu); g[edx] = (g[eax]&0x80000000u) ? 0xffffffffu : 0u;
    at(0x32e0dfu);
    return normalize;
}

} // namespace halo2::native_tu15_crt_stdio

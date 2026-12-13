#pragma once

#include "physics/runtime/native_tu15_crt_parser_frame.hpp"

namespace halo2::native_tu15_crt_stdio {

// Enter the wide cdecl frame or fetch the next UTF-16 format unit. The
// returned address is one of the original parser's format-state handlers.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
std::optional<std::uint32_t> decode_wide_parser_state(State& state, std::uint32_t entry) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto begin = pc(0x32db25u);
    constexpr auto fetch = pc(0x32e2b2u);
    if (entry != begin && entry != fetch)
        throw std::runtime_error("Unverified wide CRT parser frame entry");

    constexpr auto class_table = Address::data(0x41f7a8u, 0x41bd38u);
    constexpr auto transition_table = Address::data(0x41f7c8u, 0x41bd58u);
    constexpr auto dispatch_table = pc(0x32e2c9u);
    constexpr std::uint32_t format = 0xcu;
    constexpr std::uint32_t length = 0u - 0x10u;
    constexpr std::uint32_t count = 0u - 0x14u;
    constexpr std::uint32_t allocation = 0u - 0x2cu;
    constexpr std::uint32_t previous_state = 0u - 0x3cu;
    Port<State,true,Literal> port{state,nullptr,nullptr,{}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned width=4u) {
        return physics_step_detail::r(state.memory,address,width);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t offset, unsigned reg) {
        at(site);
        physics_step_detail::w(state.memory,state.observe,pc(site),g[ebp]+offset,4,g[reg]);
    };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        native_crt_stack::push(state,pc(site),value);
    };
    const auto finish = [&](bool restore_character_registers) {
        if (restore_character_registers) {
            g[edi] = port.pop(pc(0x32e2c1u));
            g[esi] = port.pop(pc(0x32e2c2u));
        }
        at(0x32e2c3u); g[eax] = read(g[ebp]+count);
        g[ebx] = port.pop(pc(0x32e2c6u));
        at(0x32e2c7u);
        const auto prior_frame = read(g[ebp]);
        g[esp] = g[ebp]+4u;
        g[ebp] = prior_frame;
        port.ret(pc(0x32e2c8u),0u);
        return std::nullopt;
    };
    const auto signed_byte = [](std::uint32_t value) {
        return std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(value)));
    };

    bool fetch_next = entry == fetch;
    if (!fetch_next) {
        at(0x32db25u); push(0x32db25u,g[ebp]);
        at(0x32db26u); g[ebp] = g[esp];
        at(0x32db28u); g[esp] = flags.minus(g[esp],0x454u,4);
        at(0x32db2eu); g[edx] = read(g[ebp]+format);
        at(0x32db31u); g[eax] = flags.logic(0,4);
        at(0x32db33u); push(0x32db33u,g[ebx]);
        at(0x32db34u); state.set(ebx,read(g[edx],2),2,0);
        at(0x32db37u); g[ecx] = flags.logic(0,4);
        at(0x32db39u); flags.minus(g[ebx],g[eax],2);
        store(0x32db3cu,length,eax);
        store(0x32db3fu,count,eax);
        store(0x32db42u,allocation,eax);
        at(0x32db45u);
        if (flags.zf) return finish(false);
        at(0x32db4bu); push(0x32db4bu,g[esi]);
        at(0x32db4cu); push(0x32db4cu,g[edi]);
        at(0x32db4du);
    }

    for (;;) {
        if (fetch_next) {
            at(0x32e2b2u); g[eax] = read(g[ebp]+format);
            at(0x32e2b5u); state.set(ebx,read(g[eax],2),2,0);
            at(0x32e2b8u); flags.logic(g[ebx]&0xffffu,2);
            at(0x32e2bbu);
            if (flags.zf) return finish(true);
            at(0x32db4fu); g[ecx] = read(g[ebp]+previous_state);
        }
        at(0x32db52u); push(0x32db52u,2u);
        g[edi] = port.pop(pc(0x32db54u));
        at(0x32db55u);
        const auto cursor_address = g[ebp]+format;
        auto advanced_flags = flags;
        const auto next_format = advanced_flags.plus(read(cursor_address),g[edi],4);
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
                flags = advanced_flags;
                state.observe(record);
            };
            physics_step_detail::w(state.memory,commit,pc(0x32db55u),cursor_address,4,next_format);
        } else {
            physics_step_detail::w(state.memory,state.observe,pc(0x32db55u),cursor_address,4,next_format);
            flags = advanced_flags;
        }
        at(0x32db58u); flags.minus(read(g[ebp]+count),0,4);
        at(0x32db5cu);
        if (flags.sf != flags.of) return finish(true);

        at(0x32db62u); push(0x32db62u,0x20u);
        g[esi] = port.pop(pc(0x32db64u));
        at(0x32db65u); flags.minus(g[ebx],g[esi],2);
        at(0x32db68u);
        bool ordinary_unit = flags.cf;
        if (!ordinary_unit) {
            at(0x32db6au); flags.minus(g[ebx],0x78u,2);
            at(0x32db6eu); ordinary_unit = !flags.cf && !flags.zf;
        }
        if (ordinary_unit) {
            at(0x32db7fu); g[eax] = flags.logic(0,4);
        } else {
            at(0x32db70u); g[eax] = g[ebx]&0xffffu;
            at(0x32db73u); g[eax] = signed_byte(read(class_table+g[eax],1));
            at(0x32db7au); g[eax] = flags.logic(g[eax]&0xfu,4);
            at(0x32db7du);
        }
        at(0x32db81u); g[eax] = signed_byte(read(transition_table+g[ecx]+g[eax]*8u,1));
        at(0x32db89u); push(0x32db89u,7u);
        at(0x32db8bu); g[eax] = parser_frame_detail::transition_state(flags,g[eax]);
        g[ecx] = port.pop(pc(0x32db8eu));
        at(0x32db8fu); flags.minus(g[eax],g[ecx],4);
        store(0x32db91u,previous_state,eax);
        at(0x32db94u);
        if (flags.cf || flags.zf) break;
        fetch_next = true;
    }

    at(0x32db9au);
    const auto target = read(dispatch_table+g[eax]*4u);
    switch (target) {
    case pc(0x32dd3bu): case pc(0x32dba1u): case pc(0x32dbbeu): case pc(0x32dc08u):
    case pc(0x32dc44u): case pc(0x32dc4du): case pc(0x32dc86u): case pc(0x32dd53u):
        return target;
    default:
        throw std::runtime_error("Required original solver dispatch target unavailable");
    }
}

} // namespace halo2::native_tu15_crt_stdio

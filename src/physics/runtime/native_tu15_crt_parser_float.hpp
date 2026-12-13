#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Prepare a floating conversion, invoke the current live CRT method cells,
// and hand the resulting buffer to the shared formatter length calculation.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
std::uint32_t stage_parser_float(State& state, std::uint32_t entry, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto uppercase = pc(0x32d509u);
    constexpr auto basic = pc(0x32d513u);
    if (entry != uppercase && entry != basic)
        throw std::runtime_error("Unverified CRT parser floating entry");

    constexpr auto format_method = Address::data(0x46ec80u,0x469bc0u);
    constexpr auto alternate_method = Address::data(0x46ec8cu,0x469bccu);
    constexpr auto trim_method = Address::data(0x46ec84u,0x469bc4u);
    constexpr std::uint32_t arguments = 0x10u;
    constexpr std::uint32_t format_flags = 0u-4u;
    constexpr std::uint32_t high_flags = format_flags+1u;
    constexpr std::uint32_t precision = 0u-8u;
    constexpr std::uint32_t text = 0u-0xcu;
    constexpr std::uint32_t allocation = 0u-0x28u;
    constexpr std::uint32_t uppercase_flag = 0u-0x38u;
    constexpr std::uint32_t value_low = 0u-0x48u;
    constexpr std::uint32_t value_high = 0u-0x44u;
    constexpr std::uint32_t local_buffer = 0u-0x250u;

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
    const auto store = [&](std::uint32_t site, std::uint32_t offset, unsigned reg) {
        at(site); write(site,offset,g[reg]);
    };
    const auto set_flags = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t mask, unsigned size) {
        at(site);
        auto next_flags = flags;
        const auto address = g[ebp]+offset;
        const auto value = next_flags.logic(read(address,size) | mask,size);
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
                flags = next_flags;
                state.observe(record);
            };
            physics_step_detail::w(state.memory,commit,pc(site),address,size,value);
        } else {
            write(site,offset,value,size);
            flags = next_flags;
        }
    };
    const auto push = [&](std::uint32_t site, auto value) {
        at(site);
        native_crt_stack::push(state,pc(site),value());
    };
    const auto call_method = [&](std::uint32_t site, std::uint32_t resume, std::uint32_t slot) {
        at(site);
        const auto target = read(slot);
        native_crt_stack::push(state,pc(site),pc(resume));
        route(state,target,pc(site));
    };

    if (entry == uppercase) {
        at(0x32d509u); write(0x32d509u,uppercase_flag,1);
        at(0x32d510u); state.set(ebx,flags.plus(g[ebx],0x20u,1),1,0);
    }
    set_flags(0x32d513u,format_flags,0x40u,4);
    at(0x32d517u); flags.minus(local(precision),0,4);
    at(0x32d51bu); g[edi] = g[ebp]+local_buffer;
    store(0x32d521u,text,edi);
    at(0x32d524u);
    if (flags.sf != flags.of) {
        at(0x32d52au); write(0x32d52au,precision,6);
        at(0x32d531u);
    } else {
        at(0x32d623u);
        if (flags.zf) {
            at(0x32d625u); flags.minus(g[ebx],'g',1);
            at(0x32d628u);
            if (flags.zf) {
                at(0x32d62au); write(0x32d62au,precision,1);
                at(0x32d631u);
            }
        } else {
            at(0x32d633u); g[eax] = 512;
            at(0x32d638u); flags.minus(local(precision),g[eax],4);
            at(0x32d63bu);
            if (!flags.zf && flags.sf == flags.of) store(0x32d63du,precision,eax);
            at(0x32d640u); g[esi] = 163;
            at(0x32d645u); flags.minus(local(precision),g[esi],4);
            at(0x32d648u);
            if (!flags.zf && flags.sf == flags.of) {
                at(0x32d64au); g[eax] = local(precision);
                at(0x32d64du); g[eax] = flags.plus(g[eax],0x15du,4);
                push(0x32d652u,[&] { return g[eax]; });
                push(0x32d653u,[&] { return pc(0x32d658u); });
                route(state,pc(0x32cf16u),pc(0x32d653u));
                at(0x32d658u); flags.logic(g[eax],4);
                g[ecx] = port.pop(pc(0x32d65au));
                store(0x32d65bu,allocation,eax);
                at(0x32d65eu);
                if (flags.zf) {
                    store(0x32d667u,precision,esi);
                } else {
                    store(0x32d660u,text,eax);
                    at(0x32d663u); g[edi] = g[eax];
                    at(0x32d665u);
                }
            }
        }
    }

    at(0x32d66au); g[eax] = local(arguments);
    at(0x32d66du); g[ecx] = read(g[eax]);
    push(0x32d66fu,[&] { return local(uppercase_flag); });
    at(0x32d672u); g[eax] = flags.plus(g[eax],8,4);
    push(0x32d675u,[&] { return local(precision); });
    store(0x32d678u,arguments,eax);
    at(0x32d67bu); g[eax] = read(g[eax]-4u);
    store(0x32d67eu,value_high,eax);
    at(0x32d681u); g[eax] = std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(g[ebx])));
    push(0x32d684u,[&] { return g[eax]; });
    at(0x32d685u); g[eax] = g[ebp]+value_low;
    push(0x32d688u,[&] { return g[edi]; });
    push(0x32d689u,[&] { return g[eax]; });
    store(0x32d68au,value_low,ecx);
    call_method(0x32d68du,0x32d693u,format_method);
    at(0x32d693u); g[esi] = local(format_flags);
    at(0x32d696u); g[esp] = flags.plus(g[esp],0x14u,4);
    at(0x32d699u); g[esi] = flags.logic(g[esi] & 0x80u,4);
    at(0x32d69fu);
    if (!flags.zf) {
        at(0x32d6a1u); flags.minus(local(precision),0,4);
        at(0x32d6a5u);
        if (flags.zf) {
            push(0x32d6a7u,[&] { return g[edi]; });
            call_method(0x32d6a8u,0x32d6aeu,alternate_method);
            g[ecx] = port.pop(pc(0x32d6aeu));
        }
    }
    at(0x32d6afu); flags.minus(g[ebx],'g',1);
    at(0x32d6b2u);
    if (flags.zf) {
        at(0x32d6b4u); flags.logic(g[esi],4);
        at(0x32d6b6u);
        if (flags.zf) {
            push(0x32d6b8u,[&] { return g[edi]; });
            call_method(0x32d6b9u,0x32d6bfu,trim_method);
            g[ecx] = port.pop(pc(0x32d6bfu));
        }
    }
    at(0x32d6c0u); flags.minus(read(g[edi],1),'-',1);
    at(0x32d6c3u);
    if (flags.zf) {
        set_flags(0x32d6c5u,high_flags,1,1);
        at(0x32d6c9u); g[edi] = flags.increment(g[edi],4,false);
        store(0x32d6cau,text,edi);
    }
    at(0x32d6cdu); g[eax] = g[edi];
    at(0x32d6cfu); g[edx] = g[eax]+1u;
    do {
        at(0x32d6d2u); state.set(ecx,read(g[eax],1),1,0);
        at(0x32d6d4u); g[eax] = flags.increment(g[eax],4,false);
        at(0x32d6d5u); flags.logic(g[ecx],1);
        at(0x32d6d7u);
    } while (!flags.zf);
    return pc(0x32d6d9u);
}

} // namespace halo2::native_tu15_crt_stdio

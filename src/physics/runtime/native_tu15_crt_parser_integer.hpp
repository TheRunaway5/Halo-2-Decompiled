#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Normalize the next integer argument (or the already collected wide value),
// then write its digits backwards into the original parser scratch buffer.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Divide>
std::uint32_t stage_parser_integer(State& state, std::uint32_t entry, Divide divide) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    constexpr auto collect = pc(0x32d7d0u);
    constexpr auto normalize = pc(0x32d7f8u);
    constexpr auto publish_length = pc(0x32d8a5u);
    constexpr auto emit = pc(0x32d8a8u);
    if (entry != collect && entry != normalize)
        throw std::runtime_error("Unverified CRT parser integer entry");

    constexpr std::uint32_t argument_cursor = 0x10u;
    constexpr std::uint32_t format_flags = 0u - 4u;
    constexpr std::uint32_t high_flags = format_flags + 1u;
    constexpr std::uint32_t precision = 0u - 8u;
    constexpr std::uint32_t digit_pointer = 0u - 0xcu;
    constexpr std::uint32_t radix_or_length = 0u - 0x10u;
    constexpr std::uint32_t prefix_length = 0u - 0x1cu;
    constexpr std::uint32_t letter_bias = 0u - 0x2cu;
    constexpr std::uint32_t remainder_high = 0u - 0x3cu;
    constexpr std::uint32_t scratch_end = 0u - 0x51u;

    Port<State,true,Literal> port{state,nullptr,nullptr,{}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned size = 4u) {
        return physics_step_detail::r(state.memory,address,size);
    };
    const auto local = [&](std::uint32_t offset, unsigned size = 4u) { return read(g[ebp] + offset,size); };
    const auto write = [&](std::uint32_t site, std::uint32_t address, unsigned size, std::uint32_t value) {
        physics_step_detail::w(state.memory,state.observe,pc(site),address,size,value);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t offset, unsigned reg) {
        at(site);
        write(site,g[ebp]+offset,4,g[reg]);
    };
    const auto modify = [&](std::uint32_t site, std::uint32_t offset, unsigned size, auto compute) {
        at(site);
        auto next_flags = flags;
        const auto address = g[ebp]+offset;
        const auto value = compute(next_flags,read(address,size));
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
                flags = next_flags;
                state.observe(record);
            };
            physics_step_detail::w(state.memory,commit,pc(site),address,size,value);
        } else {
            write(site,address,size,value);
            flags = next_flags;
        }
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        at(site);
        native_crt_stack::push(state,pc(site),g[reg]);
    };
    const auto sign_extend_accumulator = [&] { g[edx] = 0u - (g[eax] >> 31u); };

    if (entry == collect) {
        modify(0x32d7d0u,argument_cursor,4,[](auto& f, auto value) { return f.plus(value,4,4); });
        at(0x32d7d4u); flags.logic(g[ebx] & 0x20u,1);
        at(0x32d7d7u); g[eax] = local(argument_cursor);
        at(0x32d7dau);
        bool extend_signed;
        if (flags.zf) {
            at(0x32d7eeu); flags.logic(g[ebx] & 0x40u,1);
            at(0x32d7f1u); g[eax] = read(g[eax]-4u);
            at(0x32d7f4u);
            extend_signed = !flags.zf;
            if (!extend_signed) {
                at(0x32d7f6u); g[edx] = flags.logic(0,4);
            }
        } else {
            at(0x32d7dcu); flags.logic(g[ebx] & 0x40u,1);
            at(0x32d7dfu);
            if (flags.zf) {
                at(0x32d7e8u); g[eax] = read(g[eax]-4u,2);
                at(0x32d7ecu);
            } else {
                at(0x32d7e1u);
                g[eax] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(read(g[eax]-4u,2))));
            }
            extend_signed = true;
        }
        if (extend_signed) {
            at(0x32d7e5u); sign_extend_accumulator();
            at(0x32d7e6u);
        }
    }

    at(0x32d7f8u); flags.logic(g[ebx] & 0x40u,1);
    at(0x32d7fbu);
    bool negate = false;
    if (!flags.zf) {
        at(0x32d7fdu); flags.logic(g[edx],4);
        at(0x32d7ffu);
        if (flags.zf || flags.sf != flags.of) {
            at(0x32d801u);
            negate = flags.sf != flags.of;
            if (!negate) {
                at(0x32d803u); flags.logic(g[eax],4);
                at(0x32d805u); negate = flags.cf;
            }
        }
    }
    if (negate) {
        at(0x32d807u); g[eax] = flags.minus(0,g[eax],4);
        at(0x32d809u);
        // Keep carry live across the observer between NEG and ADC.
        g[edx] = flags.plus(g[edx],unsigned(flags.cf),4);
        at(0x32d80cu); g[edx] = flags.minus(0,g[edx],4);
        modify(0x32d80eu,high_flags,1,[](auto& f, auto value) { return f.logic(value | 1u,1); });
    }

    at(0x32d812u); flags.logic(local(format_flags) & g[esi],4);
    at(0x32d815u); g[ebx] = g[eax];
    at(0x32d817u); g[edi] = g[edx];
    at(0x32d819u);
    if (flags.zf) {
        at(0x32d81bu); g[edi] = flags.logic(0,4);
    }
    at(0x32d81du); flags.minus(local(precision),0,4);
    at(0x32d821u);
    if (flags.sf != flags.of) {
        at(0x32d823u); write(0x32d823u,g[ebp]+precision,4,1);
        at(0x32d82au);
    } else {
        modify(0x32d82cu,format_flags,4,[](auto& f, auto value) { return f.logic(value & ~8u,4); });
        at(0x32d830u); g[eax] = 512;
        at(0x32d835u); flags.minus(local(precision),g[eax],4);
        at(0x32d838u);
        if (!flags.zf && flags.sf == flags.of) store(0x32d83au,precision,eax);
    }
    at(0x32d83du); g[eax] = g[ebx];
    at(0x32d83fu); g[eax] = flags.logic(g[eax] | g[edi],4);
    at(0x32d841u);
    if (flags.zf) modify(0x32d843u,prefix_length,4,[](auto& f, auto value) { return f.logic(value & 0u,4); });

    at(0x32d847u); g[esi] = g[ebp]+scratch_end;
    for (;;) {
        at(0x32d84au); g[eax] = local(precision);
        modify(0x32d84du,precision,4,[](auto& f, auto value) { return f.increment(value,4,true); });
        at(0x32d850u); flags.logic(g[eax],4);
        at(0x32d852u);
        if (flags.zf || flags.sf != flags.of) {
            at(0x32d854u); g[eax] = g[ebx];
            at(0x32d856u); g[eax] = flags.logic(g[eax] | g[edi],4);
            at(0x32d858u);
            if (flags.zf) break;
        }
        at(0x32d85au); g[eax] = local(radix_or_length);
        at(0x32d85du); sign_extend_accumulator();
        push(0x32d85eu,edx);
        push(0x32d85fu,eax);
        push(0x32d860u,edi);
        push(0x32d861u,ebx);
        at(0x32d862u); native_crt_stack::push(state,pc(0x32d862u),pc(0x32d867u));
        divide(state);
        at(0x32d867u); g[ecx] = flags.plus(g[ecx],'0',4);
        at(0x32d86au); flags.minus(g[ecx],'9',4);
        store(0x32d86du,remainder_high,ebx);
        at(0x32d870u); g[ebx] = g[eax];
        at(0x32d872u); g[edi] = g[edx];
        at(0x32d874u);
        if (!flags.zf && flags.sf == flags.of) {
            at(0x32d876u); g[ecx] = flags.plus(g[ecx],local(letter_bias),4);
        }
        at(0x32d879u); write(0x32d879u,g[esi],1,g[ecx]);
        at(0x32d87bu); g[esi] = flags.increment(g[esi],4,true);
        at(0x32d87cu);
    }

    at(0x32d87eu); g[eax] = g[ebp]+scratch_end;
    at(0x32d881u); g[eax] = flags.minus(g[eax],g[esi],4);
    at(0x32d883u); g[esi] = flags.increment(g[esi],4,false);
    at(0x32d884u); flags.logic(local(high_flags,1) & 2u,1);
    store(0x32d888u,radix_or_length,eax);
    store(0x32d88bu,digit_pointer,esi);
    at(0x32d88eu);
    if (flags.zf) return emit;
    at(0x32d890u); g[ecx] = g[esi];
    at(0x32d892u); flags.minus(read(g[ecx],1),'0',1);
    at(0x32d895u);
    if (flags.zf) {
        at(0x32d897u); flags.logic(g[eax],4);
        at(0x32d899u);
        if (!flags.zf) return emit;
    }
    modify(0x32d89bu,digit_pointer,4,[](auto& f, auto value) { return f.increment(value,4,true); });
    at(0x32d89eu); g[ecx] = local(digit_pointer);
    at(0x32d8a1u); write(0x32d8a1u,g[ecx],1,'0');
    at(0x32d8a4u); g[eax] = flags.increment(g[eax],4,false);
    return publish_length;
}

} // namespace halo2::native_tu15_crt_stdio

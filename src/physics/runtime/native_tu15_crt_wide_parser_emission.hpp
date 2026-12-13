#pragma once

#include "physics/runtime/native_tu15_crt_wide_output.hpp"

namespace halo2::native_tu15_crt_stdio {

// Emit one decoded wide-parser conversion or resume at one of the original
// shared cleanup entries. The literal-format lane enters at the single POP.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Repeat, class Span, class Emit, class Convert, class Release>
std::uint32_t emit_wide_parser_conversion(State& state, std::uint32_t entry, Repeat repeat, Span span,
                                         Emit emit, Convert convert, Release release) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto emission = pc(0x32e1a7u), cleanup = pc(0x32e29fu);
    constexpr auto pop_argument = pc(0x32e2b1u), resume = pc(0x32e2b2u);
    if (entry != emission && entry != cleanup && entry != pop_argument)
        throw std::runtime_error("Unverified wide CRT parser emission entry");

    constexpr auto maximum_character_bytes = Address::data(0x46e8e8u,0x469828u);
    constexpr std::uint32_t stream = 8u;
    constexpr std::uint32_t format_flags = 0u-4u;
    constexpr std::uint32_t data = 0u-0xcu, length = 0u-0x10u, counter = 0u-0x14u;
    constexpr std::uint32_t prefix_length = 0u-0x18u, wide = 0u-0x1cu, width = 0u-0x20u;
    constexpr std::uint32_t prefix = 0u-0x24u, allocation = 0u-0x2cu, suppress = 0u-0x34u;
    constexpr std::uint32_t remaining = 0u-0x38u, converted = 0u-0x44u, consumed = 0u-0x48u;
    Port<State,true,Literal> port{state,nullptr,nullptr,{}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto local = [&](std::uint32_t offset, unsigned size=4u) {
        return physics_step_detail::r(state.memory,g[ebp]+offset,size);
    };
    const auto write = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t value, unsigned size=4u) {
        physics_step_detail::w(state.memory,state.observe,pc(site),g[ebp]+offset,size,value);
    };
    const auto push = [&](std::uint32_t site, auto get) {
        at(site);
        native_crt_stack::push(state,pc(site),get());
    };
    const auto call = [&](std::uint32_t site, std::uint32_t returned, auto& child) {
        push(site,[&] { return pc(returned); });
        child(state);
    };
    const auto discard_three = [&](std::uint32_t site) {
        at(site);
        g[esp] = flags.plus(g[esp],0xcu,4);
    };

    if (entry == pop_argument) {
        g[ecx] = port.pop(pop_argument);
        return resume;
    }

    bool should_emit = entry == emission;
    if (should_emit) {
        at(0x32e1a7u); flags.minus(local(suppress),0,4);
        at(0x32e1abu); should_emit = flags.zf;
    }
    if (should_emit) {
        at(0x32e1b1u); g[eax] = local(format_flags);
        at(0x32e1b4u); flags.logic(g[eax]&0x40u,1);
        at(0x32e1b6u);
        if (!flags.zf) {
            bool signed_prefix = true;
            at(0x32e1b8u); flags.logic((g[eax]>>8u)&1u,1);
            at(0x32e1bbu);
            if (!flags.zf) {
                at(0x32e1bdu); write(0x32e1bdu,prefix,'-',2);
                at(0x32e1c3u);
            } else {
                at(0x32e1c5u); flags.logic(g[eax]&1u,1);
                at(0x32e1c7u);
                if (!flags.zf) {
                    at(0x32e1c9u); write(0x32e1c9u,prefix,'+',2);
                    at(0x32e1cfu);
                } else {
                    at(0x32e1d1u); flags.logic(g[eax]&2u,1);
                    at(0x32e1d3u); signed_prefix = !flags.zf;
                    if (signed_prefix) {
                        at(0x32e1d5u); write(0x32e1d5u,prefix,' ',2);
                    }
                }
            }
            if (signed_prefix) {
                at(0x32e1dbu); write(0x32e1dbu,prefix_length,1u);
            }
        }

        at(0x32e1e2u); g[ebx] = local(width);
        at(0x32e1e5u); g[ebx] = flags.minus(g[ebx],local(prefix_length),4);
        at(0x32e1e8u); g[ebx] = flags.minus(g[ebx],local(length),4);
        at(0x32e1ebu); flags.logic(local(format_flags,1)&0xcu,1);
        at(0x32e1efu);
        if (flags.zf) {
            push(0x32e1f1u,[&] { return local(stream); });
            at(0x32e1f4u); g[eax] = g[ebp]+counter;
            push(0x32e1f7u,[&] { return g[ebx]; });
            push(0x32e1f8u,[] { return 0x20u; });
            call(0x32e1fau,0x32e1ffu,repeat);
            discard_three(0x32e1ffu);
        }

        push(0x32e202u,[&] { return local(prefix_length); });
        at(0x32e205u); g[edi] = local(stream);
        at(0x32e208u); g[eax] = g[ebp]+counter;
        at(0x32e20bu); g[ecx] = g[ebp]+prefix;
        call(0x32e20eu,0x32e213u,span);
        at(0x32e213u); flags.logic(local(format_flags,1)&8u,1);
        g[ecx] = port.pop(pc(0x32e217u));
        at(0x32e218u);
        if (!flags.zf) {
            at(0x32e21au); flags.logic(local(format_flags,1)&4u,1);
            at(0x32e21eu);
            if (flags.zf) {
                push(0x32e220u,[&] { return g[edi]; });
                push(0x32e221u,[&] { return g[ebx]; });
                push(0x32e222u,[] { return 0x30u; });
                at(0x32e224u); g[eax] = g[ebp]+counter;
                call(0x32e227u,0x32e22cu,repeat);
                discard_three(0x32e22cu);
            }
        }

        at(0x32e22fu); flags.minus(local(wide),0,4);
        at(0x32e233u);
        bool use_wide_span = !flags.zf;
        if (!use_wide_span) {
            at(0x32e235u); g[eax] = local(length);
            at(0x32e238u); flags.logic(g[eax],4);
            at(0x32e23au); use_wide_span = flags.zf || flags.sf != flags.of;
        }
        if (use_wide_span) {
            push(0x32e279u,[&] { return local(length); });
            at(0x32e27cu); g[ecx] = local(data);
            at(0x32e27fu); g[eax] = g[ebp]+counter;
            call(0x32e282u,0x32e287u,span);
            g[ecx] = port.pop(pc(0x32e287u));
        } else {
            at(0x32e23cu); g[edi] = local(data);
            at(0x32e23fu); write(0x32e23fu,remaining,g[eax]);
            for (;;) {
                push(0x32e242u,[&] { return physics_step_detail::r(state.memory,maximum_character_bytes); });
                at(0x32e248u);
                native_tu15_crt_wide_output::detail::update_word(state,pc(0x32e248u),g[ebp]+remaining,
                    [](auto& f,auto value) { return f.increment(value,4,true); });
                at(0x32e24bu); g[eax] = g[ebp]+converted;
                push(0x32e24eu,[&] { return g[edi]; });
                push(0x32e24fu,[&] { return g[eax]; });
                call(0x32e250u,0x32e255u,convert);
                discard_three(0x32e255u);
                at(0x32e258u); flags.logic(g[eax],4);
                at(0x32e25au); write(0x32e25au,consumed,g[eax]);
                at(0x32e25du);
                if (flags.zf || flags.sf != flags.of) break;
                push(0x32e25fu,[&] { return local(converted); });
                at(0x32e262u); g[eax] = local(stream);
                at(0x32e265u); g[esi] = g[ebp]+counter;
                call(0x32e268u,0x32e26du,emit);
                at(0x32e26du); g[edi] = flags.plus(g[edi],local(consumed),4);
                at(0x32e270u); flags.minus(local(remaining),0,4);
                g[ecx] = port.pop(pc(0x32e274u));
                at(0x32e275u);
                if (flags.zf || flags.sf != flags.of) {
                    at(0x32e277u);
                    break;
                }
            }
        }

        at(0x32e288u); flags.logic(local(format_flags,1)&4u,1);
        at(0x32e28cu);
        if (!flags.zf) {
            push(0x32e28eu,[&] { return local(stream); });
            at(0x32e291u); g[eax] = g[ebp]+counter;
            push(0x32e294u,[&] { return g[ebx]; });
            push(0x32e295u,[] { return 0x20u; });
            call(0x32e297u,0x32e29cu,repeat);
            discard_three(0x32e29cu);
        }
    }

    at(0x32e29fu); flags.minus(local(allocation),0,4);
    at(0x32e2a3u);
    if (!flags.zf) {
        push(0x32e2a5u,[&] { return local(allocation); });
        call(0x32e2a8u,0x32e2adu,release);
        at(0x32e2adu);
        native_tu15_crt_wide_output::detail::update_word(state,pc(0x32e2adu),g[ebp]+allocation,
            [](auto& f,auto value) { return f.logic(value&0u,4); });
        g[ecx] = port.pop(pop_argument);
    }
    return resume;
}

} // namespace halo2::native_tu15_crt_stdio

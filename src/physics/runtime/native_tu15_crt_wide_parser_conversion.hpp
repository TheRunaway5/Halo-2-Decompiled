#pragma once

#include "physics/runtime/native_tu15_crt_wide_output.hpp"

namespace halo2::native_tu15_crt_stdio {

// Byte length is shared by the floating result and the counted NULL string.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
std::uint32_t finish_wide_parser_byte_length(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State,true,Literal> port{state,nullptr,nullptr,{}};
    port.at(pc(0x32dfdeu)); port.gp[eax] = port.flags.minus(port.gp[eax],port.gp[edx],4);
    port.at(pc(0x32dfe0u));
    return pc(0x32e1a4u);
}

// Collect a wide formatter argument or hand off to the appropriate numeric
// stage. Narrow strings can use locale lead bytes and are counted in units.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Convert>
std::uint32_t collect_wide_parser_conversion(State& state, Convert convert) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto emit = pc(0x32e1a7u), save_length = pc(0x32e1a4u);
    constexpr auto locale_table = Address::data(0x46e8e0u,0x469820u);
    constexpr auto maximum_character_bytes = Address::data(0x46e8e8u,0x469828u);
    constexpr auto null_narrow = Address::data(0x41f824u,0x41bdb4u);
    constexpr auto null_wide = Address::data(0x41f82cu,0x41bdbcu);
    constexpr std::uint32_t arguments = 0x10u;
    constexpr std::uint32_t format_flags = 0u-4u, precision = 0u-8u;
    constexpr std::uint32_t data = 0u-0xcu, length = 0u-0x10u, wide = 0u-0x1cu;
    constexpr std::uint32_t narrow_character = 0u-0x28u, suppress = 0u-0x34u;
    constexpr std::uint32_t character = 0u-0x44u, scratch = 0u-0x454u;
    Port<State,true,Literal> port{state,nullptr,nullptr,{}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned size=4u) {
        return physics_step_detail::r(state.memory,address,size);
    };
    const auto local = [&](std::uint32_t offset, unsigned size=4u) { return read(g[ebp]+offset,size); };
    const auto write = [&](std::uint32_t site,std::uint32_t offset,std::uint32_t value,unsigned size=4u) {
        physics_step_detail::w(state.memory,state.observe,pc(site),g[ebp]+offset,size,value);
    };
    const auto update = [&](std::uint32_t site,std::uint32_t offset,auto fn) {
        at(site);
        native_tu15_crt_wide_output::detail::update_word(state,pc(site),g[ebp]+offset,fn);
    };
    const auto advance_arguments = [&](std::uint32_t site) {
        update(site,arguments,[](auto& f, auto value) { return f.plus(value,4u,4); });
    };
    const auto default_type = [&](std::uint32_t test,std::uint32_t jump,std::uint32_t set) {
        at(test); flags.logic(local(format_flags,2)&0x830u,2);
        at(jump);
        if (flags.zf)
            update(set,format_flags,[&](auto& f, auto value) { return f.logic(value|g[esi],4); });
    };
    const auto push = [&](std::uint32_t site, auto get) {
        at(site);
        native_crt_stack::push(state,pc(site),get());
    };
    const auto subtract = [&](std::uint32_t site, auto get) {
        at(site); g[eax] = flags.minus(g[eax],get(),4);
    };
    const auto decrement = [&](std::uint32_t site) {
        at(site); g[eax] = flags.increment(g[eax],4,true);
    };

    at(0x32dd53u); g[eax] = g[ebx]&0xffffu;
    at(0x32dd56u); flags.minus(g[eax],'g',4);
    at(0x32dd59u);
    bool is_character = false;
    if (!flags.zf && flags.sf==flags.of) {
        subtract(0x32dfe5u,[] { return 'i'; });
        at(0x32dfe8u);
        if (flags.zf) return pc(0x32de8eu);
        subtract(0x32dfeeu,[] { return 5u; });
        at(0x32dff1u);
        if (flags.zf) return pc(0x32e09fu);
        decrement(0x32dff7u);
        at(0x32dff8u);
        if (flags.zf) return pc(0x32e085u);
        decrement(0x32dffeu);
        at(0x32dfffu);
        if (flags.zf) return pc(0x32e052u);
        subtract(0x32e001u,[] { return 3u; });
        at(0x32e004u);
        if (!flags.zf) {
            subtract(0x32e00au,[&] { return g[edi]; });
            at(0x32e00cu);
            if (flags.zf) return pc(0x32de92u);
            subtract(0x32e012u,[] { return 3u; });
            at(0x32e015u);
            return flags.zf ? pc(0x32e01bu) : emit;
        }
    } else {
        at(0x32dd5fu); flags.minus(g[eax],'e',4);
        at(0x32dd62u);
        if (flags.sf==flags.of) return pc(0x32de0cu);
        at(0x32dd68u); flags.minus(g[eax],'X',4);
        at(0x32dd6bu);
        if (!flags.zf && flags.sf==flags.of) {
            subtract(0x32de7du,[] { return 'Z'; });
            at(0x32de80u);
            if (flags.zf) return pc(0x32ded4u);
            subtract(0x32de82u,[] { return 9u; });
            at(0x32de85u);
            if (!flags.zf) {
                decrement(0x32de87u);
                at(0x32de88u);
                return flags.zf ? pc(0x32de8eu) : emit;
            }
            is_character = true;
        } else {
            at(0x32dd71u);
            if (flags.zf) return pc(0x32e059u);
            subtract(0x32dd77u,[] { return 'C'; });
            at(0x32dd7au);
            is_character = flags.zf;
            if (is_character) {
                default_type(0x32de2fu,0x32de35u,0x32de37u);
            } else {
                subtract(0x32dd80u,[&] { return g[edi]; });
                at(0x32dd82u);
                if (flags.zf) return pc(0x32de03u);
                subtract(0x32dd84u,[&] { return g[edi]; });
                at(0x32dd86u);
                if (flags.zf) return pc(0x32de03u);
                subtract(0x32dd88u,[] { return 12u; });
                at(0x32dd8bu);
                if (!flags.zf) return emit;
                default_type(0x32dd91u,0x32dd97u,0x32dd99u);
            }
        }
    }

    if (is_character) {
        advance_arguments(0x32de3au);
        at(0x32de3eu); g[eax] = local(arguments);
        at(0x32de41u); g[eax] = read(g[eax]-4u,2);
        at(0x32de45u); g[esi] = flags.logic(0,4);
        at(0x32de47u); g[esi] = flags.increment(g[esi],4,false);
        at(0x32de48u); flags.logic(local(format_flags,1)&0x20u,1);
        at(0x32de4cu); write(0x32de4cu,wide,g[esi]);
        at(0x32de4fu); write(0x32de4fu,character,g[eax]);
        at(0x32de52u);
        if (flags.zf) return pc(0x32debcu);
        push(0x32de54u,[&] { return read(maximum_character_bytes); });
        at(0x32de5au); write(0x32de5au,narrow_character,g[eax],1);
        at(0x32de5du); g[eax] = g[ebp]+narrow_character;
        push(0x32de60u,[&] { return g[eax]; });
        at(0x32de61u); g[eax] = g[ebp]+scratch;
        push(0x32de67u,[&] { return g[eax]; });
        at(0x32de68u); write(0x32de68u,narrow_character+1u,0,1);
        push(0x32de6cu,[] { return pc(0x32de71u); });
        convert(state);
        at(0x32de71u); g[esp] = flags.plus(g[esp],0xcu,4);
        at(0x32de74u); flags.logic(g[eax],4);
        at(0x32de76u);
        if (flags.sf != flags.of) {
            at(0x32de78u); write(0x32de78u,suppress,g[esi]);
            at(0x32de7bu);
        }
        return pc(0x32dec3u);
    }

    at(0x32dd9cu); g[edx] = local(precision);
    at(0x32dd9fu); flags.minus(g[edx],0xffffffffu,4);
    at(0x32dda2u);
    if (flags.zf) {
        at(0x32dda4u); g[edx] = 0x7fffffffu;
    }
    advance_arguments(0x32dda9u);
    at(0x32ddadu); flags.logic(local(format_flags,1)&0x20u,1);
    at(0x32ddb1u); g[eax] = local(arguments);
    at(0x32ddb4u); g[eax] = read(g[eax]-4u);
    at(0x32ddb7u); write(0x32ddb7u,data,g[eax]);
    at(0x32ddbau);
    if (!flags.zf) {
        at(0x32ddc0u); flags.logic(g[eax],4);
        at(0x32ddc2u);
        if (flags.zf) {
            at(0x32ddc4u); write(0x32ddc4u,data,null_narrow);
        }
        update(0x32ddcbu,length,[](auto& f, auto value) { return f.logic(value&0u,4); });
        at(0x32ddcfu); flags.logic(g[edx],4);
        at(0x32ddd1u); g[eax] = local(data);
        at(0x32ddd4u);
        if (flags.zf || flags.sf != flags.of) return emit;
        for (;;) {
            at(0x32dddau); state.set(ecx,read(g[eax],1),1,0);
            at(0x32dddcu); flags.logic(g[ecx],1);
            at(0x32dddeu);
            if (flags.zf) return emit;
            at(0x32dde4u); g[esi] = read(locale_table);
            at(0x32ddeau); g[ecx] &= 0xffu;
            at(0x32ddedu); flags.logic(read(g[esi]+g[ecx]*2u+1u,1)&0x80u,1);
            at(0x32ddf2u);
            if (!flags.zf) {
                at(0x32ddf4u); g[eax] = flags.increment(g[eax],4,false);
            }
            at(0x32ddf5u); g[eax] = flags.increment(g[eax],4,false);
            update(0x32ddf6u,length,[](auto& f, auto value) { return f.increment(value,4,false); });
            at(0x32ddf9u); flags.minus(local(length),g[edx],4);
            at(0x32ddfcu);
            if (flags.sf==flags.of) break;
        }
        at(0x32ddfeu);
        return emit;
    }

    at(0x32e024u); flags.logic(g[eax],4);
    at(0x32e026u);
    if (flags.zf) {
        at(0x32e028u); write(0x32e028u,data,null_wide);
    }
    at(0x32e02fu); g[eax] = local(data);
    at(0x32e032u); write(0x32e032u,wide,1u);
    at(0x32e039u);
    for (;;) {
        at(0x32e044u); flags.logic(g[edx],4);
        at(0x32e046u);
        if (flags.zf) break;
        at(0x32e03bu); g[edx] = flags.increment(g[edx],4,true);
        at(0x32e03cu); flags.minus(read(g[eax],2),0,2);
        at(0x32e040u);
        if (flags.zf) break;
        at(0x32e042u); g[eax] = flags.plus(g[eax],g[edi],4);
    }
    at(0x32e048u); g[eax] = flags.minus(g[eax],local(data),4);
    at(0x32e04bu);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto condition = ((flags.bits()&0xd5u)<<8u)|((flags.bits()>>11u)&1u);
    unsigned overflow;
    asm volatile("addb $127,%%al;sahf;sarl $1,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                 : "+&a"(condition),"=&d"(overflow),"+&r"(g[eax]) :: "cc");
    flags.load((condition&0xd5u)|((overflow&1u)<<11u));
#else
    g[eax] = flags.right(g[eax],1u,4,true);
#endif
    at(0x32e04du);
    return save_length;
}

} // namespace halo2::native_tu15_crt_stdio

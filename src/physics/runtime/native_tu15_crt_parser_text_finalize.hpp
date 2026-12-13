#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Finalize narrow character scratch, counted text, or a length already
// calculated by the parser. All admitted entries reach decoded emission.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
std::uint32_t finalize_parser_text(State& state, std::uint32_t entry) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto draw = pc(0x32d8a8u);
    constexpr auto null_text = Address::data(0x41f824u,0x41bdb4u);
    constexpr std::uint32_t arguments=0x10u;
    constexpr std::uint32_t wide_flag_byte=0u-3u;
    constexpr std::uint32_t text=0u-0xcu;
    constexpr std::uint32_t length=0u-0x10u;
    constexpr std::uint32_t wide=0u-0x24u;
    constexpr std::uint32_t character=0u-0x250u;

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
    const auto store=[&](std::uint32_t site,std::uint32_t offset,unsigned reg,unsigned size=4u) {
        at(site); write(site,offset,g[reg],size);
    };
    const auto modify=[&](std::uint32_t site,std::uint32_t offset,auto compute) {
        at(site);
        auto completed=flags;
        const auto address=g[ebp]+offset;
        const auto value=compute(completed,read(address));
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit=[&](const auto& record) {
                flags=completed;
                state.observe(record);
            };
            physics_step_detail::w(state.memory,commit,pc(site),address,4,value);
        } else {
            write(site,offset,value);
            flags=completed;
        }
    };
    const auto finish_length=[&] {
        at(0x32d6d9u); g[eax]=flags.minus(g[eax],g[edx],4);
        at(0x32d6dbu);
    };

    switch (entry) {
    case pc(0x32d5b3u):
        at(0x32d5b3u); state.set(eax,read(g[eax]-4u,1),1,0);
        store(0x32d5b6u,character,eax,1);
        at(0x32d5bcu); write(0x32d5bcu,length,1);
        [[fallthrough]];
    case pc(0x32d5c3u):
        at(0x32d5c3u); g[eax]=g[ebp]+character;
        store(0x32d5c9u,text,eax);
        at(0x32d5ccu);
        return draw;

    case pc(0x32d5d1u): {
        modify(0x32d5d1u,arguments,[](auto& f, auto value) { return f.plus(value,4,4); });
        at(0x32d5d5u); g[eax]=local(arguments);
        at(0x32d5d8u); g[eax]=read(g[eax]-4u);
        at(0x32d5dbu); flags.logic(g[eax],4);
        at(0x32d5ddu);
        bool null_descriptor=flags.zf;
        if (!null_descriptor) {
            at(0x32d5dfu); g[ecx]=read(g[eax]+4u);
            at(0x32d5e2u); flags.logic(g[ecx],4);
            at(0x32d5e4u); null_descriptor=flags.zf;
        }
        if (null_descriptor) {
            at(0x32d60cu); g[eax]=null_text;
            store(0x32d611u,text,eax);
            at(0x32d614u); g[edx]=g[eax]+1u;
            do {
                at(0x32d617u); state.set(ecx,read(g[eax],1),1,0);
                at(0x32d619u); g[eax]=flags.increment(g[eax],4,false);
                at(0x32d61au); flags.logic(g[ecx],1);
                at(0x32d61cu);
            } while (!flags.zf);
            at(0x32d61eu);
            finish_length();
        } else {
            at(0x32d5e6u); flags.logic(local(wide_flag_byte,1)&8u,1);
            at(0x32d5eau); g[eax]=std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(read(g[eax],2))));
            store(0x32d5edu,text,ecx);
            at(0x32d5f0u);
            if (flags.zf) {
                modify(0x32d603u,wide,[](auto& f, auto value) { return f.logic(value&0u,4); });
                at(0x32d607u);
            } else {
                at(0x32d5f2u); g[edx]=0u-(g[eax]>>31u);
                at(0x32d5f3u); g[eax]=flags.minus(g[eax],g[edx],4);
                at(0x32d5f5u);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
                // Observe the original SAR flags before publishing the
                // wide mode, including the CPU's auxiliary carry behavior.
                auto condition=((flags.bits()&0xd5u)<<8u)|((flags.bits()>>11u)&1u);
                unsigned overflow;
                asm volatile("addb $127,%%al;sahf;sarl $1,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                             : "+&a"(condition),"=&d"(overflow),"+&r"(g[eax]) :: "cc");
                flags.load((condition&0xd5u)|((overflow&1u)<<11u));
#else
                g[eax]=flags.right(g[eax],1,4,true);
#endif
                at(0x32d5f7u); write(0x32d5f7u,wide,1);
                at(0x32d5feu);
            }
        }
        break;
    }
    case pc(0x32d6d9u):
        finish_length();
        break;
    case pc(0x32d8a5u):
        break;
    default:
        throw std::runtime_error("Unverified CRT parser text finalization entry");
    }
    store(0x32d8a5u,length,eax);
    return draw;
}

} // namespace halo2::native_tu15_crt_stdio

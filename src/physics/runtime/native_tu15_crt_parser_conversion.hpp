#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Decode a conversion byte and collect the narrow/wide character or string
// arguments that do not have an independent numeric preparation stage.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Convert>
std::uint32_t collect_parser_conversion(State& state, Convert convert) {
    using Address=native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc=Address::crt;
    constexpr auto emission=pc(0x32d8a8u), save_length=pc(0x32d8a5u);
    constexpr auto null_narrow=Address::data(0x41f824u,0x41bdb4u);
    constexpr auto null_wide=Address::data(0x41f82cu,0x41bdbcu);
    constexpr std::uint32_t arguments=0x10u;
    constexpr std::uint32_t flags_word=0u-4u, high_flags=flags_word+1u;
    constexpr std::uint32_t precision=0u-8u;
    constexpr std::uint32_t pointer=0u-0xcu;
    constexpr std::uint32_t length=0u-0x10u;
    constexpr std::uint32_t wide=0u-0x24u;
    constexpr std::uint32_t letter_bias=0u-0x2cu;
    constexpr std::uint32_t suppress=0u-0x30u;
    constexpr std::uint32_t scratch=0u-0x250u;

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
    const auto store=[&](std::uint32_t site,std::uint32_t offset,unsigned reg) {
        at(site); write(site,offset,g[reg]);
    };
    const auto modify=[&](std::uint32_t site,std::uint32_t offset,unsigned size,auto compute) {
        at(site);
        auto completed=flags;
        const auto address=g[ebp]+offset;
        const auto value=compute(completed,read(address,size));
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
    const auto advance_arguments=[&](std::uint32_t site) {
        modify(site,arguments,4,[](auto& f,auto value) { return f.plus(value,4,4); });
    };
    const auto wide_default=[&](std::uint32_t test,std::uint32_t branch,std::uint32_t select) {
        at(test); flags.logic(local(flags_word,2)&0x830u,2);
        at(branch);
        if (flags.zf) modify(select,high_flags,1,[](auto& f,auto value) { return f.logic(value|8u,1); });
    };
    const auto decrement_accumulator=[&](std::uint32_t site) {
        at(site); g[eax]=flags.increment(g[eax],4,true);
    };
    const auto subtract_accumulator=[&](std::uint32_t site,unsigned value) {
        at(site); g[eax]=flags.minus(g[eax],value,4);
    };
    const auto push=[&](std::uint32_t site,auto value) {
        at(site); native_crt_stack::push(state,pc(site),value());
    };

    at(0x32d483u); g[eax]=std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(g[ebx])));
    at(0x32d486u); flags.minus(g[eax],'g',4);
    at(0x32d489u);
    bool character_argument=false;
    if (!flags.zf && flags.sf==flags.of) {
        subtract_accumulator(0x32d6e0u,'i');
        at(0x32d6e3u);
        if (flags.zf) return pc(0x32d585u);
        subtract_accumulator(0x32d6e9u,5);
        at(0x32d6ecu);
        if (flags.zf) return pc(0x32d7a6u);
        decrement_accumulator(0x32d6f2u);
        at(0x32d6f3u);
        if (flags.zf) return pc(0x32d78cu);
        decrement_accumulator(0x32d6f9u);
        at(0x32d6fau);
        if (flags.zf) {
            at(0x32d759u); write(0x32d759u,precision,8u);
            return pc(0x32d760u);
        }
        subtract_accumulator(0x32d6fcu,3);
        at(0x32d6ffu);
        if (!flags.zf) {
            decrement_accumulator(0x32d705u);
            decrement_accumulator(0x32d706u);
            at(0x32d707u);
            if (flags.zf) return pc(0x32d589u);
            subtract_accumulator(0x32d70du,3);
            at(0x32d710u);
            if (!flags.zf) return emission;
            at(0x32d716u); write(0x32d716u,letter_bias,39u);
            at(0x32d71du);
            return pc(0x32d763u);
        }
    } else {
        at(0x32d48fu); flags.minus(g[eax],'e',4);
        at(0x32d492u);
        if (flags.sf==flags.of) return pc(0x32d513u);
        at(0x32d494u); flags.minus(g[eax],'X',4);
        at(0x32d497u);
        if (!flags.zf && flags.sf==flags.of) {
            subtract_accumulator(0x32d574u,'Z');
            at(0x32d577u);
            if (flags.zf) return pc(0x32d5d1u);
            subtract_accumulator(0x32d579u,9);
            at(0x32d57cu);
            if (!flags.zf) {
                decrement_accumulator(0x32d57eu);
                at(0x32d57fu);
                return flags.zf ? pc(0x32d585u) : emission;
            }
            character_argument=true;
        } else {
            at(0x32d49du);
            if (flags.zf) return pc(0x32d760u);
            subtract_accumulator(0x32d4a3u,'C');
            at(0x32d4a6u);
            character_argument=flags.zf;
            if (character_argument) {
                wide_default(0x32d536u,0x32d53cu,0x32d53eu);
            } else {
                decrement_accumulator(0x32d4acu);
                decrement_accumulator(0x32d4adu);
                at(0x32d4aeu);
                if (flags.zf) return pc(0x32d509u);
                decrement_accumulator(0x32d4b0u);
                decrement_accumulator(0x32d4b1u);
                at(0x32d4b2u);
                if (flags.zf) return pc(0x32d509u);
                subtract_accumulator(0x32d4b4u,12);
                at(0x32d4b7u);
                if (!flags.zf) return emission;
                wide_default(0x32d4bdu,0x32d4c3u,0x32d4c5u);
            }
        }
    }

    if (character_argument) {
        advance_arguments(0x32d542u);
        at(0x32d546u); flags.logic(local(flags_word,2)&0x810u,2);
        at(0x32d54cu); g[eax]=local(arguments);
        at(0x32d54fu);
        if (flags.zf) return pc(0x32d5b3u);
        at(0x32d551u);
        g[eax]=std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(read(g[eax]-4u,2))));
        push(0x32d555u,[&] { return g[eax]; });
        at(0x32d556u); g[eax]=g[ebp]+scratch;
        push(0x32d55cu,[&] { return g[eax]; });
        push(0x32d55du,[] { return pc(0x32d562u); });
        convert(state);
        at(0x32d562u); flags.logic(g[eax],4);
        g[ecx]=port.pop(pc(0x32d564u));
        g[ecx]=port.pop(pc(0x32d565u));
        store(0x32d566u,length,eax);
        at(0x32d569u);
        if (flags.sf!=flags.of) {
            at(0x32d56bu); write(0x32d56bu,suppress,1u);
            at(0x32d572u);
        }
        return pc(0x32d5c3u);
    }

    at(0x32d4c9u); g[ecx]=local(precision);
    at(0x32d4ccu); flags.minus(g[ecx],0xffffffffu,4);
    at(0x32d4cfu);
    if (flags.zf) {
        at(0x32d4d1u); g[ecx]=0x7fffffffu;
    }
    advance_arguments(0x32d4d6u);
    at(0x32d4dau); flags.logic(local(flags_word,2)&0x810u,2);
    at(0x32d4e0u); g[eax]=local(arguments);
    at(0x32d4e3u); g[eax]=read(g[eax]-4u);
    store(0x32d4e6u,pointer,eax);
    at(0x32d4e9u);
    if (flags.zf) {
        at(0x32d736u); flags.logic(g[eax],4);
        at(0x32d738u);
        if (flags.zf) {
            at(0x32d73au); write(0x32d73au,pointer,null_narrow);
        }
        at(0x32d741u); g[eax]=local(pointer);
        at(0x32d744u);
        for (;;) {
            at(0x32d74du); flags.logic(g[ecx],4);
            at(0x32d74fu);
            if (flags.zf) break;
            at(0x32d746u); g[ecx]=flags.increment(g[ecx],4,true);
            at(0x32d747u); flags.minus(read(g[eax],1),0,1);
            at(0x32d74au);
            if (flags.zf) break;
            at(0x32d74cu); g[eax]=flags.increment(g[eax],4,false);
        }
        at(0x32d751u); g[eax]=flags.minus(g[eax],local(pointer),4);
        at(0x32d754u);
        return save_length;
    }

    at(0x32d4efu); flags.logic(g[eax],4);
    at(0x32d4f1u);
    if (flags.zf) {
        at(0x32d4f3u); write(0x32d4f3u,pointer,null_wide);
    }
    at(0x32d4fau); g[eax]=local(pointer);
    at(0x32d4fdu); write(0x32d4fdu,wide,1);
    at(0x32d504u);
    for (;;) {
        at(0x32d728u); flags.logic(g[ecx],4);
        at(0x32d72au);
        if (flags.zf) break;
        at(0x32d71fu); g[ecx]=flags.increment(g[ecx],4,true);
        at(0x32d720u); flags.minus(read(g[eax],2),0,2);
        at(0x32d724u);
        if (flags.zf) break;
        at(0x32d726u); g[eax]=flags.increment(g[eax],4,false);
        at(0x32d727u); g[eax]=flags.increment(g[eax],4,false);
    }
    at(0x32d72cu); g[eax]=flags.minus(g[eax],local(pointer),4);
    at(0x32d72fu);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // Preserve the physical flags observed between the shift and its jump.
    auto condition=((flags.bits()&0xd5u)<<8u)|((flags.bits()>>11u)&1u);
    unsigned overflow;
    asm volatile("addb $127,%%al;sahf;sarl $1,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                 : "+&a"(condition),"=&d"(overflow),"+&r"(g[eax]) :: "cc");
    flags.load((condition&0xd5u)|((overflow&1u)<<11u));
#else
    g[eax]=flags.right(g[eax],1,4,true);
#endif
    at(0x32d731u);
    return save_length;
}

} // namespace halo2::native_tu15_crt_stdio

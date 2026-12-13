#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Process one modifier or ordinary byte selected by the live format table.
// Every admitted handler resumes at the parser's shared format fetch.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Emit>
std::uint32_t apply_parser_grammar(State& state, std::uint32_t entry, Emit emit) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto fetch = pc(0x32d9aau);
    constexpr auto locale_table = Address::data(0x46e8e0u, 0x469820u);
    constexpr std::uint32_t stream = 8u;
    constexpr std::uint32_t format_cursor = 0xcu;
    constexpr std::uint32_t argument_cursor = 0x10u;
    constexpr std::uint32_t format_flags = 0u - 4u;
    constexpr std::uint32_t flag_high_byte = format_flags + 1u;
    constexpr std::uint32_t precision = 0u - 8u;
    constexpr std::uint32_t count = 0u - 0x14u;
    constexpr std::uint32_t prefix_length = 0u - 0x1cu;
    constexpr std::uint32_t width = 0u - 0x20u;
    constexpr std::uint32_t wide = 0u - 0x24u;
    constexpr std::uint32_t suppress = 0u - 0x30u;
    constexpr std::uint32_t transition = 0u - 0x34u;
    constexpr std::uint32_t argument_width = 0u - 0x38u;

    Port<State,true,Literal> port{state,nullptr,nullptr,{}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned size = 4u) {
        return physics_step_detail::r(state.memory,address,size);
    };
    const auto local = [&](std::uint32_t offset, unsigned size = 4u) { return read(g[ebp] + offset,size); };
    const auto signed_byte = [](std::uint32_t value) {
        return std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(value)));
    };
    const auto store = [&](std::uint32_t site, std::uint32_t offset, unsigned reg) {
        at(site);
        physics_step_detail::w(state.memory,state.observe,pc(site),g[ebp] + offset,4,g[reg]);
    };
    // A memory-destination arithmetic instruction commits its flags with
    // the store. A fault preserves the incoming flags; observers see both.
    const auto modify = [&](std::uint32_t site, std::uint32_t offset, unsigned size, auto compute) {
        at(site);
        auto completed = flags;
        const auto value = compute(completed,local(offset,size));
        const auto address = g[ebp] + offset;
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
                flags = completed;
                state.observe(record);
            };
            physics_step_detail::w(state.memory,commit,pc(site),address,size,value);
        } else {
            physics_step_detail::w(state.memory,state.observe,pc(site),address,size,value);
            flags = completed;
        }
    };
    const auto set_flag = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t mask, unsigned size = 4u) {
        modify(site,offset,size,[&](auto& f, auto value) { return f.logic(value | mask,size); });
    };
    const auto clear_flag = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t mask, unsigned size = 4u) {
        modify(site,offset,size,[&](auto& f, auto value) { return f.logic(value & mask,size); });
    };
    const auto consume_argument = [&](std::uint32_t advance, std::uint32_t pointer, std::uint32_t load,
                                      std::uint32_t test, std::uint32_t save, std::uint32_t branch,
                                      std::uint32_t offset) {
        modify(advance,argument_cursor,4,[](auto& f, auto value) { return f.plus(value,4u,4); });
        at(pointer); g[eax] = local(argument_cursor);
        at(load); g[eax] = read(g[eax] - 4u);
        at(test); flags.logic(g[eax],4);
        store(save,offset,eax);
        at(branch);
        return flags.sf != flags.of;
    };
    const auto append_digit = [&](std::uint32_t load, std::uint32_t digit, std::uint32_t scale,
                                  std::uint32_t append, std::uint32_t save, std::uint32_t jump,
                                  std::uint32_t offset) {
        at(load); g[eax] = local(offset);
        at(digit); g[ecx] = signed_byte(g[ebx]);
        at(scale); g[eax] *= 5u;
        at(append); g[eax] = g[eax] * 2u + g[ecx] - '0';
        store(save,offset,eax);
        at(jump);
    };
    const auto emit_byte = [&](std::uint32_t load, std::uint32_t total, std::uint32_t byte,
                               std::uint32_t call, std::uint32_t resume) {
        at(load); g[ecx] = local(stream);
        at(total); g[esi] = g[ebp] + count;
        at(byte); state.set(eax,g[ebx],1,0);
        at(call); native_crt_stack::push(state,pc(call),pc(resume));
        emit(state);
    };

    switch (entry) {
    case pc(0x32d2ccu):
        at(0x32d2ccu); g[eax] = flags.logic(0,4);
        set_flag(0x32d2ceu,precision,0xffffffffu);
        store(0x32d2d2u,argument_width,eax);
        store(0x32d2d5u,suppress,eax);
        store(0x32d2d8u,width,eax);
        store(0x32d2dbu,prefix_length,eax);
        store(0x32d2deu,format_flags,eax);
        store(0x32d2e1u,wide,eax);
        at(0x32d2e4u);
        return fetch;

    case pc(0x32d2e9u):
        at(0x32d2e9u); g[eax] = signed_byte(g[ebx]);
        at(0x32d2ecu); g[eax] = flags.minus(g[eax],0x20u,4);
        at(0x32d2efu);
        if (flags.zf) {
            set_flag(0x32d32cu,format_flags,2u);
            at(0x32d330u);
            return fetch;
        }
        at(0x32d2f1u); g[eax] = flags.minus(g[eax],3u,4);
        at(0x32d2f4u);
        if (flags.zf) {
            set_flag(0x32d323u,format_flags,0x80u,1);
            at(0x32d327u);
            return fetch;
        }
        at(0x32d2f6u); g[eax] = flags.minus(g[eax],8u,4);
        at(0x32d2f9u);
        if (flags.zf) {
            set_flag(0x32d31au,format_flags,1u);
            at(0x32d31eu);
            return fetch;
        }
        at(0x32d2fbu); g[eax] = flags.increment(g[eax],4,true);
        at(0x32d2fcu); g[eax] = flags.increment(g[eax],4,true);
        at(0x32d2fdu);
        if (flags.zf) {
            set_flag(0x32d311u,format_flags,4u);
            at(0x32d315u);
            return fetch;
        }
        at(0x32d2ffu); g[eax] = flags.minus(g[eax],3u,4);
        at(0x32d302u);
        if (flags.zf) {
            set_flag(0x32d308u,format_flags,8u);
            at(0x32d30cu);
        }
        return fetch;

    case pc(0x32d335u):
        at(0x32d335u); flags.minus(g[ebx],'*',1);
        at(0x32d338u);
        if (!flags.zf) {
            append_digit(0x32d35bu,0x32d35eu,0x32d361u,0x32d364u,0x32d368u,0x32d36bu,width);
        } else if (consume_argument(0x32d33au,0x32d33eu,0x32d341u,0x32d344u,0x32d346u,0x32d349u,width)) {
            set_flag(0x32d34fu,format_flags,4u);
            modify(0x32d353u,width,4,[](auto& f, auto value) { return f.minus(0,value,4); });
            at(0x32d356u);
        }
        return fetch;

    case pc(0x32d370u):
        clear_flag(0x32d370u,precision,0);
        at(0x32d374u);
        return fetch;

    case pc(0x32d379u):
        at(0x32d379u); flags.minus(g[ebx],'*',1);
        at(0x32d37cu);
        if (!flags.zf) {
            append_digit(0x32d39cu,0x32d39fu,0x32d3a2u,0x32d3a5u,0x32d3a9u,0x32d3acu,precision);
        } else if (consume_argument(0x32d37eu,0x32d382u,0x32d385u,0x32d388u,0x32d38au,0x32d38du,precision)) {
            set_flag(0x32d393u,precision,0xffffffffu);
            at(0x32d397u);
        }
        return fetch;

    case pc(0x32d3b1u):
        at(0x32d3b1u); flags.minus(g[ebx],'I',1);
        at(0x32d3b4u);
        if (!flags.zf) {
            at(0x32d3b6u); flags.minus(g[ebx],'h',1);
            at(0x32d3b9u);
            if (flags.zf) {
                set_flag(0x32d3dbu,format_flags,0x20u);
                at(0x32d3dfu);
                return fetch;
            }
            at(0x32d3bbu); flags.minus(g[ebx],'l',1);
            at(0x32d3beu);
            if (flags.zf) {
                set_flag(0x32d3d2u,format_flags,0x10u);
                at(0x32d3d6u);
                return fetch;
            }
            at(0x32d3c0u); flags.minus(g[ebx],'w',1);
            at(0x32d3c3u);
            if (flags.zf) {
                set_flag(0x32d3c9u,flag_high_byte,8u,1);
                at(0x32d3cdu);
            }
            return fetch;
        }
        {
            const auto numeric_size = [&](std::uint32_t first_test, std::uint32_t first_jump,
                                          std::uint32_t second_test, std::uint32_t second_jump,
                                          unsigned first, unsigned second) {
                at(first_test); flags.minus(g[eax],first,1);
                at(first_jump);
                if (!flags.zf) return false;
                at(second_test); flags.minus(read(g[edi] + 1u,1),second,1);
                at(second_jump);
                return flags.zf;
            };
            at(0x32d3e4u); state.set(eax,read(g[edi],1),1,0);
            if (numeric_size(0x32d3e6u,0x32d3e8u,0x32d3eau,0x32d3eeu,'6','4')) {
                at(0x32d3f0u); g[edi] = flags.increment(g[edi],4,false);
                at(0x32d3f1u); g[edi] = flags.increment(g[edi],4,false);
                set_flag(0x32d3f2u,flag_high_byte,0x80u,1);
                store(0x32d3f6u,format_cursor,edi);
                at(0x32d3f9u);
                return fetch;
            }
            if (numeric_size(0x32d3feu,0x32d400u,0x32d402u,0x32d406u,'3','2')) {
                at(0x32d408u); g[edi] = flags.increment(g[edi],4,false);
                at(0x32d409u); g[edi] = flags.increment(g[edi],4,false);
                clear_flag(0x32d40au,flag_high_byte,0x7fu,1);
                store(0x32d40eu,format_cursor,edi);
                at(0x32d411u);
                return fetch;
            }
            constexpr std::uint32_t comparisons[]{0x32d416u,0x32d41eu,0x32d426u,0x32d42eu,0x32d436u,0x32d43eu};
            constexpr std::uint32_t branches[]{0x32d418u,0x32d420u,0x32d428u,0x32d430u,0x32d438u,0x32d440u};
            constexpr char integer_types[] = "diouxX";
            for (unsigned n = 0; n < 6; ++n) {
                at(comparisons[n]); flags.minus(g[eax],integer_types[n],1);
                at(branches[n]);
                if (flags.zf) return fetch;
            }
            clear_flag(0x32d446u,transition,0);
        }
        [[fallthrough]];

    case pc(0x32d44au):
        at(0x32d44au); g[ecx] = read(locale_table);
        clear_flag(0x32d450u,wide,0);
        at(0x32d454u); g[eax] = g[ebx] & 0xffu;
        at(0x32d457u); flags.logic(read(g[ecx] + g[eax] * 2u + 1u,1) & 0x80u,1);
        at(0x32d45cu);
        if (!flags.zf) {
            emit_byte(0x32d45eu,0x32d461u,0x32d464u,0x32d466u,0x32d46bu);
            at(0x32d46bu); state.set(ebx,read(g[edi],1),1,0);
            at(0x32d46du); g[edi] = flags.increment(g[edi],4,false);
            store(0x32d46eu,format_cursor,edi);
        }
        emit_byte(0x32d471u,0x32d474u,0x32d477u,0x32d479u,0x32d47eu);
        at(0x32d47eu);
        return fetch;

    default:
        throw std::runtime_error("Unverified CRT parser grammar entry");
    }
}

} // namespace halo2::native_tu15_crt_stdio

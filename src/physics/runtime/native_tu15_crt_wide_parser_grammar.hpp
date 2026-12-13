#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Process one wide format modifier or literal. Literal emission leaves its
// saved argument on the stack for the parser's existing cleanup continuation.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Emit>
std::uint32_t apply_wide_parser_grammar(State& state, std::uint32_t entry, Emit emit) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    constexpr auto fetch = pc(0x32e2b2u);
    constexpr auto after_literal = pc(0x32e2b1u);
    constexpr auto stream = 8u;
    constexpr auto format_cursor = 0xcu;
    constexpr auto argument_cursor = 0x10u;
    constexpr auto format_flags = 0u - 4u;
    constexpr auto high_flags = format_flags + 1u;
    constexpr auto precision = 0u - 8u;
    constexpr auto count = 0u - 0x14u;
    constexpr auto prefix_length = 0u - 0x18u;
    constexpr auto wide = 0u - 0x1cu;
    constexpr auto width = 0u - 0x20u;
    constexpr auto suppress = 0u - 0x34u;
    constexpr auto transition = 0u - 0x3cu;
    constexpr auto argument_width = 0u - 0x40u;

    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned size = 4u) {
        return physics_step_detail::r(state.memory, address, size);
    };
    const auto local = [&](std::uint32_t offset) { return read(g[ebp] + offset); };
    const auto store = [&](std::uint32_t site, std::uint32_t offset, unsigned reg) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, pc(site), g[ebp] + offset, 4, g[reg]);
    };
    const auto modify = [&](std::uint32_t site, std::uint32_t offset, unsigned size, auto compute) {
        at(site);
        const auto address = g[ebp] + offset;
        auto completed = flags;
        const auto value = compute(completed, read(address, size));
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
                flags = completed;
                state.observe(record);
            };
            physics_step_detail::w(state.memory, commit, pc(site), address, size, value);
        } else {
            physics_step_detail::w(state.memory, {}, pc(site), address, size, value);
            flags = completed;
        }
    };
    const auto set_flag = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t mask, unsigned size = 4u) {
        modify(site, offset, size, [&](auto& f, auto value) { return f.logic(value | mask, size); });
    };
    const auto set_reg_flag = [&](std::uint32_t site, unsigned reg) {
        modify(site, format_flags, 4, [&](auto& f, auto value) { return f.logic(value | g[reg], 4); });
    };
    const auto clear_flag = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t mask, unsigned size = 4u) {
        modify(site, offset, size, [&](auto& f, auto value) { return f.logic(value & mask, size); });
    };
    const auto consume_argument = [&](std::uint32_t advance, std::uint32_t pointer, std::uint32_t load,
                                      std::uint32_t test, std::uint32_t save, std::uint32_t branch,
                                      std::uint32_t offset) {
        modify(advance, argument_cursor, 4, [](auto& f, auto value) { return f.plus(value, 4u, 4); });
        at(pointer); g[eax] = local(argument_cursor);
        at(load); g[eax] = read(g[eax] - 4u);
        at(test); flags.logic(g[eax], 4);
        store(save, offset, eax);
        at(branch);
        return flags.sf != flags.of;
    };
    const auto append_digit = [&](std::uint32_t load, std::uint32_t digit, std::uint32_t scale,
                                  std::uint32_t append, std::uint32_t save, std::uint32_t jump,
                                  std::uint32_t offset) {
        at(load); g[eax] = local(offset);
        at(digit); g[ecx] = g[ebx] & 0xffffu;
        at(scale); g[eax] *= 5u;
        at(append); g[eax] = g[eax] * 2u + g[ecx] - '0';
        store(save, offset, eax);
        at(jump);
    };

    switch (entry) {
    case pc(0x32dba1u):
        at(0x32dba1u); g[eax] = flags.logic(0u, 4);
        set_flag(0x32dba3u, precision, 0xffffffffu);
        store(0x32dba7u, argument_width, eax);
        store(0x32dbaau, suppress, eax);
        store(0x32dbadu, width, eax);
        store(0x32dbb0u, prefix_length, eax);
        store(0x32dbb3u, format_flags, eax);
        store(0x32dbb6u, wide, eax);
        at(0x32dbb9u);
        return fetch;

    case pc(0x32dbbeu):
        at(0x32dbbeu); g[eax] = g[ebx] & 0xffffu;
        at(0x32dbc1u); g[eax] = flags.minus(g[eax], g[esi], 4);
        at(0x32dbc3u);
        if (flags.zf) {
            set_reg_flag(0x32dc00u, edi);
            at(0x32dc03u);
            return fetch;
        }
        at(0x32dbc5u); g[eax] = flags.minus(g[eax], 3u, 4);
        at(0x32dbc8u);
        if (flags.zf) {
            set_flag(0x32dbf7u, format_flags, 0x80u, 1);
            at(0x32dbfbu);
            return fetch;
        }
        at(0x32dbcau); g[eax] = flags.minus(g[eax], 8u, 4);
        at(0x32dbcdu);
        if (flags.zf) {
            set_flag(0x32dbeeu, format_flags, 1u);
            at(0x32dbf2u);
            return fetch;
        }
        at(0x32dbcfu); g[eax] = flags.minus(g[eax], g[edi], 4);
        at(0x32dbd1u);
        if (flags.zf) {
            set_flag(0x32dbe5u, format_flags, 4u);
            at(0x32dbe9u);
            return fetch;
        }
        at(0x32dbd3u); g[eax] = flags.minus(g[eax], 3u, 4);
        at(0x32dbd6u);
        if (flags.zf) {
            set_flag(0x32dbdcu, format_flags, 8u);
            at(0x32dbe0u);
        }
        return fetch;

    case pc(0x32dc08u):
        at(0x32dc08u); flags.minus(g[ebx], '*', 2);
        at(0x32dc0cu);
        if (!flags.zf) {
            append_digit(0x32dc2fu, 0x32dc32u, 0x32dc35u, 0x32dc38u, 0x32dc3cu, 0x32dc3fu, width);
        } else if (consume_argument(0x32dc0eu, 0x32dc12u, 0x32dc15u, 0x32dc18u, 0x32dc1au, 0x32dc1du, width)) {
            set_flag(0x32dc23u, format_flags, 4u);
            modify(0x32dc27u, width, 4, [](auto& f, auto value) { return f.minus(0u, value, 4); });
            at(0x32dc2au);
        }
        return fetch;

    case pc(0x32dc44u):
        clear_flag(0x32dc44u, precision, 0u);
        at(0x32dc48u);
        return fetch;

    case pc(0x32dc4du):
        at(0x32dc4du); flags.minus(g[ebx], '*', 2);
        at(0x32dc51u);
        if (!flags.zf) {
            append_digit(0x32dc71u, 0x32dc74u, 0x32dc77u, 0x32dc7au, 0x32dc7eu, 0x32dc81u, precision);
        } else if (consume_argument(0x32dc53u, 0x32dc57u, 0x32dc5au, 0x32dc5du, 0x32dc5fu, 0x32dc62u, precision)) {
            set_flag(0x32dc68u, precision, 0xffffffffu);
            at(0x32dc6cu);
        }
        return fetch;

    case pc(0x32dc86u):
        at(0x32dc86u); g[eax] = g[ebx] & 0xffffu;
        at(0x32dc89u); flags.minus(g[eax], 'I', 4);
        at(0x32dc8cu);
        if (!flags.zf) {
            at(0x32dc8eu); flags.minus(g[eax], 'h', 4);
            at(0x32dc91u);
            if (flags.zf) {
                set_reg_flag(0x32dcb3u, esi);
                at(0x32dcb6u);
                return fetch;
            }
            at(0x32dc93u); flags.minus(g[eax], 'l', 4);
            at(0x32dc96u);
            if (flags.zf) {
                set_flag(0x32dcaau, format_flags, 0x10u);
                at(0x32dcaeu);
                return fetch;
            }
            at(0x32dc98u); flags.minus(g[eax], 'w', 4);
            at(0x32dc9bu);
            if (flags.zf) {
                set_flag(0x32dca1u, high_flags, 8u, 1);
                at(0x32dca5u);
            }
            return fetch;
        }
        {
            const auto integer_suffix = [&](std::uint32_t first_test, std::uint32_t first_jump,
                                            std::uint32_t reload, std::uint32_t second_test,
                                            std::uint32_t second_jump, unsigned first, unsigned second) {
                at(first_test); flags.minus(g[eax], first, 2);
                at(first_jump);
                if (!flags.zf) return false;
                at(reload); g[ecx] = local(format_cursor);
                at(second_test); flags.minus(read(g[ecx] + 2u, 2), second, 2);
                at(second_jump);
                return flags.zf;
            };
            const auto advance_format = [&](std::uint32_t site) {
                modify(site, format_cursor, 4, [](auto& f, auto value) { return f.plus(value, 4u, 4); });
            };
            at(0x32dcbbu); g[eax] = local(format_cursor);
            at(0x32dcbeu); state.set(eax, read(g[eax], 2), 2, 0);
            if (integer_suffix(0x32dcc1u, 0x32dcc5u, 0x32dcc7u, 0x32dccau, 0x32dccfu, '6', '4')) {
                advance_format(0x32dcd1u);
                set_flag(0x32dcd5u, high_flags, 0x80u, 1);
                at(0x32dcd9u);
                return fetch;
            }
            if (integer_suffix(0x32dcdeu, 0x32dce2u, 0x32dce4u, 0x32dce7u, 0x32dcecu, '3', '2')) {
                advance_format(0x32dceeu);
                clear_flag(0x32dcf2u, high_flags, 0x7fu, 1);
                at(0x32dcf6u);
                return fetch;
            }
            constexpr std::uint32_t tests[]{0x32dcfbu, 0x32dd05u, 0x32dd0fu, 0x32dd19u, 0x32dd23u, 0x32dd2du};
            constexpr std::uint32_t branches[]{0x32dcffu, 0x32dd09u, 0x32dd13u, 0x32dd1du, 0x32dd27u, 0x32dd31u};
            constexpr char integer_types[] = "diouxX";
            for (unsigned n = 0; n < 6; ++n) {
                at(tests[n]); flags.minus(g[eax], integer_types[n], 2);
                at(branches[n]);
                if (flags.zf) return fetch;
            }
            clear_flag(0x32dd37u, transition, 0u);
        }
        [[fallthrough]];

    case pc(0x32dd3bu):
        at(0x32dd3bu); g[eax] = local(stream);
        at(0x32dd3eu); native_crt_stack::push(state, pc(0x32dd3eu), g[ebx]);
        at(0x32dd3fu); g[esi] = g[ebp] + count;
        at(0x32dd42u); physics_step_detail::w(state.memory, state.observe, pc(0x32dd42u), g[ebp] + wide, 4, 1u);
        at(0x32dd49u); native_crt_stack::push(state, pc(0x32dd49u), pc(0x32dd4eu));
        emit(state);
        at(0x32dd4eu);
        return after_literal;

    default:
        throw std::runtime_error("Unverified wide CRT parser grammar entry");
    }
}

} // namespace halo2::native_tu15_crt_stdio

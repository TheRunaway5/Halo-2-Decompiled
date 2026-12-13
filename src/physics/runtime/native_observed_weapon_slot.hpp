#pragma once

#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_entity_dirty_frame.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_observed_weapon_slot {

// Resolve the signed object-relative node array and its 52-byte entry.
template<bool Literal, class State>
void object_node(State &state) {
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = port.gp;
    auto &flags = port.flags;
    g[ecx] = port.read(0xbac00u, 0x4ecbd0u, 4u);
    g[edx] = port.read(0xbac06u, g[ecx] + 0x44u, 4u);
    port.at(0xbac09u); g[eax] = flags.logic(g[eax] & 0xffffu, 4u);
    port.at(0xbac0eu); g[eax] *= 3u;
    g[ecx] = port.read(0xbac11u, g[edx] + 4u * g[eax] + 8u, 4u);
    g[eax] = sx16(port.read(0xbac15u, g[esp] + 4u, 2u));
    g[edx] = sx16(port.read(0xbac1au, g[ecx] + 0x116u, 2u));
    port.at(0xbac21u); g[eax] = flags.product(g[eax], 0x34u);
    port.at(0xbac24u); g[edx] = flags.plus(g[edx], g[ecx], 4u);
    port.at(0xbac26u); g[eax] = flags.plus(g[eax], g[edx], 4u);
    port.ret(0xbac28u, 4u);
}

// D7FB0 selects the authored weapon action route from the variant bytes.
template<bool Literal, class State>
void action_route(State &state) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = port.gp;
    auto &flags = port.flags;
    const auto field = [&](std::uint32_t pc, unsigned offset) {
        const auto value = port.read(pc, g[edx] + offset, 1u);
        return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
    };
    const auto clear_route = [&] {
        port.at(0xd7fc8u); g[eax] = flags.logic(0, 4u);
        port.ret(0xd7fcau, 0u);
    };
    g[ecx] = field(0xd7fb0u, 0x30u);
    port.at(0xd7fb4u); g[eax] = flags.logic(0xffffffffu, 4u);
    port.at(0xd7fb7u); g[ecx] = flags.minus(g[ecx], 0, 4u);
    port.at(0xd7fbau);
    if (!flags.zf) {
        port.at(0xd7fbcu); g[ecx] = flags.increment(g[ecx], 4u, true);
        port.at(0xd7fbdu);
        if (flags.zf) {
            clear_route();
            return;
        }
        port.at(0xd7fbfu); g[ecx] = flags.increment(g[ecx], 4u, true);
        port.at(0xd7fc0u);
        if (flags.zf) {
            port.at(0xd7fc2u); g[eax] = 2u;
            port.ret(0xd7fc7u, 0u);
            return;
        }
    } else {
        g[ecx] = field(0xd7fcbu, 0x2fu);
        port.at(0xd7fcfu); g[ecx] = flags.minus(g[ecx], 0, 4u);
        port.at(0xd7fd2u);
        if (flags.zf) {
            port.at(0xd7feeu); g[eax] = 1u;
        } else {
            port.at(0xd7fd4u); g[ecx] = flags.increment(g[ecx], 4u, true);
            port.at(0xd7fd5u);
            if (flags.zf) {
                flags.minus(port.read(0xd7fd7u, g[edx] + 0x2cu, 2u), g[eax] & 0xffffu, 2u);
                port.at(0xd7fdbu);
                if (!flags.zf) {
                    g[ecx] = port.read(0xd7fddu, g[edx] + 0x2eu, 1u);
                    port.at(0xd7fe0u); g[eax] = 1u;
                    port.at(0xd7fe5u); g[eax] = flags.shift(g[eax], g[ecx] & 0xffu, 4u);
                    port.at(0xd7fe7u); flags.logic(g[eax] & 0x181fu, 4u);
                    port.at(0xd7fecu);
                    if (flags.zf) {
                        port.at(0xd7feeu); g[eax] = 1u;
                        port.ret(0xd7ff3u, 0u);
                        return;
                    }
                }
                clear_route();
                return;
            }
        }
    }
    port.ret(0xd7ff3u, 0u);
}

template<bool Literal, class State>
void mark_attached_dirty(State &state) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    native_tu15_entity_dirty_detail::dispatch(state, [](auto pc) { return pc; },
        [&](auto pc) { p.at(pc); });
}

// D04D0. Resolve a weapon slot's signed ordinal from the unit datum. The
// absent slot returns zero in AX and preserves the incoming high half.
template<bool Literal, class State>
void ordinal(State &state) {
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.at(0xd04d0u); p.flags.minus(g[ecx] & 0xffffu, 0xffffu, 2u);
    p.at(0xd04d4u);
    if (p.flags.zf) {
        p.at(0xd04f8u); state.set(eax, p.flags.logic(0u, 2u), 2u);
        p.ret(0xd04fbu, 0u);
        return;
    }

    g[edx] = p.read(0xd04d6u, 0x4ecbd0u, 4u);
    g[edx] = p.read(0xd04dcu, g[edx] + 0x44u, 4u);
    p.at(0xd04dfu); g[eax] = p.flags.logic(g[eax] & 0xffffu, 4u);
    p.at(0xd04e4u); g[eax] *= 3u;
    g[edx] = p.read(0xd04e7u, g[edx] + g[eax] * 4u + 8u, 4u);
    p.at(0xd04ebu); g[ecx] = sx16(g[ecx]);
    const auto value = p.read(0xd04eeu, g[edx] + g[ecx] + 0x23eu, 1u);
    state.set(eax, (value ^ 0x80u) - 0x80u, 2u);
    p.ret(0xd04f7u, 0u);
}

// D0EF0. Advance the unit's slot sequence and flag its attached object.
template<bool Literal, class State, class SetObjectFlag>
void advance_sequence(State &state, SetObjectFlag set_object_flag) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        p.at(pc);
        native_crt_stack::push(state, pc, value);
    };

    g[ecx] = p.read(0xd0ef0u, 0x4f3218u, 4u);
    p.flags.minus(p.read(0xd0ef6u, g[ecx] + 0xcu, 1u), 4u, 1u);
    p.at(0xd0efau);
    if (!p.flags.zf) {
        p.at(0xd0efcu); g[eax] = p.flags.logic(g[eax] & 0xffffu, 4u);
        push(0xd0f01u, g[esi]);
        g[esi] = p.read(0xd0f02u, 0x4ecbd0u, 4u);
        g[edx] = p.read(0xd0f08u, g[esi] + 0x44u, 4u);
        p.at(0xd0f0bu); g[eax] *= 3u;
        p.at(0xd0f0eu); g[eax] = p.flags.shift(g[eax], 2u, 4u);
        g[edx] = p.read(0xd0f11u, g[edx] + g[eax] + 8u, 4u);
        p.at(0xd0f15u); g[ecx] = p.flags.logic(0u, 4u);
        state.set(ecx, p.read(0xd0f17u, g[edx] + 0x210u, 1u), 1u);
        p.at(0xd0f1du); state.set(ecx, p.flags.increment(g[ecx] & 0xffu, 1u, false), 1u);
        p.at(0xd0f1fu); g[ecx] = p.flags.logic(g[ecx] & 0xfu, 4u);
        p.at(0xd0f22u); p.flags.minus(g[ecx] & 0xffffu, 0xffffu, 2u);
        p.at(0xd0f27u);
        if (p.flags.zf) {
            p.at(0xd0f29u); g[ecx] = p.flags.logic(0u, 4u);
        }
        p.store(0xd0f2bu, g[edx] + 0x210u, 2u, g[ecx]);
        p.store(0xd0f32u, g[edx] + 0x214u, 2u, g[ecx]);
        g[ecx] = p.read(0xd0f39u, g[esi] + 0x44u, 4u);
        g[eax] = p.read(0xd0f3cu, g[eax] + g[ecx] + 8u, 4u);
        g[eax] = p.read(0xd0f40u, g[eax] + 0xd4u, 4u);
        p.at(0xd0f46u); p.flags.minus(g[eax], 0xffffffffu, 4u);
        g[esi] = p.pop(0xd0f49u);
        p.at(0xd0f4au);
        if (!p.flags.zf) {
            push(0xd0f4cu, 0x2000u);
            push(0xd0f51u, g[eax]);
            push(0xd0f52u, 0xd0f57u);
            p.enter(0xb7e50u, set_object_flag);
        }
    }
    p.ret(0xd0f57u, 0u);
}

// 1123B0 asks the body animation resolver whether the requested equip
// label exists. Its scoped symbol mapping belongs to this child call.
template<bool Literal, class State, class ResolveAnimation>
void equip_label_matches(State &state, ResolveAnimation resolve_animation) {
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        p.at(pc);
        native_crt_stack::push(state, pc, value);
    };
    p.at(0x1123b0u); g[esp] = p.flags.minus(g[esp], 0x24u, 4u);
    g[ecx] = p.read(0x1123b3u, 0x4ecbd0u, 4u);
    g[edx] = p.read(0x1123b9u, g[ecx] + 0x44u, 4u);
    p.at(0x1123bcu); g[eax] = p.flags.logic(g[eax] & 0xffffu, 4u);
    p.at(0x1123c1u); g[eax] *= 3u;
    g[ecx] = p.read(0x1123c4u, g[edx] + g[eax] * 4u + 8u, 4u);
    g[edx] = p.read(0x1123c8u, g[esp] + 0x30u, 4u);
    p.at(0x1123ccu); g[eax] = g[esp];
    push(0x1123cfu, g[eax]);
    g[eax] = p.read(0x1123d0u, g[esp] + 0x30u, 4u);
    push(0x1123d4u, 2u);
    push(0x1123d6u, 0x0400000cu);
    push(0x1123dbu, g[edx]);
    g[edx] = p.read(0x1123dcu, g[esp] + 0x38u, 4u);
    push(0x1123e0u, g[eax]);
    g[eax] = sx16(p.read(0x1123e1u, g[ecx] + 0x12au, 2u));
    push(0x1123e8u, g[edx]);
    p.at(0x1123e9u); g[eax] = p.flags.plus(g[eax], g[ecx], 4u);
    p.at(0x1123ebu); g[ecx] = g[esp] + 0x1cu;
    p.at(0x1123efu); g[edx] = g[esp] + 0x2cu;
    p.store(0x1123f3u, g[esp] + 0x18u, 2u, 0xffffu);
    p.store(0x1123fau, g[esp] + 0x1au, 2u, 0xffffu);
    {
        constexpr auto site = 0x112401u;
        p.at(site);
        const auto context = physics_step_detail::r(state.memory, g[esp] + 4u, 4u);
        const SourceWeaponAnimationQueryScopeTu15 query(state.memory, 0x112406u, context);
        native_crt_stack::push(state, site, 0x112406u);
        p.enter(0x1d46a0u, resolve_animation);
    }
    p.flags.minus(p.read(0x112406u, g[esp] + 2u, 2u), 0xffffu, 2u);
    p.at(0x11240cu); state.set(eax, !p.flags.zf, 1u);
    p.at(0x11240fu); g[esp] = p.flags.plus(g[esp], 0x24u, 4u);
    p.ret(0x112412u, 12u);
}

// CFB80. Check whether the candidate weapon fits the unit's current seat
// and requested label. A wildcard label is replaced in the original
// argument word before the matching child can inspect it.
template<bool Literal, class State, class LabelMatches>
void weapon_eligible(State &state, LabelMatches label_matches) {
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        p.at(pc);
        native_crt_stack::push(state, pc, value);
    };

    g[ecx] = p.read(0xcfb80u, g[esp] + 4u, 4u);
    g[eax] = p.read(0xcfb84u, g[esp] + 8u, 4u);
    push(0xcfb88u, g[ebx]);
    push(0xcfb89u, g[ebp]);
    p.at(0xcfb8au); g[ecx] = p.flags.logic(g[ecx] & 0xffffu, 4u);
    push(0xcfb90u, g[esi]);
    p.at(0xcfb91u); g[ecx] *= 3u;
    push(0xcfb94u, g[edi]);
    g[edi] = p.read(0xcfb95u, 0x4ecbd0u, 4u);
    g[esi] = p.read(0xcfb9bu, g[edi] + 0x44u, 4u);
    g[ebp] = p.read(0xcfb9eu, g[esi] + g[ecx] * 4u + 8u, 4u);
    p.at(0xcfba2u); g[edx] = p.flags.logic(g[edx] & 0xffffu, 4u);
    p.at(0xcfba8u); g[edx] *= 3u;
    g[ecx] = p.read(0xcfbabu, g[esi] + g[edx] * 4u + 8u, 4u);
    g[ecx] = p.read(0xcfbafu, g[ecx], 4u);
    g[edx] = p.read(0xcfbb1u, 0x4f0414u, 4u);
    p.at(0xcfbb7u); g[ecx] = p.flags.logic(g[ecx] & 0xffffu, 4u);
    p.at(0xcfbbdu); g[ecx] = p.flags.shift(g[ecx], 4u, 4u);
    g[ebx] = p.read(0xcfbc0u, g[ecx] + g[edx] + 8u, 4u);

    g[ecx] = p.read(0xcfbc4u, g[ebp] + 0x14u, 4u);
    p.at(0xcfbc7u); p.flags.minus(g[ecx], 0xffffffffu, 4u);
    p.at(0xcfbcau);
    bool has_seat = !p.flags.zf;
    if (has_seat) {
        state.set(esi, p.read(0xcfbccu, g[ebp] + 0x1fcu, 2u), 2u);
        p.at(0xcfbd3u); p.flags.minus(g[esi] & 0xffffu, 0xffffu, 2u);
        p.at(0xcfbd7u); has_seat = !p.flags.zf;
    }
    if (has_seat) {
        g[edi] = p.read(0xcfbd9u, g[edi] + 0x44u, 4u);
        p.at(0xcfbdcu); g[ecx] = p.flags.logic(g[ecx] & 0xffffu, 4u);
        p.at(0xcfbe2u); g[ecx] *= 3u;
        g[ecx] = p.read(0xcfbe5u, g[edi] + g[ecx] * 4u + 8u, 4u);
        g[ecx] = p.read(0xcfbe9u, g[ecx], 4u);
        p.at(0xcfbebu); g[ecx] = p.flags.logic(g[ecx] & 0xffffu, 4u);
        p.at(0xcfbf1u); g[ecx] = p.flags.shift(g[ecx], 4u, 4u);
        g[edx] = p.read(0xcfbf4u, g[ecx] + g[edx] + 8u, 4u);
        p.at(0xcfbf8u); g[ecx] = sx16(g[esi]);
        g[esi] = p.read(0xcfbfbu, g[edx] + 0x1ccu, 4u);
        p.at(0xcfc01u); g[ecx] = p.flags.product(g[ecx], 0xb0u);
        g[edx] = p.read(0xcfc07u, g[ecx] + g[esi], 4u);
        p.at(0xcfc0au); g[ecx] = p.flags.plus(g[ecx], g[esi], 4u);
        g[esi] = p.read(0xcfc0cu, g[ecx] + 4u, 4u);
        p.at(0xcfc0fu); g[edx] = p.flags.right(g[edx], 5u, 4u, false);
        p.at(0xcfc12u); state.set(edx, ~g[edx], 1u);
        p.at(0xcfc14u); state.set(edx, p.flags.logic(g[edx] & 1u, 1u), 1u);
        p.at(0xcfc17u);
    } else {
        p.at(0xcfc19u); g[esi] = 0x07000101u;
        p.at(0xcfc1eu); state.set(edx, p.flags.logic(0u, 1u), 1u);
    }

    p.at(0xcfc20u); p.flags.minus(g[eax], 0xffffffffu, 4u);
    p.at(0xcfc23u);
    if (!p.flags.zf) {
        p.at(0xcfc25u); p.flags.minus(g[eax], 0x07000101u, 4u);
        p.at(0xcfc2au);
    }
    if (p.flags.zf)
        p.store(0xcfc2cu, g[esp] + 0x18u, 4u, g[esi]);

    state.set(ecx, p.read(0xcfc30u, g[ebp] + 0xaau, 1u), 1u);
    p.at(0xcfc36u); g[eax] = 1u;
    p.at(0xcfc3bu); g[eax] = p.flags.shift(g[eax], g[ecx] & 0xffu, 4u);
    p.at(0xcfc3du); p.test8(g[eax] & 2u);
    p.at(0xcfc3fu);
    if (!p.flags.zf) {
        p.at(0xcfc41u); state.set(eax, 1u, 1u);
        p.at(0xcfc43u);
    } else {
        p.at(0xcfc45u); p.test8(g[edx]);
        p.at(0xcfc47u);
        if (!p.flags.zf) {
            p.at(0xcfc49u); state.set(eax, p.flags.logic(0u, 1u), 1u);
            p.at(0xcfc4bu);
        } else {
            g[ecx] = p.read(0xcfc4du, g[ebx] + 0x28cu, 4u);
            g[edx] = p.read(0xcfc53u, g[ebx] + 0x288u, 4u);
            g[eax] = p.read(0xcfc59u, g[esp] + 0x18u, 4u);
            push(0xcfc5du, g[ecx]);
            push(0xcfc5eu, g[edx]);
            push(0xcfc5fu, g[eax]);
            g[eax] = p.read(0xcfc60u, g[esp] + 0x20u, 4u);
            push(0xcfc64u, 0xcfc69u);
            p.enter(0x1123b0u, label_matches);
        }
    }
    p.flags.minus(p.read(0xcfc69u, g[ebp] + 0x13cu, 4u), 0xffffffffu, 4u);
    p.at(0xcfc70u);
    if (!p.flags.zf) {
        g[ecx] = p.read(0xcfc72u, g[ebx] + 0x12cu, 4u);
        p.at(0xcfc78u); g[ecx] = p.flags.right(g[ecx], 29u, 4u, false);
        p.at(0xcfc7bu); p.test8(g[ecx] & 1u);
        p.at(0xcfc7eu);
        if (!p.flags.zf) {
            p.at(0xcfc80u); state.set(eax, p.flags.logic(0u, 1u), 1u);
        }
    }
    g[edi] = p.pop(0xcfc82u);
    g[esi] = p.pop(0xcfc83u);
    g[ebp] = p.pop(0xcfc84u);
    g[ebx] = p.pop(0xcfc85u);
    p.ret(0xcfc86u, 8u);
}

// D0390. Walk the four unit weapon slots in the requested direction. Keep
// the best eligible slot until a preferred weapon is found. The original
// search can start at a signed out-of-range slot, so retain its index math.
template<bool Literal, class State, class IsEligible>
void select_slot(State &state, IsEligible is_eligible) {
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        p.at(pc);
        native_crt_stack::push(state, pc, value);
    };

    p.at(0xd0390u); g[esp] = p.flags.minus(g[esp], 8u, 4u);
    g[eax] = p.read(0xd0393u, g[esp] + 0xcu, 4u);
    g[edx] = p.read(0xd0397u, 0x4ecbd0u, 4u);
    g[edx] = p.read(0xd039du, g[edx] + 0x44u, 4u);
    g[ecx] = p.read(0xd03a0u, g[esp] + 0x14u, 4u);
    push(0xd03a4u, g[ebx]);
    p.at(0xd03a5u); g[eax] = p.flags.logic(g[eax] & 0xffffu, 4u);
    push(0xd03aau, g[ebp]);
    p.at(0xd03abu); g[eax] *= 3u;
    g[ebp] = p.read(0xd03aeu, g[edx] + g[eax] * 4u + 8u, 4u);
    p.at(0xd03b2u); g[eax] = p.flags.logic(0u, 4u);
    push(0xd03b4u, g[esi]);
    p.at(0xd03b5u); g[ebx] = p.flags.logic(0xffffffffu, 4u);
    p.at(0xd03b8u); p.flags.minus(g[ecx] & 0xffffu, 0xffffu, 2u);
    push(0xd03bcu, g[edi]);
    p.store(0xd03bdu, g[esp] + 0x13u, 1u, 0u);
    p.store(0xd03c2u, g[esp] + 0x14u, 4u, g[eax]);
    p.at(0xd03c6u);
    if (!p.flags.zf) {
        p.at(0xd03c8u); g[eax] = sx16(g[ecx]);
        g[ecx] = sx16(p.read(0xd03cbu, g[esp] + 0x28u, 2u));
        p.at(0xd03d0u); g[eax] += g[ecx] + 4u;
        p.at(0xd03d4u); g[eax] = p.flags.logic(g[eax] & 0x80000003u, 4u);
        p.at(0xd03d9u);
        if (p.flags.sf) {
            p.at(0xd03dbu); g[eax] = p.flags.increment(g[eax], 4u, true);
            p.at(0xd03dcu); g[eax] = p.flags.logic(g[eax] | 0xfffffffcu, 4u);
            p.at(0xd03dfu); g[eax] = p.flags.increment(g[eax], 4u, false);
        }
    }
    p.store(0xd03e0u, g[esp] + 0x24u, 4u, g[eax]);
    p.at(0xd03e4u); g[edi] = g[eax];
    p.at(0xd03e6u);

    const auto test_slot = [&] {
        g[edx] = p.read(0xd03f3u, g[ebp] + g[esi] * 4u + 0x218u, 4u);
        p.at(0xd03fau); p.flags.minus(g[edx], 0xffffffffu, 4u);
        p.at(0xd03fdu);
        if (p.flags.zf) return false;
        g[eax] = p.read(0xd0403u, g[esp] + 0x20u, 4u);
        g[ecx] = p.read(0xd0407u, g[esp] + 0x1cu, 4u);
        push(0xd040bu, g[eax]);
        push(0xd040cu, g[ecx]);
        push(0xd040du, 0xd0412u);
        p.enter(0xcfb80u, is_eligible);
        p.at(0xd0412u); p.test8(g[eax]);
        p.at(0xd0414u);
        if (p.flags.zf) return false;
        const auto equipped = p.read(0xd0416u, g[ebp] + 0x213u, 1u);
        state.set(edx, (equipped ^ 0x80u) - 0x80u, 2u);
        p.at(0xd041eu); p.flags.minus(g[edi] & 0xffffu, g[edx] & 0xffffu, 2u);
        p.at(0xd0421u);
        return !p.flags.zf;
    };

    enum class Selection { Accept, Retain, RetainPrevious, RetainNext };
    // Evaluate the selection metadata only after the eligibility child
    // returns. The object and tag pointers are live and get reloaded.
    const auto evaluate = [&] {
        g[eax] = p.read(0xd0423u, g[ebp] + g[esi] * 4u + 0x218u, 4u);
        g[edx] = p.read(0xd042au, 0x4ecbd0u, 4u);
        g[edx] = p.read(0xd0430u, g[edx] + 0x44u, 4u);
        g[ecx] = p.read(0xd0433u, g[ebp] + g[esi] * 4u + 0x228u, 4u);
        p.at(0xd043au); g[eax] = p.flags.logic(g[eax] & 0xffffu, 4u);
        p.at(0xd043fu); g[eax] *= 3u;
        g[eax] = p.read(0xd0442u, g[edx] + g[eax] * 4u + 8u, 4u);
        g[edx] = p.read(0xd0446u, g[eax], 4u);
        g[eax] = p.read(0xd0448u, 0x4f0414u, 4u);
        p.at(0xd044du); g[edx] = p.flags.logic(g[edx] & 0xffffu, 4u);
        p.at(0xd0453u); g[edx] = p.flags.shift(g[edx], 4u, 4u);
        g[edx] = p.read(0xd0456u, g[eax] + g[edx] + 8u, 4u);
        g[eax] = p.read(0xd045au, g[edx] + 0x12cu, 4u);
        p.at(0xd0460u); g[eax] = p.flags.right(g[eax], 3u, 4u, false);
        p.at(0xd0463u); state.set(eax, p.flags.logic(g[eax] & 1u, 1u), 1u);
        p.at(0xd0465u); p.flags.minus(g[ebx] & 0xffffu, 0xffffu, 2u);
        p.at(0xd0469u);
        if (p.flags.zf) return Selection::Accept;

        state.set(edx, p.read(0xd046bu, g[esp] + 0x13u, 1u), 1u);
        p.at(0xd046fu); p.test8(g[edx]);
        p.at(0xd0471u);
        if (!p.flags.zf) return Selection::Retain;
        p.at(0xd0473u); p.test8(g[eax]);
        p.at(0xd0475u);
        if (p.flags.zf) {
            p.flags.minus(p.read(0xd0477u, g[esp] + 0x28u, 2u), 0u, 2u);
            p.at(0xd047du);
            if (!p.flags.zf) return Selection::RetainPrevious;
            p.flags.minus(g[ecx], p.read(0xd047fu, g[esp] + 0x14u, 4u), 4u);
            p.at(0xd0483u); state.set(edx, !p.flags.zf && p.flags.sf == p.flags.of, 1u);
            p.at(0xd0486u); p.test8(g[edx]);
            p.at(0xd0488u);
            if (p.flags.zf) return Selection::RetainNext;
        }
        return Selection::Accept;
    };

    do {
        p.at(0xd03f0u); g[esi] = sx16(g[edi]);
        const auto selection = test_slot() ? evaluate() : Selection::Retain;
        if (selection == Selection::Accept) {
            p.at(0xd048au); g[ebx] = g[edi];
            p.store(0xd048cu, g[esp] + 0x14u, 4u, g[ecx]);
            p.store(0xd0490u, g[esp] + 0x13u, 1u, g[eax] & 0xffu);
        }
        if (selection == Selection::Accept || selection == Selection::Retain)
            p.flags.minus(p.read(0xd0494u, g[esp] + 0x28u, 2u), 0u, 2u);
        bool advance_forward = selection == Selection::RetainNext;
        if (!advance_forward) {
            p.at(0xd049au); g[edi] = g[esi] + 3u;
            p.at(0xd049du); advance_forward = p.flags.sf == p.flags.of;
        }
        if (advance_forward) {
            p.at(0xd049fu); g[edi] = g[esi] + 1u;
        }
        p.at(0xd04a2u); g[edi] = p.flags.logic(g[edi] & 0x80000003u, 4u);
        p.at(0xd04a8u);
        if (p.flags.sf) {
            p.at(0xd04aau); g[edi] = p.flags.increment(g[edi], 4u, true);
            p.at(0xd04abu); g[edi] = p.flags.logic(g[edi] | 0xfffffffcu, 4u);
            p.at(0xd04aeu); g[edi] = p.flags.increment(g[edi], 4u, false);
        }
        p.flags.minus(g[edi] & 0xffffu, p.read(0xd04afu, g[esp] + 0x24u, 2u), 2u);
        p.at(0xd04b4u);
    } while (!p.flags.zf);

    g[edi] = p.pop(0xd04bau);
    g[esi] = p.pop(0xd04bbu);
    g[ebp] = p.pop(0xd04bcu);
    p.at(0xd04bdu); state.set(eax, g[ebx], 2u);
    g[ebx] = p.pop(0xd04c0u);
    p.at(0xd04c1u); g[esp] = p.flags.plus(g[esp], 8u, 4u);
    p.ret(0xd04c4u, 16u);
}

// D1220. Remove every reference to the departing weapon, including the
// equipped slots and cached targets, then choose a new slot if needed.
template<bool Literal, class State, class Call>
void remove_weapon(State &state, Call call) {
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        p.at(pc);
        native_crt_stack::push(state, pc, value);
    };
    const auto read32 = [&](std::uint32_t pc, std::uint32_t address) { return p.read(pc, address, 4u); };
    const auto child = [&](std::uint32_t pc, std::uint32_t resume, std::uint32_t target) {
        push(pc, resume);
        p.enter(target, [&](State &active) { call(active, pc, target); });
    };
    const auto compare = [&](std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        p.flags.minus(p.read(pc, address, width), value, width);
    };

    push(0xd1220u, g[ecx]);
    g[eax] = read32(0xd1221u, g[esp] + 8u);
    g[ecx] = read32(0xd1225u, g[esp] + 0xcu);
    push(0xd1229u, g[ebx]);
    g[ebx] = read32(0xd122au, 0x4ecbd0u);
    p.at(0xd1230u); g[eax] = p.flags.logic(g[eax] & 0xffffu, 4u);
    push(0xd1235u, g[esi]);
    push(0xd1236u, g[edi]);
    p.at(0xd1237u); g[edi] = g[eax] * 3u;
    g[eax] = read32(0xd123au, g[ebx] + 0x44u);
    p.at(0xd123du); g[edi] = p.flags.shift(g[edi], 2u, 4u);
    g[esi] = read32(0xd1240u, g[eax] + g[edi] + 8u);
    g[eax] = read32(0xd1244u, g[esi] + 0x248u);
    p.at(0xd124au); g[edx] = p.flags.logic(0xffffffffu, 4u);
    p.at(0xd124du); p.flags.minus(g[eax], g[ecx], 4u);
    p.at(0xd124fu);
    if (p.flags.zf)
        p.store(0xd1251u, g[esi] + 0x248u, 4u, g[edx]);
    compare(0xd1257u, g[esi] + 0x24cu, 4u, g[ecx]);
    p.at(0xd125du);
    if (p.flags.zf)
        p.store(0xd125fu, g[esi] + 0x24cu, 4u, g[edx]);
    p.at(0xd1265u); g[eax] = g[esi] + 0x218u;
    push(0xd126bu, g[ebp]);
    p.at(0xd126cu); g[ebp] = p.flags.logic(0u, 4u);
    p.store(0xd126eu, g[esp] + 0x10u, 4u, g[eax]);
    do {
        g[eax] = read32(0xd1272u, g[esp] + 0x10u);
        compare(0xd1276u, g[eax], 4u, g[ecx]);
        p.at(0xd1278u);
        if (p.flags.zf) {
            const auto primary = p.read(0xd127au, g[esi] + 0x212u, 1u);
            g[ecx] = (primary ^ 0x80u) - 0x80u;
            p.at(0xd1281u); p.flags.minus(g[ebp], g[ecx], 4u);
            p.at(0xd1283u);
            if (p.flags.zf)
                p.store(0xd1285u, g[esi] + 0x212u, 1u, 0xffu);
            const auto secondary = p.read(0xd128cu, g[esi] + 0x213u, 1u);
            g[eax] = (secondary ^ 0x80u) - 0x80u;
            p.at(0xd1293u); p.flags.minus(g[ebp], g[eax], 4u);
            p.at(0xd1295u);
            if (p.flags.zf)
                p.store(0xd1297u, g[esi] + 0x213u, 1u, 0xffu);

            g[ecx] = read32(0xd129eu, g[ebx] + 0x44u);
            g[ecx] = read32(0xd12a1u, g[ecx] + g[edi] + 8u);
            p.at(0xd12a5u); g[eax] = sx16(g[ebp]);
            p.store(0xd12a8u, g[ecx] + g[eax] * 4u + 0x218u, 4u, g[edx]);
            g[edx] = read32(0xd12afu, g[ebx] + 0x44u);
            g[ecx] = read32(0xd12b2u, g[edx] + g[edi] + 8u);
            g[edx] = read32(0xd12b6u, g[ecx] + 0xd4u);
            p.at(0xd12bcu); p.flags.minus(g[edx], 0xffffffffu, 4u);
            p.at(0xd12bfu);
            if (!p.flags.zf) {
                p.at(0xd12c1u); g[ecx] = g[eax] + 0x12u;
                p.at(0xd12c4u); g[ebx] = 1u;
                p.at(0xd12c9u); g[ebx] = p.flags.shift(g[ebx], g[ecx] & 0xffu, 4u);
                p.at(0xd12cbu); g[ecx] = g[eax] + 0xeu;
                p.at(0xd12ceu); g[eax] = 1u;
                p.at(0xd12d3u); g[eax] = p.flags.shift(g[eax], g[ecx] & 0xffu, 4u);
                p.at(0xd12d5u); g[ebx] = p.flags.logic(g[ebx] | g[eax], 4u);
                push(0xd12d7u, g[ebx]);
                push(0xd12d8u, g[edx]);
                child(0xd12d9u, 0xd12deu, 0xb7e50u);
                g[ebx] = read32(0xd12deu, 0x4ecbd0u);
            }
            g[eax] = read32(0xd12e4u, g[esp] + 0x18u);
            child(0xd12e8u, 0xd12edu, 0xd0ef0u);
            g[ecx] = read32(0xd12edu, g[esp] + 0x1cu);
            p.at(0xd12f1u); g[edx] = p.flags.logic(0xffffffffu, 4u);
        }
        g[eax] = read32(0xd12f4u, g[esp] + 0x10u);
        p.at(0xd12f8u); g[ebp] = p.flags.increment(g[ebp], 4u, false);
        p.at(0xd12f9u); g[eax] = p.flags.plus(g[eax], 4u, 4u);
        p.at(0xd12fcu); p.flags.minus(g[ebp], 4u, 4u);
        p.store(0xd12ffu, g[esp] + 0x10u, 4u, g[eax]);
        p.at(0xd1303u);
    } while (p.flags.sf != p.flags.of);

    compare(0xd1309u, g[esi] + 0x212u, 1u, 0xffu);
    g[ebp] = p.pop(0xd1310u);
    p.at(0xd1311u);
    if (p.flags.zf) {
        g[ecx] = read32(0xd1313u, g[esp] + 0x14u);
        push(0xd1317u, 0u);
        push(0xd1319u, g[edx]);
        push(0xd131au, g[edx]);
        push(0xd131bu, g[ecx]);
        child(0xd131cu, 0xd1321u, 0xd0390u);
        g[ebx] = read32(0xd1321u, 0x4ecbd0u);
        g[ecx] = read32(0xd1327u, g[esp] + 0x18u);
        p.store(0xd132bu, g[esi] + 0x216u, 1u, g[eax] & 0xffu);
        p.at(0xd1331u); g[edx] = p.flags.logic(0xffffffffu, 4u);
    }
    compare(0xd1334u, g[esi] + 0x238u, 4u, g[ecx]);
    p.at(0xd133au);
    if (p.flags.zf)
        p.store(0xd133cu, g[esi] + 0x238u, 4u, g[edx]);
    compare(0xd1342u, g[esi] + 0x2a0u, 4u, g[ecx]);
    p.at(0xd1348u);
    if (p.flags.zf) {
        p.store(0xd134au, g[esi] + 0x2a0u, 4u, g[edx]);
        p.store(0xd1350u, g[esi] + 0x2a4u, 2u, g[edx] & 0xffffu);
    }
    g[eax] = read32(0xd1357u, g[ebx] + 0x44u);
    g[edi] = read32(0xd135au, g[eax] + g[edi] + 8u);
    g[eax] = sx16(p.read(0xd135eu, g[edi] + 0x346u, 2u));
    g[esi] = read32(0xd1365u, g[eax] + g[edi] + 0x10u);
    p.at(0xd1369u); g[eax] = p.flags.plus(g[eax], g[edi], 4u);
    p.at(0xd136bu); p.flags.minus(g[esi], g[ecx], 4u);
    p.at(0xd136du);
    if (p.flags.zf) {
        p.store(0xd136fu, g[eax] + 0x10u, 4u, g[edx]);
        p.store(0xd1372u, g[eax] + 0x14u, 2u, g[edx] & 0xffffu);
    }
    g[esi] = read32(0xd1376u, g[eax] + 0x18u);
    g[edi] = p.pop(0xd1379u);
    p.at(0xd137au); p.flags.minus(g[esi], g[ecx], 4u);
    g[esi] = p.pop(0xd137cu);
    g[ebx] = p.pop(0xd137du);
    p.at(0xd137eu);
    if (p.flags.zf)
        p.store(0xd1380u, g[eax] + 0x18u, 4u, g[edx]);
    g[ecx] = p.pop(0xd1383u);
    p.ret(0xd1384u, 8u);
}

} // namespace halo2::native_observed_weapon_slot

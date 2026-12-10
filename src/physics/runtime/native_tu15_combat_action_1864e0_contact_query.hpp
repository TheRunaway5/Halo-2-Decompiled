#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_combat_action_1864e0_contact_query {
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_1864E0_CONTACT_QUERY");
        return value && *value;
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

template<class State>
void at(State &state, std::uint32_t pc) {
    const auto *cursor = state.immutable_cursor.cursor;
    if (cursor && !(cursor->first_trace && *cursor->first_trace) &&
        !(cursor->second_trace && *cursor->second_trace)) {
        *cursor->position = pc;
        return;
    }
    if (state.instruction_cursor || state.services.instruction) state.instruction_literal(pc);
}

// The original immediate shifts leave architectural status visible to
// instruction observers before the next TEST or address arithmetic.
template<bool Right, class State>
std::uint32_t shift_five(State &state, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto context = state.flags.bits();
    auto flags = ((context & 0xd5u) << 8u) | ((context >> 11u) & 1u);
    unsigned overflow{};
    if constexpr (Right) {
        asm volatile("addb $127,%%al;sahf;shrl $5,%2;seto %%cl;lahf;movzbl %%ah,%%eax"
                     : "+a"(flags), "+c"(overflow), "+r"(value) :: "cc");
    } else {
        asm volatile("addb $127,%%al;sahf;shll $5,%2;seto %%cl;lahf;movzbl %%ah,%%eax"
                     : "+a"(flags), "+c"(overflow), "+r"(value) :: "cc");
    }
    state.flags.load((flags & 0xd5u) | ((overflow & 1u) << 11u));
    return value;
#else
    if constexpr (Right) return state.flags.right(value, 5u, 4u, false);
    else return state.flags.shift(value, 5u, 4u);
#endif
}

template<class State>
bool prepare(State &state) {
    auto &g = state.gp;
    auto &flags = state.flags;
    const auto pc = [&](std::uint32_t site) { at(state, site); };
    const auto load = [&](std::uint32_t address) { return physics_step_detail::r(state.memory, address, 4); };
    const auto store = [&](std::uint32_t site, std::uint32_t address, unsigned width, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, site, address, width, value);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        pc(site);
        native_two_bone_solve::push_word(state, site, g[reg]);
    };

    push(0x1864e0u, ebp);
    pc(0x1864e1u); g[ebp] = g[esp];
    pc(0x1864e3u); g[esp] = flags.logic(g[esp] & 0xfffffff0u, 4);
    pc(0x1864e6u); g[esp] = flags.minus(g[esp], 0x1d4u, 4);
    push(0x1864ecu, ebx);
    pc(0x1864edu); state.set(ebx, flags.logic(0u, 1), 1);
    pc(0x1864efu); flags.minus(g[eax], 0xffffffffu, 4);
    push(0x1864f2u, esi);
    push(0x1864f3u, edi);
    pc(0x1864f4u); store(0x1864f4u, g[esp] + 0x13u, 1, state.reg(ebx, 1));
    pc(0x1864f8u);
    if (flags.zf) return false;
    pc(0x1864feu); flags.minus(g[ecx], 0xffffffffu, 4);
    pc(0x186501u);
    if (flags.zf) return false;

    pc(0x186507u); g[edx] = load(0x52be5cu);
    pc(0x18650du); g[edx] = load(g[edx] + 0x44u);
    pc(0x186510u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
    pc(0x186515u); g[esi] = g[eax] * 5u;
    pc(0x186518u); g[esi] = shift_five<false>(state, g[esi]);
    pc(0x18651bu); g[eax] = load(g[esi] + g[edx] + 4u);
    pc(0x18651fu); g[esi] = flags.plus(g[esi], g[edx], 4);
    pc(0x186521u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
    pc(0x186527u); g[edi] = g[ecx] * 5u;
    pc(0x18652au); g[edi] = shift_five<false>(state, g[edi]);
    pc(0x18652du); g[edi] = flags.plus(g[edi], g[edx], 4);
    pc(0x18652fu); g[eax] = shift_five<true>(state, g[eax]);
    pc(0x186532u); flags.logic(state.reg(eax, 1) & 1u, 1);
    pc(0x186534u); store(0x186534u, g[esp] + 0x28u, 4, g[esi]);
    pc(0x186538u); store(0x186538u, g[esp] + 0x18u, 4, g[edi]);
    pc(0x18653cu);
    if (flags.zf) return false;
    pc(0x186542u); g[ecx] = load(g[edi] + 4u);
    pc(0x186545u); g[ecx] = shift_five<true>(state, g[ecx]);
    pc(0x186548u); flags.logic(state.reg(ecx, 1) & 1u, 1);
    pc(0x18654bu);
    if (flags.zf) return false;

    pc(0x186551u); g[edx] = load(0x52be48u);
    pc(0x186557u); g[eax] = load(g[edx] + 0xccu);
    pc(0x18655du); g[ecx] = load(g[eax]);
    pc(0x18655fu); store(0x18655fu, g[esp] + 0x30u, 4, g[ecx]);
    pc(0x186563u); g[edx] = load(g[eax] + 4u);
    pc(0x186566u); store(0x186566u, g[esp] + 0x34u, 4, g[edx]);
    pc(0x18656au); g[ecx] = load(g[eax] + 8u);
    pc(0x18656du); store(0x18656du, g[esp] + 0x38u, 4, g[ecx]);
    pc(0x186571u); g[edx] = load(g[eax] + 0xcu);
    pc(0x186574u); store(0x186574u, g[esp] + 0x3cu, 4, g[edx]);
    return true;
}

template<class State>
void finish(State &state) {
    auto &g = state.gp;
    if (!state.template try_pop_registers<edi, esi>(0x186771u)) {
        at(state, 0x186770u); g[edi] = state.pop();
        at(state, 0x186771u); g[esi] = state.pop();
    }
    at(state, 0x186772u); state.set(eax, state.reg(ebx, 1), 1);
    at(state, 0x186774u); g[ebx] = state.pop();
    at(state, 0x186775u); g[esp] = g[ebp];
    at(state, 0x186777u); g[ebp] = state.pop();
    at(state, 0x186778u);
    state.pop();
    g[esp] += 12u;
}
} // namespace halo2::native_tu15_combat_action_1864e0_contact_query

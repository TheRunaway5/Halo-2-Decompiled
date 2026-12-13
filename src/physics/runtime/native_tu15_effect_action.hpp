#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_effect_action {

// D75A0 applies an authored action row to the effect's live target. The
// selector, overlay color and attachment publication use the original
// mode, definition, and child call boundaries.
template<bool Literal, class State, class Child, class ResolveBranch>
void apply(State &state, Child child, ResolveBranch resolve_branch) {
    using namespace native_object_tick_detail::boundary;
    using native_object_tick_detail::sx16;
    using native_bsp_surface_2d_detail::scalar;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &kind = g[ebp];
    auto &target = g[esi];
    auto &row = g[edi];
    auto &xmm = state.xmm;
    const auto at = [&](std::uint32_t pc) { p.at(pc); };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        return p.read(pc, address, width);
    };
    const auto save = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4u) {
        p.store(pc, address, width, value);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc, value);
    };
    const auto call = [&](std::uint32_t site, std::uint32_t resume, std::uint32_t entry) {
        push(site, resume);
        child(state, entry);
    };
    const auto low = [&](unsigned reg) { return g[reg] & 0xffu; };
    const auto word = [&](unsigned reg) { return g[reg] & 0xffffu; };
    const auto test = [&](std::uint32_t pc, std::uint32_t value, unsigned width = 4u) {
        at(pc); flags.logic(value, width);
    };
    const auto less = [&] { return flags.sf != flags.of; };
    const auto finish = [&](std::uint32_t ret) {
        target = p.pop(ret - 4u);
        kind = p.pop(ret - 3u);
        g[ebx] = p.pop(ret - 2u);
        g[ecx] = p.pop(ret - 1u);
        p.ret(ret, 12u);
    };

    push(0xd75a0u, g[ecx]);
    push(0xd75a1u, g[ebx]);
    push(0xd75a2u, kind);
    kind = read(0xd75a3u, stack + 0x10u);
    push(0xd75a7u, target);
    at(0xd75a8u); target = g[eax];
    g[eax] = read(0xd75aau, row + 4u);
    at(0xd75adu); g[eax] = flags.right(g[eax], 6u, 4u, false);
    at(0xd75b0u); state.set(eax, ~low(eax), 1u);
    at(0xd75b2u); g[ebx] = g[ecx];
    g[ecx] = read(0xd75b4u, 0x474b90u + kind * 4u);
    at(0xd75bbu); state.set(eax, flags.logic(low(eax) & 1u, 1u), 1u);
    at(0xd75bdu); flags.minus(kind, 6u, 4u);
    save(0xd75c0u, stack + 0x14u, 0, 1u);
    save(0xd75c5u, stack + 0xcu, g[ecx]);
    at(0xd75c9u);
    if (flags.zf) {
        const auto restrict_campaign_mode = [&] {
            g[edx] = read(0xd75cbu, 0x4f3218u);
            flags.minus(read(0xd75d1u, g[edx] + 8u), 2u, 4u);
            at(0xd75d5u);
            if (!flags.zf) return;
            state.set(ecx, read(0xd75d7u, row + 0x5au, 2u), 2u);
            test(0xd75dbu, word(ecx), 2u);
            at(0xd75deu);
            if (flags.zf) return;
            at(0xd75e0u); flags.minus(word(ecx), 0x7fu, 2u);
            at(0xd75e4u);
            if (flags.zf) return;
            g[edx] = read(0xd75e6u, g[edx] + 0x180u);
            at(0xd75ecu); g[edx] = flags.increment(g[edx], 4u, true);
            at(0xd75edu); flags.minus(g[edx], 8u, 4u);
            at(0xd75f0u);
            if (!flags.cf && !flags.zf) return;
            const auto branch = resolve_branch(read(0xd75f2u, 0xd777cu + g[edx] * 4u), state.image);
            if (branch == 0xd7620u) return;
            if (branch == 0xd75f9u) {
                state.set(eax, read(0xd75f9u, row + 0x5au, 1u), 1u);
                at(0xd75fcu); state.set(eax, flags.logic(low(eax) & 1u, 1u), 1u);
                at(0xd75feu);
                return;
            }
            constexpr std::array shifts{0xd7600u, 0xd7604u, 0xd7609u, 0xd760eu, 0xd7613u, 0xd7618u};
            constexpr std::array jumps{0xd7602u, 0xd7607u, 0xd760cu, 0xd7611u, 0xd7616u};
            const auto found = std::ranges::find(shifts, branch);
            if (found == shifts.end()) throw std::runtime_error("Required native effect action branch unavailable");
            const auto shift = unsigned(found - shifts.begin());
            at(branch); state.set(ecx, flags.right(low(ecx), shift + 1u, 1u, false), 1u);
            if (shift < jumps.size()) at(jumps[shift]);
            at(0xd761bu); state.set(ecx, flags.logic(low(ecx) & 1u, 1u), 1u);
            at(0xd761eu); state.set(eax, low(ecx), 1u);
        };
        restrict_campaign_mode();
    }

    const auto select_definition = [&] {
        test(0xd7620u, low(eax), 1u);
        at(0xd7622u);
        if (flags.zf) return false;
        g[eax] = read(0xd7628u, stack + 0xcu);
        test(0xd762cu, g[eax]);
        at(0xd762eu);
        if (flags.zf) return false;
        state.set(eax, read(0xd7634u, row, 2u), 2u);
        at(0xd7637u); flags.minus(word(eax), 0xffffu, 2u);
        at(0xd763bu);
        if (flags.zf) return false;
        test(0xd7641u, word(eax), 2u);
        at(0xd7644u);
        if (less()) {
            at(0xd7646u); g[ecx] = flags.logic(0, 4u);
            at(0xd7648u);
        } else {
            g[ecx] = read(0xd764au, g[ebx]);
            at(0xd764cu); g[edx] = sx16(g[eax]);
            at(0xd764fu); g[ecx] = flags.increment(g[ecx], 4u, true);
            at(0xd7650u); flags.minus(g[edx], g[ecx], 4u);
            at(0xd7652u);
            if (flags.zf || less()) {
                at(0xd7654u); g[ecx] = g[edx];
            }
        }
        at(0xd7656u); g[eax] = sx16(g[eax]);
        at(0xd7659u); flags.minus(g[ecx], g[eax], 4u);
        at(0xd765bu);
        return flags.zf;
    };
    if (!select_definition()) {
        state.set(eax, read(0xd776fu, stack + 0x14u, 1u), 1u);
        finish(0xd7777u);
        return;
    }

    at(0xd7661u); g[edx] = g[eax] * 5u;
    g[eax] = read(0xd7664u, g[ebx] + 4u);
    at(0xd7667u); g[eax] += g[edx] * 8u;
    g[eax] = read(0xd766au, g[eax] + 4u);
    at(0xd766du); flags.minus(g[eax], 0xffffffffu, 4u);
    at(0xd7670u);
    if (!flags.zf) {
        push(0xd7676u, 0u);
        push(0xd7678u, 0xffffffffu);
        push(0xd767au, g[eax]);
        call(0xd767bu, 0xd7680u, 0xb9960u);
        at(0xd7680u); g[ecx] = row + 8u;
        g[eax] = read(0xd7683u, g[ecx]);
        at(0xd7685u); g[edx] = target + 0x1cu;
        save(0xd7688u, g[edx], g[eax]);
        g[eax] = read(0xd768au, g[ecx] + 4u);
        save(0xd768du, g[edx] + 4u, g[eax]);
        g[ecx] = read(0xd7690u, g[ecx] + 8u);
        save(0xd7693u, g[edx] + 8u, g[ecx]);
        xmm[0] = scalar(read(0xd7696u, row + 0x20u));
        flags.scalar_compare(xmm[0], scalar(read(0xd769bu, 0x46a0e8u)), false);
        at(0xd76a2u);
        if (flags.cf || flags.zf) xmm[0] = scalar(read(0xd76a6u, 0x46a0d0u));
        else at(0xd76a4u);
        at(0xd76aeu); g[eax] = row + 0x14u;
        at(0xd76b1u); g[ecx] = target + 0x34u;
        at(0xd76b4u); g[edx] = target + 0x28u;
        save(0xd76b7u, target + 0x58u, std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(xmm[0]))));
        call(0xd76bcu, 0xd76c1u, 0x120920u);
        at(0xd76c1u); g[edx] = row;
        call(0xd76c3u, 0xd76c8u, 0xd7fb0u);
        at(0xd76c8u); g[edx] = 1u;
        at(0xd76cdu); g[ecx] = kind;
        at(0xd76cfu); g[edx] = flags.shift(g[edx], low(ecx), 4u);
        save(0xd76d1u, target + 0x14u, low(eax), 1u);
        save(0xd76d4u, stack + 0x14u, 1u, 1u);
        test(0xd76d9u, g[edx] & 0x847u);
        at(0xd76dfu);
        if (!flags.zf) {
            g[eax] = read(0xd76e1u, stack + 0xcu);
            flags.minus(read(0xd76e5u, g[eax] + 0xeu, 2u), 0x4cu, 2u);
            at(0xd76eau);
            if (!flags.cf) {
                g[ecx] = read(0xd76ecu, row + 0x34u);
                save(0xd76efu, target + 0xcu, g[ecx]);
                g[edx] = read(0xd76f2u, row + 0x38u);
                save(0xd76f5u, target + 0x74u, g[edx]);
                at(0xd76f8u); kind = row + 0x3cu;
                at(0xd76fbu); g[eax] = target + 0x78u;
                at(0xd76feu); g[ebx] = 4u;
                do {
                    g[ecx] = read(0xd7703u, kind);
                    call(0xd7706u, 0xd770bu, 0x1346c0u);
                    at(0xd770bu); g[eax] = flags.plus(g[eax], 12u, 4u);
                    at(0xd770eu); kind = flags.plus(kind, 4u, 4u);
                    at(0xd7711u); g[ebx] = flags.increment(g[ebx], 4u, true);
                    at(0xd7712u);
                } while (!flags.zf);
            }
        }
    }

    g[eax] = read(0xd7714u, row + 0x28u);
    save(0xd7717u, target + 4u, g[eax]);
    state.set(eax, read(0xd771au, stack + 0x1cu, 1u), 1u);
    test(0xd771eu, low(eax), 1u);
    g[ecx] = read(0xd7720u, row + 0x2cu);
    save(0xd7723u, target + 8u, g[ecx]);
    at(0xd7726u);
    bool override_attachment = false;
    if (!flags.zf) {
        state.set(ecx, read(0xd7728u, row + 0x2eu, 1u), 1u);
        at(0xd772bu); g[edx] = 1u;
        at(0xd7730u); g[edx] = flags.shift(g[edx], low(ecx), 4u);
        test(0xd7732u, g[edx] & 0x1883u);
        at(0xd7738u);
        override_attachment = !flags.zf;
        if (override_attachment) g[eax] = read(0xd773au, target + 0x18u);
    }
    if (!override_attachment) {
        g[eax] = read(0xd7755u, row + 4u);
        at(0xd7758u); g[eax] = flags.right(g[eax], 8u, 4u, false);
        test(0xd775bu, low(eax) & 1u, 1u);
        g[eax] = read(0xd775du, target + 0x18u);
        at(0xd7760u);
        override_attachment = !flags.zf;
    }
    if (override_attachment) {
        g[ecx] = read(0xd773du, stack + 0x18u);
        at(0xd7741u); g[eax] = flags.logic(g[eax] | 8u, 4u);
        save(0xd7744u, target + 0x18u, g[eax]);
        state.set(eax, read(0xd7747u, stack + 0x14u, 1u), 1u);
        save(0xd774bu, target + 0x10u, g[ecx]);
        finish(0xd7752u);
        return;
    }
    g[ecx] = read(0xd7762u, stack + 0x18u);
    at(0xd7766u); g[eax] = flags.logic(g[eax] & ~8u, 4u);
    save(0xd7769u, target + 0x18u, g[eax]);
    save(0xd776cu, target + 0x10u, g[ecx]);
    state.set(eax, read(0xd776fu, stack + 0x14u, 1u), 1u);
    finish(0xd7777u);
}

} // namespace halo2::native_tu15_effect_action

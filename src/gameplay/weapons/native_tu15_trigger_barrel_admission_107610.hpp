#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_trigger_barrel_admission_tu15 {

// The trigger phase asks whether the selected barrel can be requested. This
// check owns the authored weapon/barrel/magazine predicates and the original
// calls for aim, owner, reload notification, and the final object query.
template<class State, class Route>
struct Admission {
    State &state;
    Route route;
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

    static constexpr Word object_pool = 0x4ecbd0u;
    static constexpr Word tag_table = 0x4f0414u;
    static constexpr Word barrel_states = 0x1a4u;
    static constexpr Word barrel_state_bytes = 0x34u;
    static constexpr Word barrel_definition_count = 0x2d0u;
    static constexpr Word barrel_definitions = 0x2d4u;
    static constexpr Word barrel_definition_bytes = 0xecu;
    static constexpr Word weapon_flags = 0x12cu;

    auto &gp() { return state.gp; }
    auto &flags() { return state.flags; }
    Word reg(unsigned index, unsigned width) { return state.reg(index, width); }
    void at(Word pc) { state.instruction_literal(pc); }
    Word rd(Word pc, Word address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }
    void st(Word pc, Word address, unsigned width, Word value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, width, value);
    }
    void push(Word pc, Word value) { at(pc); state.push(pc, value); }
    void pop(Word pc, unsigned index) { at(pc); gp()[index] = state.pop(); }
    void call(Word pc, Word next, Word target) {
        push(pc, next);
        route(state, target, pc);
    }
    void compare_xmm0(Word pc, Word address) {
        using physics_step_detail::f;
        flags().scalar_compare(state.xmm[0], _mm_set_ss(f(rd(pc, address))), false);
    }
    void low(unsigned index, Word value) { state.set(index, value, 1); }
    void half(unsigned index, Word value) { state.set(index, value, 2); }
    void test8(Word pc, Word value) { at(pc); flags().logic(value, 1); }
    void compare(Word pc, Word value, Word other, unsigned width) {
        at(pc);
        flags().minus(value, other, width);
    }
    bool object_and_barrel() {
        auto &g = gp();
        at(0x107610u);
        g[esp] = flags().minus(g[esp], 0x18u, 4);
        g[eax] = rd(0x107613u, g[esp] + 0x1cu);
        g[ecx] = rd(0x107617u, object_pool);
        g[edx] = rd(0x10761du, g[ecx] + 0x44u);
        at(0x107620u);
        g[eax] = flags().logic(g[eax] & 0xffffu, 4);
        at(0x107625u);
        g[eax] *= 3u;
        push(0x107628u, g[esi]);
        push(0x107629u, g[edi]);
        g[edi] = rd(0x10762au, g[edx] + g[eax] * 4u + 8u);
        g[eax] = rd(0x10762eu, g[edi]);
        g[edx] = rd(0x107630u, tag_table);
        at(0x107636u);
        g[eax] = flags().logic(g[eax] & 0xffffu, 4);
        at(0x10763bu);
        g[eax] = flags().shift(g[eax], 4u, 4);
        g[esi] = rd(0x10763eu, g[edx] + g[eax] + 8u);
        half(eax, rd(0x107642u, g[esp] + 0x28u, 2));
        const auto barrel = std::bit_cast<std::int16_t>(std::uint16_t(g[eax]));
        at(0x107647u);
        flags().logic(reg(eax, 2), 2);
        st(0x10764au, g[esp] + 0xbu, 1, 0);
        at(0x10764fu);
        if (barrel < 0) return false;

        g[edx] = rd(0x107655u, g[esi] + barrel_definition_count);
        at(0x10765bu);
        g[eax] = std::uint32_t(barrel);
        compare(0x10765eu, g[eax], g[edx], 4);
        at(0x107660u);
        if (barrel >= physics_step_detail::si(g[edx])) return false;

        at(0x107666u);
        g[edx] = g[eax];
        at(0x107668u);
        g[eax] = flags().product(g[eax], barrel_definition_bytes);
        at(0x10766eu);
        g[edx] = flags().product(g[edx], barrel_state_bytes);
        push(0x107671u, g[ebx]);
        at(0x107672u);
        g[ebx] = g[edi] + g[edx] + barrel_states;
        g[eax] = flags().plus(g[eax], rd(0x107679u, g[esi] + barrel_definitions), 4);
        at(0x10767fu);
        g[edx] = g[eax];
        low(eax, rd(0x107681u, g[edi] + weapon_flags, 1));
        push(0x107687u, g[ebp]);
        at(0x107688u);
        g[ebp] = flags().logic(0xffffffffu, 4);
        test8(0x10768bu, reg(eax, 1) & 1u);
        st(0x10768du, g[esp] + 0x14u, 4, g[edx]);
        at(0x107691u);
        if (!flags().zf) g[ebp] = rd(0x107693u, g[edi] + 0x154u);
        return true;
    }

    bool needs_aim_permission() {
        auto &g = gp();
        g[eax] = rd(0x107699u, g[esi] + weapon_flags);
        at(0x10769fu);
        g[eax] = flags().right(g[eax], 11u, 4, false);
        test8(0x1076a2u, reg(eax, 1) & 1u);
        at(0x1076a4u);
        if (flags().zf) return false;
        state.xmm[0] = _mm_set_ss(physics_step_detail::f(rd(0x1076a6u, g[edi] + 0x184u)));
        compare_xmm0(0x1076aeu, 0x46a0d0u);
        at(0x1076b5u);
        if (flags().cf) return false;
        flags().logic(rd(0x1076b7u, g[ebx] + 4u, 1) & 0x40u, 1);
        at(0x1076bbu);
        return !flags().zf;
    }

    bool parent_allows_firing() {
        auto &g = gp();
        g[eax] = rd(0x1076d8u, g[esi] + weapon_flags);
        at(0x1076deu);
        g[eax] = flags().right(g[eax], 25u, 4, false);
        test8(0x1076e1u, reg(eax, 1) & 1u);
        at(0x1076e3u);
        if (flags().zf) return true;
        g[eax] = rd(0x1076e5u, g[edi] + 0x14u);
        compare(0x1076e8u, g[eax], 0xffffffffu, 4);
        at(0x1076ebu);
        if (flags().zf) return true;
        at(0x1076edu);
        g[eax] = flags().logic(g[eax] & 0xffffu, 4);
        at(0x1076f2u);
        g[edx] = g[eax] * 3u;
        g[eax] = rd(0x1076f5u, g[ecx] + 0x44u);
        g[edx] = rd(0x1076f8u, g[eax] + g[edx] * 4u + 8u);
        low(eax, rd(0x1076fcu, g[edx] + 0x10au, 1));
        at(0x107702u);
        low(eax, flags().right(reg(eax, 1), 2u, 1, false));
        test8(0x107705u, reg(eax, 1) & 1u);
        at(0x107707u);
        if (!flags().zf) return false;
        g[edx] = rd(0x10770du, g[esp] + 0x14u);
        return true;
    }

    bool barrel_state_allows_firing() {
        auto &g = gp();
        at(0x107711u);
        g[eax] = flags().logic(0u, 4);
        half(eax, rd(0x107713u, g[ebx] + 4u, 2));
        test8(0x107717u, reg(eax, 1) & 4u);
        st(0x107719u, g[esp] + 0x18u, 4, g[eax]);
        at(0x10771du);
        if (!flags().zf) return false;
        flags().minus(rd(0x107723u, g[ebx] + 1u, 1), 2u, 1);
        at(0x107727u);
        return !flags().zf;
    }

    bool owner_allows_firing() {
        auto &g = gp();
        g[eax] = rd(0x10772du, g[esi] + weapon_flags);
        at(0x107733u);
        g[eax] = flags().right(g[eax], 19u, 4, false);
        test8(0x107736u, reg(eax, 1) & 1u);
        at(0x107738u);
        if (flags().zf) return true;
        compare(0x10773au, g[ebp], 0xffffffffu, 4);
        at(0x10773du);
        if (flags().zf) return true;
        g[ecx] = rd(0x10773fu, g[ecx] + 0x44u);
        at(0x107742u);
        g[eax] = g[ebp];
        at(0x107744u);
        g[eax] = flags().logic(g[eax] & 0xffffu, 4);
        at(0x107749u);
        g[eax] *= 3u;
        low(ecx, rd(0x10774cu, g[ecx] + g[eax] * 4u + 3u, 1));
        at(0x107750u);
        g[ebx] = 1u;
        at(0x107755u);
        g[ebx] = flags().shift(g[ebx], reg(ecx, 1), 4);
        test8(0x107757u, reg(ebx, 1) & 2u);
        at(0x10775au);
        if (flags().zf) return true;
        at(0x10775cu);
        g[eax] = g[ebp];
        call(0x10775eu, 0x107763u, 0xd3750u);
        compare_xmm0(0x107763u, 0x46a0e8u);
        at(0x10776au);
        if (!flags().cf && !flags().zf) return false;
        g[edx] = rd(0x107770u, g[esp] + 0x14u);
        return true;
    }

    bool weapon_state_allows_firing() {
        auto &g = gp();
        low(eax, rd(0x107774u, g[edi] + 0x16cu, 1));
        at(0x10777au);
        low(eax, flags().right(reg(eax, 1), 1u, 1, false));
        test8(0x10777cu, reg(eax, 1) & 1u);
        at(0x10777eu);
        if (!flags().zf) return false;
        flags().minus(rd(0x107784u, g[esi] + 0x2c8u), 1u, 4);
        at(0x10778bu);
        if (!flags().zf) return true;
        flags().minus(rd(0x10778du, g[esi] + barrel_definition_count), 2u, 4);
        at(0x107794u);
        if (!flags().zf) return true;
        g[ecx] = rd(0x107796u, g[esi] + 0x2ccu);
        flags().minus(rd(0x10779cu, g[ecx] + 6u, 2), 5u, 2);
        at(0x1077a1u);
        if (!flags().zf) return true;
        at(0x1077a3u);
        g[eax] = flags().logic(0u, 4);
        flags().minus(rd(0x1077a5u, g[esp] + 0x30u, 2), reg(eax, 2), 2);
        at(0x1077aau);
        low(eax, flags().zf);
        at(0x1077adu);
        g[eax] = flags().product(g[eax], barrel_state_bytes);
        flags().minus(rd(0x1077b0u, g[edi] + g[eax] + barrel_states + 1u, 1), 2u, 1);
        at(0x1077b8u);
        return !flags().zf;
    }

    bool magazine_allows_firing() {
        auto &g = gp();
        half(ebp, rd(0x1077beu, g[edx] + 0x28u, 2));
        compare(0x1077c2u, reg(ebp, 2), 0xffffu, 2);
        at(0x1077c6u);
        if (flags().zf) return true;

        at(0x1077c8u);
        g[ecx] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(g[ebp])));
        at(0x1077cbu);
        g[ecx] = flags().shift(g[ecx], 4u, 4);
        half(eax, rd(0x1077ceu, g[edi] + g[ecx] + 0x22cu, 2));
        flags().minus(reg(eax, 2), rd(0x1077d6u, g[edx] + 0x2au, 2), 2);
        at(0x1077dau);
        g[ecx] += g[edi] + 0x224u;
        at(0x1077e1u);

        if (flags().sf != flags().of) {
            g[ebx] = rd(0x1077e3u, g[edx]);
            at(0x1077e5u);
            g[ebx] = flags().right(g[ebx], 2u, 4, false);
            test8(0x1077e8u, reg(ebx, 1) & 1u);
            at(0x1077ebu);
            if (flags().zf) {
                flags().minus(rd(0x1077edu, g[esi] + 0x292u, 2), 1u, 2);
                at(0x1077f5u);
                if (flags().zf) return false;
                flags().logic(rd(0x1077f7u, g[esp] + 0x18u, 1) & 0x40u, 1);
                at(0x1077fcu);
                if (!flags().zf) return false;
            }
        }

        flags().minus(reg(eax, 2), rd(0x1077feu, g[edx] + 0x2cu, 2), 2);
        at(0x107802u);
        if (flags().sf != flags().of) {
            flags().logic(rd(0x107804u, g[esp] + 0x18u, 1) & 0x40u, 1);
            at(0x107809u);
            if (!flags().zf) return false;
        }
        flags().minus(rd(0x10780bu, g[ecx], 2), 0u, 2);
        at(0x10780fu);
        if (flags().zf) return true;
        low(eax, rd(0x107811u, g[esp] + 0x34u, 1));
        test8(0x107815u, reg(eax, 1));
        at(0x107817u);
        if (!flags().zf) return true;

        flags().minus(rd(0x107819u, g[esi] + 0x292u, 2), 1u, 2);
        at(0x107821u);
        if (!flags().zf) return false;
        g[ebx] = rd(0x107823u, g[esp] + 0x2cu);
        push(0x107827u, 0u);
        call(0x107829u, 0x10782eu, 0x10b060u);
        push(0x10782eu, g[ebp]);
        at(0x10782fu);
        g[edx] = g[ebx];
        push(0x107831u, g[edx]);
        at(0x107832u);
        g[eax] = 5u;
        call(0x107837u, 0x10783cu, 0x10ab50u);
        return true;
    }

    bool predicates_allow_firing() {
        if (needs_aim_permission()) {
            auto &g = gp();
            g[eax] = rd(0x1076bdu, g[esp] + 0x2cu);
            call(0x1076c1u, 0x1076c6u, 0x10b0f0u);
            test8(0x1076c6u, reg(eax, 1));
            at(0x1076c8u);
            if (flags().zf) return false;
            g[edx] = rd(0x1076ceu, g[esp] + 0x14u);
            g[ecx] = rd(0x1076d2u, object_pool);
        }
        return parent_allows_firing() && barrel_state_allows_firing() &&
            owner_allows_firing() && weapon_state_allows_firing() && magazine_allows_firing();
    }

    void check_request_owner() {
        auto &g = gp();
        g[eax] = rd(0x10783cu, g[esp] + 0x2cu);
        push(0x107840u, 0u);
        at(0x107842u);
        g[esi] = g[esp] + 0x20u;
        st(0x107846u, g[esp] + 0x17u, 1, 1);
        call(0x10784bu, 0x107850u, 0xbbe00u);
        at(0x107850u);
        g[ecx] = g[edi] + 0x28u;
        at(0x107853u);
        g[edi] = g[eax];
        call(0x107855u, 0x10785au, 0x11e850u);
        test8(0x10785au, reg(eax, 1));
        at(0x10785cu);
        if (!flags().zf) st(0x10785eu, g[esp] + 0x13u, 1, 0);
    }

    void run() {
        auto &g = gp();
        if (object_and_barrel()) {
            if (predicates_allow_firing()) check_request_owner();
            pop(0x107863u, ebp);
            pop(0x107864u, ebx);
        }
        low(eax, rd(0x107865u, g[esp] + 0xbu, 1));
        pop(0x107869u, edi);
        pop(0x10786au, esi);
        at(0x10786bu);
        g[esp] = flags().plus(g[esp], 0x18u, 4);
        at(0x10786eu);
        state.pop();
        g[esp] += 12u;
    }
};

} // namespace halo2::native_trigger_barrel_admission_tu15

#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_action_transition {
using namespace native_tu15_weapon_reload;

inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr unsigned trigger_bytes = 12u, trigger_mode = 0x20cu, trigger_ticks = 0x20eu;
inline constexpr unsigned animation_graph_offset = 0x12au, item_flags = 0x12cu, equipped_unit = 0x154u;
inline constexpr unsigned weapon_mode = 0x178u, animation_ticks = 0x17cu;
inline constexpr unsigned active_slot = 0x212u, second_slot = 0x213u, unit_weapons = 0x218u;
inline constexpr std::uint32_t standard_variant = 0x7000001u, alternate_variant = 0x400054bu;
inline constexpr std::uint32_t animation_class = 0x7000101u, put_away_action = 0x8000025u;
inline constexpr unsigned put_away_mode = 10u;

// A put-away attempt clears trigger state and starts recovery before testing
// admission. Animation selection and timing publication follow admission.
template<class State, class Recovery, class Dispatch>
struct Transition : Frame<State> {
    Recovery recovery;
    Dispatch dispatch;

    std::uint32_t &result = this->gp[eax], &query = this->gp[ecx], &lookup = this->gp[edx];
    std::uint32_t &weapon = this->gp[ebx], &stack = this->gp[esp], &pool = this->gp[ebp];
    std::uint32_t &row = this->gp[esi], &definition = this->gp[edi];

    void call(std::uint32_t site, std::uint32_t next, std::uint32_t target) {
        this->child(site, next, [&](State &active) { dispatch(active, target, site); });
    }

    void clear_triggers() {
        auto &flags = this->flags;
        query = this->read(0x105236u, definition + triggers_count);
        this->store(0x10523cu, stack + 0x10u, 4, result);
        this->at(0x105240u);
        result = flags.logic(0u, 4);
        this->at(0x105242u);
        flags.logic(query, 4);
        this->at(0x105244u);
        if (flags.zf || flags.sf != flags.of) return;
        do {
            query = this->read(0x105246u, pool + object_rows);
            lookup = this->read(0x105249u, query + row + row_body);
            this->at(0x10524du);
            query = std::uint32_t(std::int32_t(short_word(result)));
            this->at(0x105250u);
            query *= trigger_bytes / 4u;
            this->at(0x105253u);
            query = lookup + query * 4u;
            this->store(0x105256u, query + trigger_mode, 1, 0u);
            this->store(0x10525du, query + trigger_ticks, 2, 0u);
            query = this->read(0x105266u, definition + triggers_count);
            this->at(0x10526cu);
            result = flags.increment(result, 4, false);
            this->at(0x10526du);
            flags.minus(result, query, 4);
            this->at(0x10526fu);
        } while (flags.sf != flags.of);
    }

    void start_barrel_recovery() {
        auto &flags = this->flags;
        result = this->read(0x105271u, definition + barrels_count);
        this->at(0x105277u);
        weapon = flags.logic(0u, 4);
        this->at(0x105279u);
        flags.logic(result, 4);
        this->at(0x10527bu);
        if (flags.zf || flags.sf != flags.of) return;
        this->at(0x10527du);
        do {
            result = this->read(0x105280u, stack + 0x18u);
            this->push(0x105284u, weapon);
            this->child(0x105285u, 0x10528au, recovery);
            result = this->read(0x10528au, definition + barrels_count);
            this->at(0x105290u);
            weapon = flags.increment(weapon, 4, false);
            this->at(0x105291u);
            flags.minus(weapon, result, 4);
            this->at(0x105293u);
        } while (flags.sf != flags.of);
        pool = this->read(0x105295u, object_pool);
    }

    bool allows_put_away() {
        auto &flags = this->flags;
        lookup = this->read(0x10529bu, pool + object_rows);
        result = this->read(0x10529eu, stack + 0x18u);
        weapon = this->read(0x1052a2u, lookup + row + row_body);
        call(0x1052a6u, 0x1052abu, 0xb9390u);
        this->state.set(eax, this->read(0x1052abu, stack + 0x1cu, 1), 1);
        this->at(0x1052afu);
        flags.logic(result & 0xffu, 1);
        this->at(0x1052b1u);
        if (!flags.zf) return true;
        result = this->read(0x1052b3u, weapon + weapon_mode);
        this->at(0x1052b9u);
        flags.logic(result, 4);
        this->at(0x1052bbu);
        if (flags.zf) return true;
        this->at(0x1052bdu);
        if (flags.zf || flags.sf != flags.of) return false;
        this->at(0x1052c3u);
        flags.minus(result, 2u, 4);
        this->at(0x1052c6u);
        if (!flags.zf && flags.sf == flags.of) return false;
        this->at(0x1052ccu);
        flags.minus(result, put_away_mode, 4);
        this->at(0x1052cfu);
        this->state.set(eax, flags.zf || flags.sf != flags.of, 1);
        this->at(0x1052d2u);
        flags.logic(result & 0xffu, 1);
        this->at(0x1052d4u);
        return !flags.zf;
    }

    void choose_animation_variant() {
        auto &flags = this->flags;
        const auto graph_offset = short_word(this->read(0x1052efu, weapon + animation_graph_offset, 2));
        definition = std::uint32_t(std::int32_t(graph_offset));
        this->state.set(edx, this->read(0x1052f6u, result + item_flags, 1), 1);
        this->at(0x1052fcu);
        definition = flags.plus(definition, weapon, 4);
        this->at(0x1052feu);
        flags.logic(lookup & 1u, 1);
        this->at(0x105301u);
        pool = standard_variant;
        this->at(0x105306u);
        if (flags.zf) return;
        result = this->read(0x105308u, result + equipped_unit);
        this->at(0x10530eu);
        flags.minus(result, none, 4);
        this->at(0x105311u);
        if (flags.zf) return;
        this->at(0x105313u);
        result = flags.logic(result & 0xffffu, 4);
        this->at(0x105318u);
        result *= object_stride / 4u;
        query = this->read(0x10531bu, query + result * 4u + row_body);
        flags.minus(this->read(0x10531fu, query + active_slot, 1), 0xffu, 1);
        this->at(0x105326u);
        if (flags.zf) return;
        flags.minus(this->read(0x105328u, query + second_slot, 1), 0xffu, 1);
        this->at(0x10532fu);
        if (flags.zf) return;
        this->at(0x105331u);
        pool = alternate_variant;
    }

    struct RequestSites {
        std::uint32_t limit, flags, standard, variant, type, symbol, graph, call, resume, decide;
    };

    bool request_animation(RequestSites sites, std::uint32_t variant) {
        this->push(sites.limit, 0x3fu);
        this->push(sites.flags, 0x82u);
        this->push(sites.standard, standard_variant);
        this->push(sites.variant, variant);
        this->push(sites.type, animation_class);
        this->at(sites.symbol);
        result = put_away_action;
        this->at(sites.graph);
        query = definition;
        call(sites.call, sites.resume, 0x1d5320u);
        this->at(sites.resume);
        const bool accepted = this->flags.logic(result & 0xffu, 1) != 0;
        this->at(sites.decide);
        return accepted;
    }

    void select_animation() {
        auto &flags = this->flags;
        query = this->read(0x1052dau, pool + object_rows);
        result = this->read(0x1052ddu, query + row + row_body);
        flags.minus(this->read(0x1052e1u, result + animation_graph_offset, 2), none, 2);
        this->at(0x1052e9u);
        if (flags.zf) return;
        choose_animation_variant();

        constexpr RequestSites desired{0x105336u,0x105338u,0x10533du,0x105342u,0x105343u,
            0x105348u,0x10534du,0x10534fu,0x105354u,0x105356u};
        constexpr RequestSites fallback{0x105360u,0x105362u,0x105367u,0x10536cu,0x105371u,
            0x105376u,0x10537bu,0x10537du,0x105382u,0x105384u};
        bool accepted = request_animation(desired, pool);
        if (!accepted) {
            this->at(0x105358u);
            flags.minus(pool, alternate_variant, 4);
            this->at(0x10535eu);
            if (flags.zf) accepted = request_animation(fallback, standard_variant);
        }
        if (accepted) this->store(0x105386u, weapon + weapon_mode, 4, put_away_mode);
        pool = this->read(0x105390u, object_pool);
    }

    void mark_active_weapon() {
        auto &flags = this->flags;
        query = this->read(0x105396u, pool + object_rows);
        row = this->read(0x105399u, query + row + row_body);
        flags.logic(this->read(0x10539du, row + item_flags, 1) & 1u, 1);
        this->at(0x1053a4u);
        if (flags.zf) return;
        result = this->read(0x1053a6u, row + equipped_unit);
        this->at(0x1053acu);
        flags.minus(result, none, 4);
        this->at(0x1053afu);
        if (flags.zf) return;
        this->at(0x1053b1u);
        result = flags.logic(result & 0xffffu, 4);
        this->at(0x1053b6u);
        lookup = result * (object_stride / 4u);
        this->at(0x1053b9u);
        result = query;
        result = this->read(0x1053bbu, result + lookup * 4u + row_body);
        const auto active = std::bit_cast<std::int8_t>(std::uint8_t(this->read(0x1053bfu, result + active_slot, 1)));
        this->state.set(ecx, std::uint16_t(std::int16_t(active)), 2);
        this->at(0x1053c7u);
        lookup = flags.logic(none, 4);
        this->at(0x1053cau);
        flags.minus(query & 0xffffu, none, 2);
        this->at(0x1053ceu);
        if (!flags.zf) {
            this->at(0x1053d0u);
            query = std::uint32_t(std::int32_t(short_word(query)));
            lookup = this->read(0x1053d3u, result + query * 4u + unit_weapons);
        }
        flags.minus(this->read(0x1053dau, stack + 0x18u), lookup, 4);
        this->at(0x1053deu);
        this->state.set(edx, flags.zf, 1);
        this->store(0x1053e1u, stack + 0x1cu, 1, lookup & 0xffu);
    }

    void run() {
        auto &flags = this->flags;
        this->push(0x105200u, query);
        result = this->read(0x105201u, stack + 8u);
        lookup = this->read(0x105205u, tag_pool);
        this->push(0x10520bu, weapon);
        this->at(0x10520cu);
        result = flags.logic(result & 0xffffu, 4);
        this->push(0x105211u, pool);
        pool = this->read(0x105212u, object_pool);
        this->push(0x105218u, row);
        this->at(0x105219u);
        row = result * (object_stride / 4u);
        result = this->read(0x10521cu, pool + object_rows);
        this->at(0x10521fu);
        row = flags.shift(row, 2u, 4);
        result = this->read(0x105222u, result + row + row_body);
        query = this->read(0x105226u, result);
        this->at(0x105228u);
        query = flags.logic(query & 0xffffu, 4);
        this->at(0x10522eu);
        query = flags.shift(query, 4u, 4);
        this->push(0x105231u, definition);
        definition = this->read(0x105232u, lookup + query + row_body);
        clear_triggers();
        start_barrel_recovery();
        if (!allows_put_away()) {
            this->pop(0x10540au, edi);
            this->pop(0x10540bu, esi);
            this->pop(0x10540cu, ebp);
            this->at(0x10540du);
            this->state.set(eax, flags.logic(0u, 1), 1);
            this->pop(0x10540fu, ebx);
            this->pop(0x105410u, ecx);
            this->finish(0x105411u, 8u);
            return;
        }
        select_animation();
        mark_active_weapon();
        query = this->read(0x1053e5u, stack + 0x18u);
        this->push(0x1053e9u, 1u);
        this->push(0x1053ebu, put_away_action);
        call(0x1053f0u, 0x1053f5u, 0x16b44au);
        query = this->read(0x1053f5u, stack + 0x10u);
        this->pop(0x1053f9u, edi);
        this->pop(0x1053fau, esi);
        this->pop(0x1053fbu, ebp);
        this->store(0x1053fcu, query + animation_ticks, 2, result & 0xffffu);
        this->at(0x105403u);
        this->state.set(eax, 1u, 1);
        this->pop(0x105405u, ebx);
        this->pop(0x105406u, ecx);
        this->finish(0x105407u, 8u);
    }
};

template<class State, class Recovery, class Dispatch>
void run(State &state, Recovery recovery, Dispatch dispatch) {
    Transition<State, Recovery, Dispatch>{{state},recovery,dispatch}.run();
}

} // namespace halo2::native_tu15_weapon_action_transition

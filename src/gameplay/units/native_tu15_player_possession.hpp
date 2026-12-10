#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_player_possession {
using namespace native_tu15_weapon_reload;

inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr unsigned parent_object = 0x14u, seat_index = 0x1fcu;
inline constexpr unsigned first_child = 0x10u, next_child = 0xcu, object_flags = 4u;
inline constexpr unsigned seat_table = 0x1ccu, seat_stride = 0xb0u;
inline constexpr unsigned object_definition_flags = 0xbcu;

template<class State, class ChildLookup>
struct Possession : Frame<State> {
    ChildLookup child_lookup;
    std::uint32_t &result = this->gp[eax], &parent = this->gp[ecx], &object = this->gp[edx];
    std::uint32_t &possessed = this->gp[ebx], &definitions = this->gp[ebp];
    std::uint32_t &child_datum = this->gp[esi], &objects = this->gp[edi];

    bool resolve_parent() {
        auto &flags = this->flags;
        result = this->read(0xcdbbdu, object_pool);
        this->push(0xcdbc2u, objects);
        objects = this->read(0xcdbc3u, result + object_rows);
        this->at(0xcdbc6u);
        result = possessed;
        this->at(0xcdbc8u);
        result = flags.logic(result & 0xffffu, 4);
        this->at(0xcdbcdu);
        parent = result * (object_stride / 4u);
        result = this->read(0xcdbd0u, objects + parent * 4u + row_body);
        parent = this->read(0xcdbd4u, result + parent_object);
        this->at(0xcdbd7u);
        flags.minus(parent, none, 4);
        this->at(0xcdbdau);
        return !flags.zf;
    }

    bool resolve_parent_seat() {
        auto &flags = this->flags;
        this->push(0xcdbe0u, child_datum);
        this->state.set(esi, this->read(0xcdbe1u, result + seat_index, 2), 2);
        this->at(0xcdbe8u);
        flags.minus(child_datum & 0xffffu, 0xffffu, 2);
        this->at(0xcdbecu);
        if (flags.zf) return false;

        this->at(0xcdbf2u);
        result = parent;
        this->at(0xcdbf4u);
        result = flags.logic(result & 0xffffu, 4);
        this->at(0xcdbf9u);
        object = result * (object_stride / 4u);
        object = this->read(0xcdbfcu, objects + object * 4u + row_body);
        result = this->read(0xcdc00u, object);
        this->at(0xcdc02u);
        result = flags.logic(result & 0xffffu, 4);
        this->at(0xcdc07u);
        result = flags.shift(result, 4u, 4);
        this->push(0xcdc0au, definitions);
        definitions = this->read(0xcdc0bu, tag_pool);
        result = this->read(0xcdc11u, definitions + result + row_body);
        const auto seat_definition_local = this->gp[esp] + 0x10u;
        this->store(0xcdc15u, seat_definition_local, 4, result);
        this->at(0xcdc19u);
        result = std::uint32_t(std::int32_t(short_word(child_datum)));
        child_datum = this->read(0xcdc1cu, seat_definition_local);
        this->at(0xcdc20u);
        result = flags.product(result, seat_stride);
        result = flags.plus(result, this->read(0xcdc26u, child_datum + seat_table), 4);

        flags.logic(this->read(0xcdc2cu, result, 1) & 1u, 1);
        this->at(0xcdc2fu);
        if (flags.zf) {
            result = this->read(0xcdc31u, result);
            this->at(0xcdc33u);
            result = flags.right(result, 3u, 4, false);
            this->at(0xcdc36u);
            flags.logic(result & 1u, 1);
            this->at(0xcdc38u);
        }
        if (!flags.zf) {
            this->at(0xcdc3au);
            possessed = parent;
        }
        return true;
    }

    bool accepts_child() {
        auto &flags = this->flags;
        this->push(0xcdc44u, 3u);
        this->at(0xcdc46u);
        result = child_datum;
        this->child(0xcdc48u, 0xcdc4du, child_lookup);
        this->at(0xcdc4du);
        flags.logic(result, 4);
        this->at(0xcdc4fu);
        if (flags.zf) return false;

        parent = this->read(0xcdc51u, result);
        this->at(0xcdc53u);
        parent = flags.logic(parent & 0xffffu, 4);
        this->at(0xcdc59u);
        parent = flags.shift(parent, 4u, 4);
        object = this->read(0xcdc5cu, definitions + parent + row_body);
        parent = this->read(0xcdc60u, object + object_definition_flags);
        this->at(0xcdc66u);
        parent = flags.right(parent, 27u, 4, false);
        this->at(0xcdc69u);
        flags.logic(parent & 1u, 1);
        this->at(0xcdc6cu);
        if (flags.zf) return false;

        object = this->read(0xcdc6eu, result + object_flags);
        this->at(0xcdc71u);
        object = flags.right(object, 26u, 4, false);
        this->at(0xcdc74u);
        flags.logic(object & 1u, 1);
        this->at(0xcdc77u);
        return !flags.zf;
    }

    bool find_child() {
        auto &flags = this->flags;
        child_datum = this->read(0xcdc3cu, object + first_child);
        this->at(0xcdc3fu);
        flags.minus(child_datum, none, 4);
        this->at(0xcdc42u);
        while (child_datum != none) {
            if (accepts_child()) return true;
            this->at(0xcdc79u);
            result = child_datum;
            this->at(0xcdc7bu);
            result = flags.logic(result & 0xffffu, 4);
            this->at(0xcdc80u);
            result *= object_stride / 4u;
            parent = this->read(0xcdc83u, objects + result * 4u + row_body);
            child_datum = this->read(0xcdc87u, parent + next_child);
            this->at(0xcdc8au);
            flags.minus(child_datum, none, 4);
            this->at(0xcdc8du);
        }
        return false;
    }

    void return_possession(std::uint32_t output, std::uint32_t move, std::uint32_t restore) {
        this->at(move);
        result = output;
        this->pop(restore, ebx);
        this->pop(restore + 1u, ecx);
        this->finish(restore + 2u, 0u);
    }

    void resolve() {
        this->push(0xcdbb0u, parent);
        this->push(0xcdbb1u, possessed);
        this->at(0xcdbb2u);
        possessed = result;
        this->at(0xcdbb4u);
        this->flags.minus(possessed, none, 4);
        this->at(0xcdbb7u);
        if (possessed == none) return return_possession(possessed, 0xcdcacu, 0xcdcaeu);
        if (!resolve_parent()) {
            this->pop(0xcdca6u, edi);
            return return_possession(possessed, 0xcdca7u, 0xcdca9u);
        }
        if (!resolve_parent_seat()) {
            this->pop(0xcdc9fu, esi);
            this->pop(0xcdca0u, edi);
            return return_possession(possessed, 0xcdca1u, 0xcdca3u);
        }
        if (find_child()) {
            this->pop(0xcdc97u, ebp);
            this->at(0xcdc98u);
            result = child_datum;
            this->pop(0xcdc9au, esi);
            this->pop(0xcdc9bu, edi);
            this->pop(0xcdc9cu, ebx);
            this->pop(0xcdc9du, ecx);
            this->finish(0xcdc9eu, 0u);
            return;
        }
        this->pop(0xcdc8fu, ebp);
        this->pop(0xcdc90u, esi);
        this->pop(0xcdc91u, edi);
        return_possession(possessed, 0xcdc92u, 0xcdc94u);
    }
};

template<class State, class ChildLookup>
void resolve(State &state, ChildLookup child_lookup) {
    Possession<State, ChildLookup>{{state},child_lookup}.resolve();
}

} // namespace halo2::native_tu15_player_possession

#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_inventory_slot {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::row_body;

inline constexpr std::uint32_t no_datum = 0xffffffffu;
inline constexpr unsigned item_flags = 0x12cu, item_owner = 0x154u;
inline constexpr unsigned unit_weapons = 0x218u, weapon_slots = 4u;

// TU1.5 107020 takes the weapon in ESI and returns its exact slot in the
// owning unit's inventory, or NONE when the item is outside those slots.
template<class State>
void resolve(State &state) {
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    Frame frame{state};
    auto &[result, slot, rows, saved_flags, stack, base, weapon, saved_destination] = frame.gp;
    auto &flags = frame.flags;

    result = frame.read(0x107020u, object_pool);
    rows = frame.read(0x107025u, result + object_rows);
    frame.at(0x107028u);
    result = weapon;
    frame.at(0x10702au);
    result = flags.logic(result & 0xffffu, 4u);
    frame.at(0x10702fu);
    slot = result * 3u;
    result = frame.read(0x107032u, rows + slot * 4u + row_body);
    frame.push(0x107036u, saved_flags);
    state.set(ebx, frame.read(0x107037u, result + item_flags, 1u), 1u);
    frame.at(0x10703du);
    slot = flags.logic(no_datum, 4u);
    frame.at(0x107040u);
    flags.logic(saved_flags & 1u, 1u);
    frame.at(0x107043u);
    if (!flags.zf) slot = frame.read(0x107045u, result + item_owner);
    frame.at(0x10704bu);
    result = flags.logic(no_datum, 4u);
    frame.at(0x10704eu);
    flags.minus(slot, no_datum, 4u);
    frame.at(0x107051u);
    if (!flags.zf) {
        frame.at(0x107053u);
        slot = flags.logic(slot & 0xffffu, 4u);
        frame.at(0x107059u);
        slot *= 3u;
        rows = frame.read(0x10705cu, rows + slot * 4u + row_body);
        frame.at(0x107060u);
        slot = flags.logic(0u, 4u);
        frame.at(0x107062u);
        rows = flags.plus(rows, unit_weapons, 4u);
        do {
            flags.minus(frame.read(0x107068u, rows), weapon, 4u);
            frame.at(0x10706au);
            if (flags.zf) {
                frame.at(0x107077u);
                result = slot;
                frame.pop(0x107079u, ebx);
                frame.finish(0x10707au, 0u);
                return;
            }
            frame.at(0x10706cu);
            slot = flags.increment(slot, 4u, false);
            frame.at(0x10706du);
            rows = flags.plus(rows, 4u, 4u);
            frame.at(0x107070u);
            flags.minus(slot, weapon_slots, 4u);
            frame.at(0x107073u);
        } while (flags.sf != flags.of);
        frame.pop(0x107075u, ebx);
        frame.finish(0x107076u, 0u);
        return;
    }
    frame.pop(0x107079u, ebx);
    frame.finish(0x10707au, 0u);
}

} // namespace halo2::native_tu15_weapon_inventory_slot

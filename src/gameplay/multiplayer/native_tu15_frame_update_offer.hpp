#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"

namespace halo2::native_frame_callbacks {
struct UpdateOffer : Boundary<fp::WorldState> {
    void weapon_options();
    void event_eligible();

    // Resolve a weapon through the object table in the order used by
    // TU1.5. Keep the two separate object and definition dereferences
    // even when the same weapon appears in both hands.
    void weapon_flags(Word row_site, Word rows, Word tags) {
        auto &value = gp[0];
        value = index(value) * 3;
        value = read(row_site, rows + value * 4 + 8);
        value = read(row_site + 4, value);
        value = tag(value);
        value = read(row_site + 14, value + tags + 8);
        value = read(row_site + 18, value + 0x12c);
        value = flags.right(value, 4, 4, false);
    }
};

// 25BCA0 permits the event. Only AL changes, including on a return fault.
inline void UpdateOffer::event_eligible() {
    set_byte(0, 1);
    finish(0x25bca2, 8);
}

// 153460 filters the four hand/slot outcomes of CFC90. The incoming
// options can alias the inventory or a stack record. Keep the source's
// late loads, including the second lookup of the player's unit per hand.
inline void UpdateOffer::weapon_options() {
    auto &[value, tags, field, unit, stack, player, weapon, header] = gp;
    reserve(24);
    tags = read(0x153463, 0x4f54f4);
    field = read(0x153469, tags + 0x44);
    value = flags.product(index(value), 0x21c);
    value = plus(value, field);
    push(0x153479, unit);
    push(0x15347a, player);
    player = value;
    value = read(0x15347d, player + 0x2c);
    push(0x153480, weapon);
    value = index(value);
    push(0x153486, header);
    header = read(0x153487, objects);
    field = value * 3;
    value = read(0x153490, header + 0x44);
    tags = read(0x153493, value + field * 4 + 8);
    field = flags.logic(0, 4);
    save(0x153499, 0x14, tags);
    save(0x15349d, 0x10, field);
    do {
        value = read(0x1534a1, player + 0x2c);
        tags = read(0x1534a4, header + 0x44);
        value = index(value) * 3;
        value = read(0x1534af, tags + value * 4 + 8);
        set_half(6, signed_byte(byte(0x1534b3, value + field + 0x212)));
        tags = flags.logic(none, 4);
        if (!equal(Half(weapon), 0xffff, 2)) {
            tags = signed_half(weapon);
            tags = read(0x1534c8, value + tags * 4 + 0x218);
        }
        value = read(0x1534cf, player + 0x2c);
        weapon = read(0x1534d2, header + 0x44);
        value = index(value) * 3;
        value = read(0x1534dd, weapon + value * 4 + 8);
        set_half(6, signed_byte(byte(0x1534e1, value + field + 0x216)));
        unit = flags.logic(none, 4);
        const bool absent = equal(Half(weapon), 0xffff, 2);
        save(0x1534f1, 0x18 + field * 4, tags);
        if (!absent) {
            weapon = signed_half(weapon);
            unit = read(0x1534fa, value + weapon * 4 + 0x218);
        }
        const bool empty = equal(tags, none);
        save(0x153504, 0x20 + field * 4, unit);
        if (empty) tags = read(0x15354a, definitions);
        else {
            value = read(0x15350a, header + 0x44);
            tags = index(tags) * 3;
            tags = read(0x153516, value + tags * 4 + 8);
            value = read(0x15351a, tags);
            tags = read(0x15351c, definitions);
            value = tag(value);
            value = read(0x15352a, value + tags + 8);
            value = read(0x15352e, value + 0x12c);
            value = flags.right(value, 3, 4, false);
            if (test(value & 1, 1)) {
                value = slot(0x15353b, 0x30);
                store(0x15353f, value + field, 0, 1);
                store(0x153543, value + field + 2, 0, 1);
            }
        }
        field = increment(field);
        equal(field, 2);
    } while (less());

    unit = slot(0x15355a, 0x14);
    if (!equal(read(0x15355e, unit + 20), none)) {
        value = slot(0x153564, 0x30);
        value = plus(value, 2);
        field = 2;
        do {
            store(0x153570, value - 2, 0, 1);
            store(0x153574, value, 0, 1);
            value = increment(value);
            field = flags.increment(field, 4, true);
        } while (!flags.zf);
    }

    // Count qualifying inventory entries. The first slot also binds the
    // incoming weapon, on either side of its eligibility check.
    constexpr Word inventory[] = {0x15357b, 0x153603, 0x15367d, 0x1536f7};
    for (Word i = 0; i < 4; ++i) {
        const auto pc = inventory[i];
        weapon = read(pc, unit + 0x218 + i * 4);
        bool eligible = !equal(weapon, none);
        if (eligible) {
            field = read(pc + 11, header + 0x44);
            value = weapon;
            weapon_flags(pc + 24, field, tags);
            eligible = !test(value & 1, 1);
        }
        if (!i) player = slot(eligible ? 0x1535b2 : 0x1535ff, 0x2c);
        if (!eligible) continue;
        const Word candidate = i ? pc + 0x37 : 0x1535b6;
        value = index(player) * 3;
        field = read(candidate + 10, field + value * 4 + 8);
        value = read(candidate + 14, field);
        value = tag(value);
        value = read(candidate + 24, value + tags + 8);
        value = read(candidate + 28, value + 0x12c);
        field = flags.right(value, 22, 4, false);
        bool paired = test(field & 1, 1);
        if (!paired) {
            value = flags.right(value, 23, 4, false);
            paired = test(value & 1, 1);
        }
        if (paired && equal(weapon, slot(candidate + 51, 0x1c)) &&
            equal(weapon, slot(candidate + 57, 0x24))) continue;
        const auto count = candidate + 63;
        save(count, 0x10, i ? increment(slot(count, 0x10)) : 1);
    }

    equal(slot(0x153771, 0x10), 2);
    if (!less()) {
        weapon = slot(0x15377c, 0x1c);
        field = flags.logic(0, 4);
        do {
            if (equal(field, 1)) {
                if (!equal(weapon, none)) {
                    unit = read(0x153790, header + 0x44);
                    value = weapon;
                    weapon_flags(0x15379d, unit, tags);
                    if (!test(Byte(field) & Byte(value), 1)) {
                        value = slot(0x1537c0, 0x30);
                        store(0x1537c4, value + 1, 0, 1);
                    }
                }
            } else {
                unit = read(0x1537ca, header + 0x44);
                value = player;
                weapon_flags(0x1537d7, unit, tags);
                if (!test(value & 1, 1)) {
                    value = slot(0x1537f6, 0x30);
                    store(0x1537fa, value + field, 0, 1);
                    value = slot(0x1537fe, 0x18 + field * 4);
                    if (!equal(value, none)) {
                        unit = read(0x153807, header + 0x44);
                        weapon_flags(0x153812, unit, tags);
                        if (test(value & 1, 1)) {
                            value = slot(0x153831, 0x30);
                            store(0x153835, value + field + 2, 0, 1);
                        }
                    }
                }
            }
            field = increment(field);
            equal(field, 2);
        } while (less());
    }
    header = pop(0x153844);
    weapon = pop(0x153845);
    player = pop(0x153846);
    unit = pop(0x153847);
    release(24);
    finish(0x15384b, 8);
}
} // namespace halo2::native_frame_callbacks

#pragma once

#include "physics/runtime/native_tu15_frame_body_query.hpp"
#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_owner {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::row_body;
using native_tu15_weapon_reload::tag_pool;

inline constexpr std::uint32_t no_datum = 0xffffffffu;
inline constexpr unsigned parent_offset = 0x14u, gunner_offset = 0x24cu;
inline constexpr unsigned unit_flags = 0xbcu, controlled_attachment_bit = 26u;
inline constexpr unsigned object_row_kind = 3u, unit_types = 3u;

// Resolve the unit credited with the weapon. An attached unit can pass
// credit through to its parent unit or the parent's current gunner.
template<class State, class Lookup>
void resolve(State &state, Lookup lookup) {
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    Frame frame{state};
    auto &[result, definition, row, absent, stack, base, headers, holder] = frame.gp;
    auto &flags = frame.flags;

    definition = frame.read(0x107080u, object_pool);
    frame.push(0x107086u, absent);
    frame.at(0x107087u);
    result = flags.logic(result & 0xffffu, 4);
    frame.push(0x10708cu, headers);
    headers = frame.read(0x10708du, definition + object_rows);
    frame.at(0x107090u);
    row = result * 3u;
    result = frame.read(0x107093u, headers + row * 4u + row_body);
    frame.push(0x107097u, holder);
    holder = frame.read(0x107098u, result + parent_offset);
    frame.at(0x10709bu);
    absent = flags.logic(no_datum, 4);
    frame.at(0x10709eu);
    flags.minus(holder, no_datum, 4);
    frame.at(0x1070a1u);
    bool has_holder = !flags.zf;
    if (has_holder) {
        frame.push(0x1070a7u, unit_types);
        frame.at(0x1070a9u);
        result = holder;
        frame.child(0x1070abu, 0x1070b0u, [&](State &v) {
            if (!native_frame_body_query::after_call<0x1070abu>(v, holder, unit_types)) lookup(v);
        });
        frame.at(0x1070b0u);
        flags.logic(result, 4);
        frame.at(0x1070b2u);
        has_holder = !flags.zf;
    }

    if (has_holder) {
        definition = frame.read(0x1070b4u, result);
        row = frame.read(0x1070b6u, tag_pool);
        frame.at(0x1070bcu);
        definition = flags.logic(definition & 0xffffu, 4);
        frame.at(0x1070c2u);
        definition = flags.shift(definition, 4u, 4);
        definition = frame.read(0x1070c5u, row + definition + row_body);
        row = frame.read(0x1070c9u, definition + unit_flags);
        frame.at(0x1070cfu);
        row = flags.right(row, controlled_attachment_bit, 4, false);
        frame.at(0x1070d2u);
        flags.logic(row & 1u, 1);
        frame.at(0x1070d5u);
        if (!flags.zf) {
            definition = frame.read(0x1070d7u, result + parent_offset);
            frame.at(0x1070dau);
            flags.minus(definition, no_datum, 4);
            frame.at(0x1070ddu);
            if (!flags.zf) {
                frame.at(0x1070dfu);
                definition = flags.logic(definition & 0xffffu, 4);
                frame.at(0x1070e5u);
                definition *= 3u;
                state.set(ecx, frame.read(0x1070e8u, headers + definition * 4u + object_row_kind, 1), 1);
                frame.at(0x1070ecu);
                row = 1u;
                frame.at(0x1070f1u);
                row = flags.shift(row, definition & 0xffu, 4);
                frame.at(0x1070f3u);
                flags.logic(row & unit_types, 1);
                frame.at(0x1070f6u);
                if (!flags.zf) {
                    result = frame.read(0x1070f8u, result + parent_offset);
                    frame.at(0x1070fbu);
                    definition = result;
                    frame.at(0x1070fdu);
                    definition = flags.logic(definition & 0xffffu, 4);
                    frame.at(0x107103u);
                    definition *= 3u;
                    headers = frame.read(0x107106u, headers + definition * 4u + row_body);
                    definition = frame.read(0x10710au, headers + gunner_offset);
                    frame.at(0x107110u);
                    flags.minus(definition, no_datum, 4);
                    frame.at(0x107113u);
                    if (!flags.zf) {
                        frame.pop(0x107115u, edi);
                        frame.pop(0x107116u, esi);
                        frame.at(0x107117u);
                        result = definition;
                        frame.pop(0x107119u, ebx);
                        frame.finish(0x10711au, 0);
                        return;
                    }
                    frame.pop(0x10712eu, edi);
                    frame.pop(0x10712fu, esi);
                    frame.pop(0x107130u, ebx);
                    frame.finish(0x107131u, 0);
                    return;
                }
            }
        }

        result = frame.read(0x10711bu, result + gunner_offset);
        frame.at(0x107121u);
        flags.minus(result, no_datum, 4);
        frame.at(0x107124u);
        if (flags.zf) {
            frame.at(0x107126u);
            result = holder;
            frame.pop(0x107128u, edi);
            frame.pop(0x107129u, esi);
            frame.pop(0x10712au, ebx);
            frame.finish(0x10712bu, 0);
            return;
        }
    } else {
        frame.at(0x10712cu);
        result = absent;
    }
    frame.pop(0x10712eu, edi);
    frame.pop(0x10712fu, esi);
    frame.pop(0x107130u, ebx);
    frame.finish(0x107131u, 0);
}

} // namespace halo2::native_tu15_weapon_owner

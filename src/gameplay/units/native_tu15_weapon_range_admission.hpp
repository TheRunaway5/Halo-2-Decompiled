#pragma once

#include "gameplay/units/native_tu15_weapon_ranges_systems.hpp"
#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_range_admission {
using namespace native_tu15_weapon_reload;
namespace ranges = native_weapon_ranges;

enum class RejectedAt { unit, slot, weapon };

template<class State>
bool reject(Frame<State> &frame, RejectedAt stage) {
    if (stage == RejectedAt::weapon) frame.pop(0x1adf50u, ebx);
    if (stage != RejectedAt::unit) {
        frame.pop(0x1adf51u, edi);
        frame.pop(0x1adf52u, ebp);
    }
    frame.pop(0x1adf53u, ecx);
    frame.finish(0x1adf54u, 4u);
    return true;
}

// A failed admission returns before reading any range values. An admitted
// packet keeps its original frame for the range computation at 1ADD20.
template<class State>
bool run(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &query = frame.gp[ecx], &slot_or_tag = frame.gp[edx];
    auto &weapon = frame.gp[ebx], &unit_offset = frame.gp[ebp], &headers_or_definition = frame.gp[edi];

    frame.push(0x1adc90u, query);
    frame.at(0x1adc91u);
    state.set(eax, flags.logic(0u, 1), 1);
    frame.at(0x1adc93u);
    flags.minus(query, ranges::none, 4);
    frame.at(0x1adc96u);
    if (flags.zf) return reject(frame, RejectedAt::unit);

    frame.push(0x1adc9cu, unit_offset);
    frame.at(0x1adc9du);
    query = flags.logic(query & ranges::handle_mask, 4);
    frame.at(0x1adca3u);
    unit_offset = query * (object_stride / 4u);
    frame.push(0x1adca6u, headers_or_definition);
    headers_or_definition = frame.read(0x1adca7u, object_pool);
    query = frame.read(0x1adcadu, headers_or_definition + object_rows);
    frame.at(0x1adcb0u);
    unit_offset = flags.shift(unit_offset, 2u, 4);
    query = frame.read(0x1adcb3u, query + unit_offset + row_body);
    const auto slot = std::bit_cast<std::int8_t>(std::uint8_t(frame.read(0x1adcb7u, query + ranges::unit::primary, 1)));
    state.set(edx, std::uint32_t(std::int32_t(slot)), 2);
    frame.at(0x1adcbfu);
    flags.minus(slot_or_tag & 0xffffu, 0xffffu, 2);
    frame.at(0x1adcc3u);
    if (flags.zf) return reject(frame, RejectedAt::slot);

    frame.at(0x1adcc9u);
    slot_or_tag = std::uint32_t(std::int32_t(slot));
    frame.push(0x1adcccu, weapon);
    weapon = frame.read(0x1adccdu, query + 4u * slot_or_tag + ranges::unit::weapons);
    frame.at(0x1adcd4u);
    flags.minus(weapon, ranges::none, 4);
    frame.at(0x1adcd7u);
    if (flags.zf) return reject(frame, RejectedAt::weapon);

    slot_or_tag = frame.read(0x1adcddu, headers_or_definition + object_rows);
    frame.at(0x1adce0u);
    query = weapon;
    frame.at(0x1adce2u);
    query = flags.logic(query & ranges::handle_mask, 4);
    frame.at(0x1adce8u);
    query *= object_stride / 4u;
    query = frame.read(0x1adcebu, slot_or_tag + query * 4u + row_body);
    slot_or_tag = frame.read(0x1adcefu, query);
    query = frame.read(0x1adcf1u, tag_pool);
    frame.at(0x1adcf7u);
    slot_or_tag = flags.logic(slot_or_tag & ranges::handle_mask, 4);
    frame.at(0x1adcfdu);
    slot_or_tag = flags.shift(slot_or_tag, 4u, 4);
    headers_or_definition = frame.read(0x1add00u, query + slot_or_tag + row_body);
    query = frame.read(0x1add04u, frame.gp[esp] + 0x14u);
    frame.at(0x1add08u);
    flags.minus(query & 0xffffu, ranges::any, 2);
    frame.at(0x1add0cu);
    if (!flags.zf) return false;

    slot_or_tag = frame.read(0x1add0eu, headers_or_definition + ranges::weapon::flags);
    frame.at(0x1add14u);
    slot_or_tag = flags.right(slot_or_tag, ranges::weapon::unusable_bit, 4, false);
    frame.at(0x1add17u);
    flags.logic(slot_or_tag & 1u, 1);
    frame.at(0x1add1au);
    if (!flags.zf) return reject(frame, RejectedAt::weapon);
    return false;
}

} // namespace halo2::native_tu15_weapon_range_admission

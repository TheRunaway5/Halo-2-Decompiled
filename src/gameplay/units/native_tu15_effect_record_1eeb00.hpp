#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_effect_record_1eeb00 {
using native_tu15_weapon_reload::Frame;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

template<class State>
void publish(State &state) {
    Frame frame{state};
    const auto record = frame.gp[eax];
    auto &source = frame.gp[esi];
    auto &vector = frame.gp[ecx];
    auto &destination = frame.gp[edx];
    auto &component = frame.gp[edi];

    frame.store(0x1eeb00u, record + 0xbcu, 1, destination & 0xffu);
    frame.push(0x1eeb06u, source);
    source = frame.read(0x1eeb07u, frame.gp[esp] + 8u);
    frame.push(0x1eeb0bu, component);

    // Each vector can overlap the record or the saved stack words. The
    // original interleaves component loads, stores and the EDI restore.
    component = frame.read(0x1eeb0cu, source);
    frame.at(0x1eeb0eu);
    destination = record + 0xc0u;
    frame.store(0x1eeb14u, destination, 4, component);
    component = frame.read(0x1eeb16u, source + 4u);
    frame.store(0x1eeb19u, destination + 4u, 4, component);
    source = frame.read(0x1eeb1cu, source + 8u);
    frame.store(0x1eeb1fu, destination + 8u, 4, source);

    source = frame.read(0x1eeb22u, vector);
    frame.at(0x1eeb24u);
    destination = record + 0xccu;
    frame.store(0x1eeb2au, destination, 4, source);
    source = frame.read(0x1eeb2cu, vector + 4u);
    frame.store(0x1eeb2fu, destination + 4u, 4, source);
    vector = frame.read(0x1eeb32u, vector + 8u);
    frame.pop(0x1eeb35u, edi);
    frame.store(0x1eeb36u, destination + 8u, 4, vector);

    const auto scale = std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(state.xmm[0])));
    frame.store(0x1eeb39u, record + 0xd8u, 4, scale);
    frame.store(0x1eeb41u, record + 4u, 1, 1u);
    frame.pop(0x1eeb45u, esi);
    frame.finish(0x1eeb46u, 4u);
}
} // namespace halo2::native_tu15_effect_record_1eeb00

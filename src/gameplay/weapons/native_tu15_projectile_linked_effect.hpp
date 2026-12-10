#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_projectile_linked_effect {
using namespace native_tu15_weapon_reload;

inline constexpr unsigned effect_index = 0x14cu;
inline constexpr unsigned effect_block_size = 0x11cu, effect_block_offset = 0x11eu;
inline constexpr unsigned effect_record_bytes = 8u, effect_record_type = 3u;

template<class State>
void publish(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &projectile = frame.gp[eax], &index = frame.gp[ecx], &records = frame.gp[edx];

    index = frame.read(0x102460u, object_pool);
    records = frame.read(0x102466u, index + object_rows);
    frame.at(0x102469u);
    projectile = flags.logic(projectile & 0xffffu, 4);
    frame.at(0x10246eu);
    projectile *= object_stride / 4u;
    projectile = frame.read(0x102471u, records + projectile * 4u + row_body);
    index = frame.read(0x102475u, projectile + effect_index);
    frame.at(0x10247bu);
    flags.minus(index, 0xffffffffu, 4);
    frame.at(0x10247eu);
    if (!flags.zf) {
        records = std::uint32_t(std::int32_t(short_word(frame.read(0x102480u, projectile + effect_block_offset, 2))));
        frame.at(0x102487u);
        records = flags.plus(records, projectile, 4);
        frame.at(0x102489u);
        flags.logic(index, 4);
        frame.at(0x10248bu);
        if (flags.sf == flags.of) {
            auto &count = frame.gp[esi];
            frame.push(0x10248du, count);
            count = std::uint32_t(std::int32_t(short_word(frame.read(0x10248eu, projectile + effect_block_size, 2))));
            frame.at(0x102495u);
            count = flags.right(count, 3u, 4, false);
            frame.at(0x102498u);
            flags.minus(index, count, 4);
            frame.pop(0x10249au, esi);
            frame.at(0x10249bu);
            if (flags.sf != flags.of) {
                frame.store(0x10249du, records + index * effect_record_bytes, 1, effect_record_type);
                // The datum store uses the link reread after publishing the type.
                projectile = frame.read(0x1024a1u, projectile + effect_index);
                index = frame.read(0x1024a7u, frame.gp[esp] + 4u);
                frame.store(0x1024abu, records + projectile * effect_record_bytes + 4u, 4, index);
            }
        }
    }
    frame.finish(0x1024afu, 4u);
}

} // namespace halo2::native_tu15_projectile_linked_effect

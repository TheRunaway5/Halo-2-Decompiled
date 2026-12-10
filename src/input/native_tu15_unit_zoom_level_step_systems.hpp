#pragma once
// Native TU1.5 unit zoom level advance step (CAE40).
// Pure logic: resolves the unit's equipped weapon zoom levels (tail-forwarding
// to 0x1060E0 if the weapon supports zooming, or suppressing zoom if bit 0 of
// weapon flags +0x12E is set); otherwise advances binocular zoom level up to
// the scenario globals limit.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_zoom_level_step {

inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t game_globals_global = 0x4ecc1cu;
inline constexpr std::uint32_t weapon_zoom_tail_target = 0x1060e0u;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint8_t weapon_suppress_binocular_mask = 0x1u;

struct ObjectHeaderTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ObjectHeaderTable, data_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint32_t reserved[2];
    std::uint32_t object_ptr;
};
static_assert(sizeof(ObjectHeaderEntry) == 0xcu);
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct UnitObject {
    std::uint8_t reserved0[0x212];
    std::int8_t current_weapon_slot;
    std::uint8_t reserved1[0x5];
    std::uint32_t weapon_handles[4];
};
static_assert(offsetof(UnitObject, current_weapon_slot) == 0x212u);
static_assert(offsetof(UnitObject, weapon_handles) == 0x218u);

struct WeaponObject {
    std::uint32_t tag_datum;
};
static_assert(offsetof(WeaponObject, tag_datum) == 0x0u);

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct WeaponDefinition {
    std::uint8_t reserved0[0x12e];
    std::uint8_t flags_byte;
    std::uint8_t reserved1[0xcf];
    std::int16_t zoom_levels;
};
static_assert(offsetof(WeaponDefinition, flags_byte) == 0x12eu);
static_assert(offsetof(WeaponDefinition, zoom_levels) == 0x1feu);

struct GameGlobals {
    std::uint8_t reserved[0x134];
    std::uint32_t player_control_ptr;
};
static_assert(offsetof(GameGlobals, player_control_ptr) == 0x134u);

struct PlayerControlGlobals {
    std::uint8_t reserved[0xb8];
    std::int32_t binocular_zoom_levels;
};
static_assert(offsetof(PlayerControlGlobals, binocular_zoom_levels) == 0xb8u);

namespace unit_zoom_level_step {

enum class Access : unsigned {
    object_table_read,
    object_data_unit_read,
    unit_ptr_read,
    weapon_slot_read,
    weapon_handle_read,
    object_data_weapon_read,
    weapon_ptr_read,
    weapon_tag_datum_read,
    tag_instances_read,
    weapon_def_read,
    weapon_flags_read,
    weapon_zoom_levels_read,
    game_globals_read,
    player_control_read,
    binocular_levels_read,
};

enum class Outcome : unsigned {
    weapon_zoom_tail_forwarded,
    weapon_zoom_suppressed,
    no_binocular_zoom,
    binocular_zoom_maxed,
    binocular_zoom_incremented,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t unit_idx = frame.prologue_and_mask_unit(handle_index_mask);
    const std::uint32_t otbl = memory.load32(object_table_read, object_header_table_global);
    const std::uint32_t odata = memory.load32(object_data_unit_read, otbl + offsetof(ObjectHeaderTable, data_ptr));
    const std::uint32_t unit = memory.load32(unit_ptr_read, odata + unit_idx * sizeof(ObjectHeaderEntry) + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint8_t slot8 = memory.load8(weapon_slot_read, unit + offsetof(UnitObject, current_weapon_slot));
    const auto [has_slot, slot_i32] = frame.check_weapon_slot(slot8);
    if (has_slot) {
        const std::uint32_t wh = memory.load32(weapon_handle_read, unit + offsetof(UnitObject, weapon_handles) + slot_i32 * 4u);
        frame.set_weapon_handle(wh);
    }
    if (!frame.init_result_and_is_weapon_invalid(invalid_handle)) {
        const std::uint32_t odata2 = memory.load32(object_data_weapon_read, otbl + offsetof(ObjectHeaderTable, data_ptr));
        const std::uint32_t widx = frame.compute_weapon_index(handle_index_mask);
        const std::uint32_t wobj = memory.load32(weapon_ptr_read, odata2 + widx * sizeof(ObjectHeaderEntry) + offsetof(ObjectHeaderEntry, object_ptr));
        const std::uint32_t wtag = memory.load32(weapon_tag_datum_read, wobj + offsetof(WeaponObject, tag_datum));
        const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
        const std::uint32_t toff = frame.compute_tag_off(wtag, handle_index_mask, tag_entry_shift);
        const std::uint32_t wdef = memory.load32(weapon_def_read, tags + toff + offsetof(TagInstance, definition_ptr));
        const std::uint8_t wflags = memory.load8(weapon_flags_read, wdef + offsetof(WeaponDefinition, flags_byte));
        frame.mask_weapon_flag(wflags, weapon_suppress_binocular_mask);
        const std::uint16_t zlev = memory.load16(weapon_zoom_levels_read, wdef + offsetof(WeaponDefinition, zoom_levels));
        if (frame.weapon_has_zoom(zlev)) {
            frame.tail_enter_weapon_zoom(weapon_zoom_tail_target);
            return Outcome::weapon_zoom_tail_forwarded;
        }
        if (frame.is_weapon_suppress_set()) {
            frame.finish();
            return Outcome::weapon_zoom_suppressed;
        }
    }

    const std::uint32_t gg = memory.load32(game_globals_read, game_globals_global);
    const std::uint32_t pc = memory.load32(player_control_read, gg + offsetof(GameGlobals, player_control_ptr));
    const std::uint32_t bino = memory.load32(binocular_levels_read, pc + offsetof(PlayerControlGlobals, binocular_zoom_levels));
    if (!frame.has_binocular_levels(bino)) {
        frame.finish();
        return Outcome::no_binocular_zoom;
    }
    const bool incremented = frame.try_increment_binocular(bino);
    frame.finish();
    return incremented ? Outcome::binocular_zoom_incremented : Outcome::binocular_zoom_maxed;
}

} // namespace unit_zoom_level_step
} // namespace halo2::native_unit_zoom_level_step

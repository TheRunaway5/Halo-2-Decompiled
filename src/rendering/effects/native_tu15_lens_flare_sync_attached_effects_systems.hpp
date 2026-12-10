#pragma once
// Native TU1.5 lens flare attached-effects synchronizer (179B40).
// Pure logic: when game mode == 3 and the active UI screen node has kind 6 or 9,
// iterates all effects in 0x4F720C via 0x16EA60, updates eligible effects with
// 17C710/17CD10, and synchronizes every attached location in 0x51DF74 via 0x1772C0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_flare_sync_attached_effects {

inline constexpr std::uint32_t game_globals_global = 0x4f3218u;
inline constexpr std::uint32_t ui_root_node_global = 0x55c5f0u;
inline constexpr std::uint32_t effects_table_global = 0x4f720cu;
inline constexpr std::uint32_t effect_locations_table_global = 0x51df74u;
inline constexpr std::uint32_t required_game_mode = 3u;
inline constexpr std::uint32_t screen_kind_a = 6u;
inline constexpr std::uint32_t screen_kind_b = 9u;
inline constexpr std::uint32_t effect_stride = 0x190u;
inline constexpr std::uint32_t location_stride = 0x54u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t next_datum_target = 0x16ea60u;
inline constexpr std::uint32_t sync_location_target = 0x1772c0u;

struct GameGlobals {
    std::uint8_t reserved0[0x8];
    std::uint32_t game_mode;
    std::uint8_t reserved1[0x1114];
    std::uint8_t active_flag;
};
static_assert(offsetof(GameGlobals, game_mode) == 0x8u);
static_assert(offsetof(GameGlobals, active_flag) == 0x1120u);

struct UiScreenNode {
    std::uint32_t reserved0;
    std::uint32_t fallback_flag;
    std::uint8_t reserved1[0x8];
    std::uint32_t child_node;
    std::uint8_t reserved2[0x5c];
    std::uint32_t screen_kind;
};
static_assert(offsetof(UiScreenNode, fallback_flag) == 0x4u);
static_assert(offsetof(UiScreenNode, child_node) == 0x10u);
static_assert(offsetof(UiScreenNode, screen_kind) == 0x70u);

struct DatumTable {
    std::uint8_t reserved0[0x24];
    std::uint32_t stride;
    std::uint8_t reserved1[0x1c];
    std::uint32_t data;
};
static_assert(offsetof(DatumTable, stride) == 0x24u);
static_assert(offsetof(DatumTable, data) == 0x44u);

struct EffectRecord {
    std::uint16_t salt;
    std::uint16_t flags;
    std::uint8_t reserved[0xf8];
    std::uint32_t first_location_datum;
};
static_assert(offsetof(EffectRecord, flags) == 0x2u);
static_assert(offsetof(EffectRecord, first_location_datum) == 0xfcu);

struct EffectLocationRecord {
    std::uint8_t reserved[0x38];
    std::uint32_t next_location_datum;
};
static_assert(offsetof(EffectLocationRecord, next_location_datum) == 0x38u);

namespace lens_flare_sync_attached_effects {

enum class Access : unsigned {
    game_globals_read,
    game_active_flag_read,
    game_mode_read,
    ui_root_read,
    ui_root_child_read,
    ui_walk_child_read,
    ui_root_fallback_read,
    ui_screen_kind_read,
    effects_table_init_read,
    init_table_stride_read,
    init_table_data_read,
    init_entry_salt_read,
    local_datum_init_write,
    local_datum_loop_read,
    effects_data_loop_read,
    effect_first_loc_read,
    effect_flag_bit0_read,
    effect_flags_word_read,
    effects_table_after_update_read,
    loc_table_read,
    loc_data_read,
    loc_next_read,
    effects_table_after_locs_read,
    local_datum_next_check_read,
    next_table_stride_read,
    next_table_data_read,
    next_entry_salt_read,
    local_datum_next_write,
};

enum class Outcome : unsigned {
    no_game_globals,
    game_inactive,
    wrong_game_mode,
    no_ui_node,
    wrong_screen_kind,
    empty_effects_table,
    synced_effects_and_locations,
    synced_effects_without_update,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ecx();
    const std::uint32_t gg = memory.load32(game_globals_read, game_globals_global);
    if (frame.is_zero_dword(gg)) {
        frame.finish_early();
        return Outcome::no_game_globals;
    }
    const std::uint8_t active = memory.load8(game_active_flag_read, gg + offsetof(GameGlobals, active_flag));
    if (frame.is_zero_byte(active)) {
        frame.finish_early();
        return Outcome::game_inactive;
    }
    const std::uint32_t mode = memory.load32(game_mode_read, gg + offsetof(GameGlobals, game_mode));
    if (!frame.is_required_mode(mode)) {
        frame.finish_early();
        return Outcome::wrong_game_mode;
    }

    const std::uint32_t ui_root = memory.load32(ui_root_read, ui_root_node_global);
    if (frame.is_zero_dword(ui_root)) {
        frame.finish_early();
        return Outcome::no_ui_node;
    }

    std::uint32_t node = memory.load32(ui_root_child_read, ui_root + offsetof(UiScreenNode, child_node));
    bool found_tail = false;
    if (!frame.is_zero_dword(node)) {
        while (true) {
            const std::uint32_t next = memory.load32(ui_walk_child_read, node + offsetof(UiScreenNode, child_node));
            if (frame.is_zero_dword(next)) {
                found_tail = true;
                break;
            }
            node = frame.advance_ui_node(next);
            if (frame.is_zero_dword(node)) break;
        }
    }
    if (!found_tail) {
        const std::uint32_t fb = memory.load32(ui_root_fallback_read, ui_root + offsetof(UiScreenNode, fallback_flag));
        if (frame.is_zero_dword(fb)) {
            node = frame.select_ui_root(ui_root);
        }
    }
    if (frame.is_zero_dword(node)) {
        frame.finish_early();
        return Outcome::no_ui_node;
    }

    const std::uint32_t skind = memory.load32(ui_screen_kind_read, node + offsetof(UiScreenNode, screen_kind));
    if (!frame.is_target_screen_kind(skind)) {
        frame.finish_early();
        return Outcome::wrong_screen_kind;
    }

    frame.push_ebp();
    std::uint32_t eff_tbl = memory.load32(effects_table_init_read, effects_table_global);
    const std::uint32_t first_idx = frame.call_next_datum_init(eff_tbl, next_datum_target);
    std::uint32_t datum = frame.init_invalid_ecx();
    if (!frame.is_invalid_datum(first_idx)) {
        const std::uint32_t stride = memory.load32(init_table_stride_read, eff_tbl + offsetof(DatumTable, stride));
        const std::uint32_t data = memory.load32(init_table_data_read, eff_tbl + offsetof(DatumTable, data));
        const std::uint32_t off = frame.mul_stride_idx(stride, first_idx);
        const std::uint16_t salt = memory.load16(init_entry_salt_read, data + off);
        datum = frame.pack_datum(salt, first_idx);
    }
    const bool init_empty = frame.is_invalid_datum(datum);
    memory.store32(local_datum_init_write, frame.esp_off(0x4u), datum);
    if (init_empty) {
        frame.finish_after_ebp();
        return Outcome::empty_effects_table;
    }

    frame.push_loop_regs();
    bool updated_any = false;
    while (true) {
        const std::uint32_t cur_datum = memory.load32(local_datum_loop_read, frame.esp_off(0x10u));
        const std::uint32_t eff_data = memory.load32(effects_data_loop_read, eff_tbl + offsetof(DatumTable, data));
        const std::uint32_t eff_off = frame.compute_effect_offset(cur_datum);
        std::uint32_t loc_datum = memory.load32(effect_first_loc_read, eff_data + eff_off + offsetof(EffectRecord, first_location_datum));
        const std::uint32_t eff_ptr = frame.set_effect_ptr(eff_data, eff_off);

        const std::uint8_t flag_b0 = memory.load8(effect_flag_bit0_read, eff_ptr + offsetof(EffectRecord, flags));
        if (frame.has_flag_bit0(flag_b0)) {
            const std::uint16_t fword = memory.load16(effect_flags_word_read, eff_ptr + offsetof(EffectRecord, flags));
            if (frame.check_effect_eligible(fword)) {
                frame.call_effect_update(cur_datum, eff_ptr);
                eff_tbl = memory.load32(effects_table_after_update_read, effects_table_global);
                updated_any = true;
            }
        }

        if (!frame.is_invalid_datum(loc_datum)) {
            while (true) {
                const std::uint32_t loc_tbl = memory.load32(loc_table_read, effect_locations_table_global);
                const std::uint32_t loc_data = memory.load32(loc_data_read, loc_tbl + offsetof(DatumTable, data));
                const std::uint32_t loc_ptr = frame.prepare_and_call_location_sync(loc_datum, loc_data, sync_location_target);
                loc_datum = memory.load32(loc_next_read, loc_ptr + offsetof(EffectLocationRecord, next_location_datum));
                if (frame.is_invalid_datum(loc_datum)) break;
            }
            eff_tbl = memory.load32(effects_table_after_locs_read, effects_table_global);
        }

        const std::uint32_t prev_datum = memory.load32(local_datum_next_check_read, frame.esp_off(0x10u));
        const std::uint32_t next_idx = frame.call_next_datum_loop(prev_datum, eff_tbl, next_datum_target);
        std::uint32_t next_datum = frame.init_invalid_ecx();
        if (!frame.is_invalid_datum(next_idx)) {
            const std::uint32_t stride = memory.load32(next_table_stride_read, eff_tbl + offsetof(DatumTable, stride));
            const std::uint32_t data = memory.load32(next_table_data_read, eff_tbl + offsetof(DatumTable, data));
            const std::uint32_t off = frame.mul_stride_idx(stride, next_idx);
            const std::uint16_t salt = memory.load16(next_entry_salt_read, data + off);
            next_datum = frame.pack_datum(salt, next_idx);
        }
        const bool done = frame.is_invalid_datum(next_datum);
        memory.store32(local_datum_next_write, frame.esp_off(0x10u), next_datum);
        if (done) break;
    }

    frame.finish_full();
    return updated_any ? Outcome::synced_effects_and_locations : Outcome::synced_effects_without_update;
}

} // namespace lens_flare_sync_attached_effects
} // namespace halo2::native_lens_flare_sync_attached_effects

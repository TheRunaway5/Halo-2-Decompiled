#pragma once
// Native TU1.5 teleporter blocked HUD message dispatch (1A6530).
// Pure logic: resolves the player record, initializes a 256-wchar stack buffer
// via 0x32A8ED, resolves the localized blocked-teleporter string through the
// multiplayer globals/HUD string table (0x1A9D90) when available, and sends
// the HUD message for player->local_user_index via 0x25AAF1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_teleporter_blocked_hud_message {

inline constexpr std::uint32_t players_table_global = 0x4f54f4u;
inline constexpr std::uint32_t game_globals_global = 0x4ecc1cu;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t hud_globals_global = 0x51df94u;
inline constexpr std::uint32_t default_format_global = 0x45c7ccu;

inline constexpr std::uint32_t format_init_target = 0x32a8edu;
inline constexpr std::uint32_t string_lookup_target = 0x1a9d90u;
inline constexpr std::uint32_t hud_message_target = 0x25aaf1u;

inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t player_stride = 0x21cu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t invalid_string_id = 0xffffffffu;
inline constexpr std::uint32_t wchar_buf_capacity = 0xffu;
inline constexpr std::uint32_t frame_bytes = 0x200u;

struct PlayerTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(PlayerTable, data_ptr) == 0x44u);

struct PlayerRecord {
    std::uint8_t reserved[0x28];
    std::int16_t local_user_index;
    std::uint8_t reserved2[0x1f2];
};
static_assert(sizeof(PlayerRecord) == 0x21cu);
static_assert(offsetof(PlayerRecord, local_user_index) == 0x28u);

struct GameGlobals {
    std::uint8_t reserved[0x16c];
    std::uint32_t matg_tag_datum;
};
static_assert(offsetof(GameGlobals, matg_tag_datum) == 0x16cu);

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct MatgDefinition {
    std::uint8_t reserved[0x8];
    std::uint32_t mp_info_count;
    std::uint32_t mp_info_ptr;
};
static_assert(offsetof(MatgDefinition, mp_info_count) == 0x8u);
static_assert(offsetof(MatgDefinition, mp_info_ptr) == 0xcu);

struct MpInfoBlock {
    std::uint8_t reserved[0x534];
    std::uint32_t runtime_data_ptr;
};
static_assert(offsetof(MpInfoBlock, runtime_data_ptr) == 0x534u);

struct MpRuntimeData {
    std::uint8_t reserved[0xf8];
    std::uint32_t blocked_string_id;
};
static_assert(offsetof(MpRuntimeData, blocked_string_id) == 0xf8u);

struct HudGlobals {
    std::uint8_t reserved[0x3fc];
    std::uint32_t string_table_tag;
};
static_assert(offsetof(HudGlobals, string_table_tag) == 0x3fcu);

namespace teleporter_blocked_hud_message {

enum class Access : unsigned {
    players_table_read,
    players_data_read,
    buf_head_zero_write,
    game_globals_read,
    tag_instances_read,
    buf_tail_zero_write,
    matg_datum_read,
    matg_def_read,
    mp_info_count_read,
    mp_info_ptr_read,
    mp_runtime_ptr_read,
    hud_globals_read,
    blocked_string_id_read,
    buf_reset_zero_write,
    hud_string_tag_read,
    player_user_index_read,
};

enum class Outcome : unsigned {
    no_mp_info,
    no_hud_globals,
    invalid_hud_string_tag,
    localized_and_sent,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.alloc_frame(frame_bytes);
    const std::uint32_t ptbl = memory.load32(players_table_read, players_table_global);
    const std::uint32_t off = frame.compute_player_offset(handle_index_mask, player_stride);
    frame.push_ebx();
    const std::uint32_t pdata = memory.load32(players_data_read, ptbl + offsetof(PlayerTable, data_ptr));
    const std::uint32_t player = frame.prepare_format_call(pdata, off, wchar_buf_capacity, default_format_global);
    memory.store16(buf_head_zero_write, frame.esp_off(0x10u), 0u);
    frame.set_ebx_and_call_format(player, format_init_target);

    const std::uint32_t gglob = memory.load32(game_globals_read, game_globals_global);
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    memory.store16(buf_tail_zero_write, frame.esp_off(0x20eu), 0u);
    const std::uint32_t matg_datum = memory.load32(matg_datum_read, gglob + offsetof(GameGlobals, matg_tag_datum));
    const std::uint32_t tag_off = frame.compute_tag_offset(matg_datum, handle_index_mask, tag_entry_shift);
    const std::uint32_t matg_def = memory.load32(matg_def_read, tags + tag_off + offsetof(TagInstance, definition_ptr));
    const std::uint32_t mp_cnt = memory.load32(mp_info_count_read, matg_def + offsetof(MatgDefinition, mp_info_count));
    frame.pop_cdecl_format_args();

    Outcome out = Outcome::no_mp_info;
    if (frame.is_nonzero(mp_cnt)) {
        const std::uint32_t mp_info = memory.load32(mp_info_ptr_read, matg_def + offsetof(MatgDefinition, mp_info_ptr));
        const std::uint32_t mp_rt = memory.load32(mp_runtime_ptr_read, mp_info + offsetof(MpInfoBlock, runtime_data_ptr));
        const std::uint32_t hud_g = memory.load32(hud_globals_read, hud_globals_global);
        const bool has_hud = frame.test_hud_globals(hud_g);
        frame.push_edi();
        (void)memory.load32(blocked_string_id_read, mp_rt + offsetof(MpRuntimeData, blocked_string_id));
        memory.store16(buf_reset_zero_write, frame.esp_off(8u), 0u);
        if (!has_hud) {
            out = Outcome::no_hud_globals;
        } else {
            const std::uint32_t str_tag = memory.load32(hud_string_tag_read, hud_g + offsetof(HudGlobals, string_table_tag));
            if (frame.is_invalid_tag(str_tag, invalid_string_id)) {
                out = Outcome::invalid_hud_string_tag;
            } else {
                frame.call_string_lookup(string_lookup_target);
                out = Outcome::localized_and_sent;
            }
        }
        frame.pop_edi();
    }

    frame.push_buf_for_hud_send();
    const std::uint16_t user_idx = memory.load16(player_user_index_read, player + offsetof(PlayerRecord, local_user_index));
    frame.call_hud_message(user_idx, hud_message_target);
    frame.finish(frame_bytes);
    return out;
}

} // namespace teleporter_blocked_hud_message
} // namespace halo2::native_teleporter_blocked_hud_message

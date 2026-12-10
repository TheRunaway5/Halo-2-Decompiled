#pragma once
// Native TU1.5 teleporter entrance proximity mark (1A6930).
// Pure logic: when a teleporter pair's cooldown is zero, reads the entrance
// netgame flag position, iterates active players (0x1A8F10), queries each
// player's unit center (0xBBE00), and sets proximity bit 0x80 on unmounted
// players within the squared trigger radius (0x46A130).
#include <cstddef>
#include <cstdint>

namespace halo2::native_teleporter_entrance_mark {

inline constexpr std::uint32_t scenario_ptr_global = 0x4ecc20u;
inline constexpr std::uint32_t players_table_global = 0x4f54f4u;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t trigger_radius_sq_global = 0x46a130u;

inline constexpr std::uint32_t player_iter_next_target = 0x1a8f10u;
inline constexpr std::uint32_t object_center_target = 0xbbe00u;

inline constexpr std::uint32_t netgame_flag_stride_shift = 5u;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint8_t proximity_flag_bit = 0x80u;
inline constexpr std::uint32_t frame_bytes = 0x1cu;

struct TeleporterPair {
    std::uint32_t entrance_flag_index;
    std::uint32_t exit_flag_index;
    std::uint32_t cooldown_ticks;
};
static_assert(offsetof(TeleporterPair, entrance_flag_index) == 0x0u);
static_assert(offsetof(TeleporterPair, cooldown_ticks) == 0x8u);

struct ScenarioHeader {
    std::uint8_t reserved[0x11c];
    std::uint32_t netgame_flags_ptr;
};
static_assert(offsetof(ScenarioHeader, netgame_flags_ptr) == 0x11cu);

struct NetgameFlag {
    std::uint32_t pos_x_bits;
    std::uint32_t pos_y_bits;
    std::uint32_t pos_z_bits;
    std::uint8_t reserved[0x14];
};
static_assert(sizeof(NetgameFlag) == 0x20u);

struct PlayerRecord {
    std::uint8_t reserved[0x2];
    std::uint8_t flags_byte2;
    std::uint8_t reserved2[0x29];
    std::uint32_t unit_handle;
};
static_assert(offsetof(PlayerRecord, flags_byte2) == 0x2u);
static_assert(offsetof(PlayerRecord, unit_handle) == 0x2cu);

struct ObjectHeaderTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ObjectHeaderTable, data_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint8_t reserved[0x8];
    std::uint32_t object_ptr;
};
static_assert(sizeof(ObjectHeaderEntry) == 0xcu);
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct GameObject {
    std::uint8_t reserved[0x14];
    std::uint32_t parent_handle;
};
static_assert(offsetof(GameObject, parent_handle) == 0x14u);

namespace teleporter_entrance_mark {

enum class Access : unsigned {
    cooldown_read,
    entrance_flag_idx_read,
    scenario_ptr_read,
    netgame_flags_read,
    flag_pos_y_read,
    flag_pos_x_read,
    local_pos_x_write,
    flag_pos_z_read,
    players_table_read,
    iter_table_write,
    local_pos_y_write,
    local_pos_z_write,
    iter_slot_init_write,
    iter_handle_init_write,
    local_pos_z_reload_read,
    local_pos_y_reload_read,
    local_pos_x_reload_read,
    object_table_read,
    iter_player_ptr_read,
    player_unit_handle_read,
    object_data_read,
    center_x_read,
    center_y_read,
    center_z_read,
    object_ptr_read,
    parent_handle_read,
    radius_sq_read,
    player_flags_read,
    player_flags_write,
};

enum class Outcome : unsigned {
    cooldown_active,
    no_players,
    scanned_none_marked,
    scanned_and_marked,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t pair_ptr = frame.eax_val();
    const std::uint32_t cooldown = memory.load32(cooldown_read, pair_ptr + offsetof(TeleporterPair, cooldown_ticks));
    frame.alloc_frame(frame_bytes);
    if (frame.is_nonzero(cooldown)) {
        frame.finish_early(frame_bytes);
        return Outcome::cooldown_active;
    }

    const std::uint32_t flag_idx = memory.load32(entrance_flag_idx_read, pair_ptr + offsetof(TeleporterPair, entrance_flag_index));
    const std::uint32_t scen = memory.load32(scenario_ptr_read, scenario_ptr_global);
    const std::uint32_t flags_base = memory.load32(netgame_flags_read, scen + offsetof(ScenarioHeader, netgame_flags_ptr));
    const std::uint32_t flag_off = frame.shift_flag_index(flag_idx, netgame_flag_stride_shift);
    const std::uint32_t pos_y = memory.load32(flag_pos_y_read, flags_base + flag_off + offsetof(NetgameFlag, pos_y_bits));
    const std::uint32_t flag_ptr = frame.add_flag_ptr(flag_off, flags_base);
    const std::uint32_t pos_x = memory.load32(flag_pos_x_read, flag_ptr + offsetof(NetgameFlag, pos_x_bits));
    memory.store32(local_pos_x_write, frame.esp_off(0u), pos_x);
    const std::uint32_t pos_z = memory.load32(flag_pos_z_read, flag_ptr + offsetof(NetgameFlag, pos_z_bits));
    const std::uint32_t ptbl = memory.load32(players_table_read, players_table_global);
    memory.store32(iter_table_write, frame.esp_off(0x10u), ptbl);
    frame.set_minus_one_and_push_esi();
    memory.store32(local_pos_y_write, frame.esp_off(8u), pos_y);
    memory.store32(local_pos_z_write, frame.esp_off(0xcu), pos_z);
    memory.store32(iter_slot_init_write, frame.esp_off(0x1cu), invalid_handle);
    memory.store32(iter_handle_init_write, frame.esp_off(0x18u), invalid_handle);

    if (!frame.call_iter_first(player_iter_next_target)) {
        frame.finish_esi(frame_bytes);
        return Outcome::no_players;
    }

    const std::uint32_t lz = memory.load32(local_pos_z_reload_read, frame.esp_off(0xcu));
    const std::uint32_t ly = memory.load32(local_pos_y_reload_read, frame.esp_off(8u));
    const std::uint32_t lx = memory.load32(local_pos_x_reload_read, frame.esp_off(4u));
    frame.load_entrance_pos_xmms(lz, ly, lx);
    frame.push_ebx_ebp();
    const std::uint32_t otbl = memory.load32(object_table_read, object_header_table_global);
    frame.push_edi();

    bool any_marked = false;
    do {
        const std::uint32_t player = memory.load32(iter_player_ptr_read, frame.esp_off(0x1cu));
        const std::uint32_t unit_h = memory.load32(player_unit_handle_read, player + offsetof(PlayerRecord, unit_handle));
        frame.call_object_center(unit_h, object_center_target);

        const std::uint32_t odata = memory.load32(object_data_read, otbl + offsetof(ObjectHeaderTable, data_ptr));
        const std::uint32_t cx = memory.load32(center_x_read, frame.esp_off(0x10u));
        const std::uint32_t cy = memory.load32(center_y_read, frame.esp_off(0x14u));
        const std::uint32_t cz = memory.load32(center_z_read, frame.esp_off(0x18u));
        const std::uint32_t ooff = frame.load_center_and_obj_offset(cx, cy, cz, unit_h, handle_index_mask);
        const std::uint32_t obj = memory.load32(object_ptr_read, odata + ooff + offsetof(ObjectHeaderEntry, object_ptr));
        const std::uint32_t parent_h = memory.load32(parent_handle_read, obj + offsetof(GameObject, parent_handle));
        if (frame.diff_and_is_unmounted(parent_h, invalid_handle)) {
            frame.compute_dist_sq();
            const std::uint32_t rsq = memory.load32(radius_sq_read, trigger_radius_sq_global);
            if (frame.is_within_radius(rsq)) {
                const std::uint8_t cur = memory.load8(player_flags_read, player + offsetof(PlayerRecord, flags_byte2));
                const std::uint8_t upd = frame.or_flag(cur, proximity_flag_bit);
                memory.store8(player_flags_write, player + offsetof(PlayerRecord, flags_byte2), upd);
                any_marked = true;
            }
        }
    } while (frame.call_iter_next(player_iter_next_target));

    frame.finish_all(frame_bytes);
    return any_marked ? Outcome::scanned_and_marked : Outcome::scanned_none_marked;
}

} // namespace teleporter_entrance_mark
} // namespace halo2::native_teleporter_entrance_mark

#pragma once
// Native TU1.5 teleporter exit probe and blocking-player flag mark (1A66B0).
// Pure logic: resolves the teleporting player and exit netgame flag position,
// queries unit radius/height (0xE1B40), runs sphere collision probe (0x16D2A0)
// and physics shape containment (24F200), and if blocked by a biped/vehicle
// belonging to a player, marks bit 0x4 on that player and calls 0xB1A40.
#include <cstddef>
#include <cstdint>

namespace halo2::native_teleporter_exit_probe {

inline constexpr std::uint32_t chkstk_target = 0x32a660u;
inline constexpr std::uint32_t unit_dims_target = 0xe1b40u;
inline constexpr std::uint32_t sphere_probe_target = 0x16d2a0u;
inline constexpr std::uint32_t blocking_notify_target = 0xb1a40u;

inline constexpr std::uint32_t players_table_global = 0x4f54f4u;
inline constexpr std::uint32_t scenario_ptr_global = 0x4ecc20u;
inline constexpr std::uint32_t half_float_global = 0x46a0ccu;
inline constexpr std::uint32_t probe_filter_global = 0x500038u;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;

inline constexpr std::uint32_t stack_frame_bytes = 0xb85cu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t player_stride = 0x21cu;
inline constexpr std::uint32_t netgame_flag_stride_shift = 5u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint8_t blocking_type_mask = 0x3u;
inline constexpr std::uint8_t blocked_player_flag_bit = 0x4u;
inline constexpr std::uint32_t blocking_notify_code = 0x8u;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct PlayerTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(PlayerTable, data_ptr) == 0x44u);

struct PlayerRecord {
    std::uint8_t reserved[0x2];
    std::uint8_t flags_byte2;
    std::uint8_t reserved1[0x29];
    std::uint32_t unit_handle;
    std::uint8_t reserved2[0x1ec];
};
static_assert(sizeof(PlayerRecord) == 0x21cu);
static_assert(offsetof(PlayerRecord, flags_byte2) == 0x2u);
static_assert(offsetof(PlayerRecord, unit_handle) == 0x2cu);

struct ScenarioHeader {
    std::uint8_t reserved[0x11c];
    std::uint32_t netgame_flags_ptr;
};
static_assert(offsetof(ScenarioHeader, netgame_flags_ptr) == 0x11cu);

struct TeleporterPair {
    std::uint32_t entrance_flag_index;
    std::uint32_t exit_flag_index;
};
static_assert(offsetof(TeleporterPair, exit_flag_index) == 0x4u);

struct NetgameFlag {
    std::uint32_t pos_x_bits;
    std::uint32_t pos_y_bits;
    std::uint32_t pos_z_bits;
    std::uint8_t reserved[0x14];
};
static_assert(sizeof(NetgameFlag) == 0x20u);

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
    std::uint8_t reserved[0xaa];
    std::uint8_t object_type;
    std::uint8_t reserved2[0x91];
    std::uint32_t player_handle;
};
static_assert(offsetof(GameObject, object_type) == 0xaau);
static_assert(offsetof(GameObject, player_handle) == 0x13cu);

namespace teleporter_exit_probe {

enum class Access : unsigned {
    arg_player_handle_read,
    players_table_read,
    players_data_read,
    scenario_ptr_read,
    exit_flag_index_read,
    netgame_flags_read,
    flag_pos_y_read,
    flag_pos_z_read,
    flag_pos_x_read,
    player_unit_handle_read,
    dims_height_read,
    half_float_read,
    dims_radius_add_read,
    dims_radius_eax_read,
    local_probe_z_tmp_write,
    local_probe_z_reload_read,
    dims_extra_read,
    local_sphere_x_write,
    local_sphere_y_write,
    local_sphere_z_write,
    player_unit_handle2_read,
    local_probe_r_write,
    local_probe_r_reload_read,
    local_pt_z_tmp_write,
    local_pt_z_reload_read,
    dims_height2_read,
    local_pt_x_write,
    local_pt_y_write,
    local_pt_z_write,
    hit_object_handle_read,
    object_table_read,
    object_data_read,
    object_ptr_read,
    object_type_read,
    blocking_player_handle_read,
    players_table2_read,
    players_data2_read,
    blocking_flags_read,
    blocking_flags_write,
    blocking_player_idx_read,
};

enum class Outcome : unsigned {
    sphere_probe_clear,
    shape_probe_clear,
    blocked_no_object,
    blocked_non_unit_type,
    blocked_no_player,
    blocked_player_marked,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.call_chkstk(stack_frame_bytes, chkstk_target);
    const std::uint32_t player_h = memory.load32(arg_player_handle_read, frame.esp_off(stack_frame_bytes + 4u));
    const std::uint32_t ptbl = memory.load32(players_table_read, players_table_global);
    const std::uint32_t poff = frame.compute_player_offset(player_h, handle_index_mask, player_stride);
    frame.push_ebx();
    const std::uint32_t pdata = memory.load32(players_data_read, ptbl + offsetof(PlayerTable, data_ptr));
    const std::uint32_t scen = memory.load32(scenario_ptr_read, scenario_ptr_global);
    const std::uint32_t player_ptr = frame.finish_player_ptr_and_push_ebp_esi(poff, pdata);
    const std::uint32_t flag_idx = memory.load32(exit_flag_index_read, frame.edx_val() + offsetof(TeleporterPair, exit_flag_index));
    const std::uint32_t flags_base = memory.load32(netgame_flags_read, scen + offsetof(ScenarioHeader, netgame_flags_ptr));
    const std::uint32_t flag_off = frame.shift_flag_index(flag_idx, netgame_flag_stride_shift);
    const std::uint32_t pos_y = memory.load32(flag_pos_y_read, flags_base + flag_off + offsetof(NetgameFlag, pos_y_bits));
    const std::uint32_t pos_z = memory.load32(flag_pos_z_read, flags_base + flag_off + offsetof(NetgameFlag, pos_z_bits));
    const std::uint32_t flag_ptr = frame.finish_flag_ptr_and_push_edi(flag_off, flags_base);
    const std::uint32_t pos_x = memory.load32(flag_pos_x_read, flag_ptr + offsetof(NetgameFlag, pos_x_bits));
    frame.push_unit_dims_args();
    const std::uint32_t unit_h = memory.load32(player_unit_handle_read, player_ptr + offsetof(PlayerRecord, unit_handle));
    frame.call_unit_dims(unit_h, unit_dims_target);

    const std::uint32_t h_bits = memory.load32(dims_height_read, frame.esp_off(0x14u));
    const std::uint32_t half_b = memory.load32(half_float_read, half_float_global);
    const std::uint32_t r_bits = memory.load32(dims_radius_add_read, frame.esp_off(0x10u));
    frame.compute_probe_extent(h_bits, half_b, r_bits);
    const std::uint32_t r_eax = memory.load32(dims_radius_eax_read, frame.esp_off(0x10u));
    memory.store32(local_probe_z_tmp_write, frame.esp_off(0x2cu), pos_z);
    const std::uint32_t z_tmp = memory.load32(local_probe_z_reload_read, frame.esp_off(0x2cu));
    frame.set_xmm1_and_push_result_buf(z_tmp);
    const std::uint32_t extra = memory.load32(dims_extra_read, frame.esp_off(0x18u));
    frame.push_invalid_and_add_z(invalid_handle);
    memory.store32(local_sphere_x_write, frame.esp_off(0x2cu), pos_x);
    memory.store32(local_sphere_y_write, frame.esp_off(0x30u), pos_y);
    memory.store32(local_sphere_z_write, frame.esp_off(0x34u), frame.xmm1_bits());
    const std::uint32_t unit_h2 = memory.load32(player_unit_handle2_read, player_ptr + offsetof(PlayerRecord, unit_handle));
    frame.push_unit_and_radius(unit_h2, r_eax);
    memory.store32(local_probe_r_write, frame.esp_off(0x40u), frame.xmm0_bits());
    const std::uint32_t probe_r = memory.load32(local_probe_r_reload_read, frame.esp_off(0x40u));
    if (!frame.call_sphere_probe(extra, probe_r, probe_filter_global, sphere_probe_target)) {
        frame.finish_false(stack_frame_bytes, ret_pop_bytes);
        return Outcome::sphere_probe_clear;
    }

    frame.push_shape_hit_buf();
    memory.store32(local_pt_z_tmp_write, frame.esp_off(0x24u), pos_z);
    const std::uint32_t pz_tmp = memory.load32(local_pt_z_reload_read, frame.esp_off(0x24u));
    const std::uint32_t h_bits2 = memory.load32(dims_height2_read, frame.esp_off(0x14u));
    frame.compute_shape_pt_z_and_push_args(pz_tmp, h_bits2);
    memory.store32(local_pt_x_write, frame.esp_off(0x24u), pos_x);
    memory.store32(local_pt_y_write, frame.esp_off(0x28u), pos_y);
    memory.store32(local_pt_z_write, frame.esp_off(0x2cu), frame.xmm0_bits());
    if (!frame.call_shape_query()) {
        frame.finish_false(stack_frame_bytes, ret_pop_bytes);
        return Outcome::shape_probe_clear;
    }

    const std::uint32_t hit_obj_h = memory.load32(hit_object_handle_read, frame.esp_off(0x34u));
    if (frame.is_invalid(hit_obj_h, invalid_handle)) {
        frame.finish_true(stack_frame_bytes, ret_pop_bytes);
        return Outcome::blocked_no_object;
    }

    const std::uint32_t otbl = memory.load32(object_table_read, object_header_table_global);
    const std::uint32_t ooff = frame.compute_object_offset(hit_obj_h, handle_index_mask);
    const std::uint32_t odata = memory.load32(object_data_read, otbl + offsetof(ObjectHeaderTable, data_ptr));
    const std::uint32_t obj_ptr = memory.load32(object_ptr_read, odata + ooff + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint8_t otype = memory.load8(object_type_read, obj_ptr + offsetof(GameObject, object_type));
    if (!frame.is_blocking_unit_type(otype, blocking_type_mask)) {
        frame.finish_true(stack_frame_bytes, ret_pop_bytes);
        return Outcome::blocked_non_unit_type;
    }

    const std::uint32_t blk_player_h = memory.load32(blocking_player_handle_read, obj_ptr + offsetof(GameObject, player_handle));
    if (frame.is_invalid(blk_player_h, invalid_handle)) {
        frame.finish_true(stack_frame_bytes, ret_pop_bytes);
        return Outcome::blocked_no_player;
    }

    const std::uint32_t ptbl2 = memory.load32(players_table2_read, players_table_global);
    const std::uint32_t pdata2 = memory.load32(players_data2_read, ptbl2 + offsetof(PlayerTable, data_ptr));
    const std::uint32_t blk_poff = frame.compute_player_offset(blk_player_h, handle_index_mask, player_stride);
    const std::uint8_t cur_flags = memory.load8(blocking_flags_read, pdata2 + blk_poff + offsetof(PlayerRecord, flags_byte2));
    const std::uint8_t new_flags = frame.or_flag(cur_flags, blocked_player_flag_bit);
    memory.store8(blocking_flags_write, pdata2 + blk_poff + offsetof(PlayerRecord, flags_byte2), new_flags);
    const std::uint16_t blk_pidx = memory.load16(blocking_player_idx_read, obj_ptr + offsetof(GameObject, player_handle));
    frame.call_blocking_notify(blk_pidx, blk_poff, pdata2, blocking_notify_code, blocking_notify_target);
    frame.finish_true(stack_frame_bytes, ret_pop_bytes);
    return Outcome::blocked_player_marked;
}

} // namespace teleporter_exit_probe
} // namespace halo2::native_teleporter_exit_probe

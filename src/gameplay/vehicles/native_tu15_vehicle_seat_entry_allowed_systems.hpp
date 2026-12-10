#pragma once
// Pure game logic for vehicle seat entry eligibility check, ED500.
// Checks whether a candidate unit can enter a requested vehicle seat by
// iterating current vehicle occupants via 0xD2B00: rejects if the same seat
// is occupied by an unfriendly team (0x1E7810) or if a boarding occupant is
// actively boarding the requested seat (0xE9530 / +0x13C != -1).
#include <cstddef>
#include <cstdint>

namespace halo2::native_vehicle_seat_entry_allowed {

inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t verify_unit_object_target = 0xbcdf0u;
inline constexpr std::uint32_t occupant_iter_next_target = 0xd2b00u;
inline constexpr std::uint32_t teams_friendly_target = 0x1e7810u;
inline constexpr std::uint32_t unit_has_action_target = 0xe9530u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint16_t invalid_seat = 0xffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t stack_frame_bytes = 0x14u;
inline constexpr std::uint32_t unit_type_mask_arg = 3u;
inline constexpr std::uint32_t seat_def_stride = 0xb0u;
inline constexpr std::uint32_t boarding_seat_flag_bit = 11u;
inline constexpr std::uint32_t boarding_action_kind = 0x1fu;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct ObjectHeaderTable {
    std::uint8_t reserved_00[0x44];
    std::uint32_t entries_ptr;
};
static_assert(offsetof(ObjectHeaderTable, entries_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint8_t reserved_00[0x8];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct ObjectRecord {
    std::uint32_t tag_datum;
    std::uint8_t reserved_04[0xc];
    std::uint32_t first_child_handle;
    std::uint8_t reserved_14[0x118];
    std::uint32_t player_or_team_ref;
    std::uint8_t reserved_130[0x8];
    std::uint16_t team_index;
    std::uint16_t reserved_13a;
    std::uint32_t boarding_block_handle;
};
static_assert(offsetof(ObjectRecord, tag_datum) == 0x0u);
static_assert(offsetof(ObjectRecord, first_child_handle) == 0x10u);
static_assert(offsetof(ObjectRecord, player_or_team_ref) == 0x12cu);
static_assert(offsetof(ObjectRecord, team_index) == 0x138u);
static_assert(offsetof(ObjectRecord, boarding_block_handle) == 0x13cu);

struct VehicleTagHeader {
    std::uint8_t reserved_00[0x1cc];
    std::uint32_t seats_ptr;
};
static_assert(offsetof(VehicleTagHeader, seats_ptr) == 0x1ccu);

struct SeatDefinition {
    std::uint32_t flags;
    std::uint8_t reserved_04[0x3a];
    std::uint16_t boarding_target_seat;
};
static_assert(offsetof(SeatDefinition, flags) == 0x0u);
static_assert(offsetof(SeatDefinition, boarding_target_seat) == 0x3eu);

namespace vehicle_seat_entry_allowed {

enum class Access : unsigned {
    obj_table_ptr_read,
    obj_table_data_read,
    cand_header_ptr_read,
    cand_ref_read,
    veh_header_ptr_read,
    veh_tag_datum_read,
    tag_table_ptr_read,
    veh_tag_data_read,
    local_cand_team_init_write,
    cand_team_read,
    local_cand_team_low16_write,
    veh_first_child_read,
    iter_parent_write,
    iter_child_write,
    iter_seat_write,
    iter_next_write,
    iter_cur_seat_read,
    arg_req_seat_cmp_read,
    iter_cur_child_same_read,
    occ_team_read,
    local_cand_team_read,
    veh_seats_ptr_read,
    seat_def_flags_read,
    arg_req_seat_board_read,
    seat_def_target_read,
    child_block_handle_read,
    iter_cur_child_board_read,
};

enum class Outcome : unsigned {
    no_team_allowed,
    cand_null_team,
    cand_resolved_team,
    empty_vehicle_allowed,
    same_seat_occ_null,
    same_seat_occ_resolved,
    same_seat_friendly,
    same_seat_hostile_denied,
    other_seat_invalid,
    other_seat_not_boarding,
    other_seat_other_target,
    boarding_blocked_handle,
    boarding_blocked_action,
    boarding_allowed_continue,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t obj_table = memory.load32(obj_table_ptr_read, object_header_table_global);
    const std::uint32_t obj_headers = memory.load32(
        obj_table_data_read, obj_table + offsetof(ObjectHeaderTable, entries_ptr));
    const std::uint32_t cand_idx_x3 = frame.prologue_and_cand_idx();
    const std::uint32_t cand_ptr = memory.load32(
        cand_header_ptr_read, obj_headers + cand_idx_x3 * 4u + offsetof(ObjectHeaderEntry, object_ptr));
    frame.push_esi();
    const std::uint32_t cand_ref = memory.load32(
        cand_ref_read, cand_ptr + offsetof(ObjectRecord, player_or_team_ref));
    if (frame.set_ebx_neg1_and_check_invalid(cand_ref)) {
        frame.note(Outcome::no_team_allowed);
        frame.finish_allowed_early();
        return;
    }

    const std::uint32_t veh_idx_x3 = frame.compute_veh_idx_x3();
    const std::uint32_t veh_ptr = memory.load32(
        veh_header_ptr_read, obj_headers + veh_idx_x3 * 4u + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t veh_tag = memory.load32(
        veh_tag_datum_read, veh_ptr + offsetof(ObjectRecord, tag_datum));
    const std::uint32_t tag_table = memory.load32(tag_table_ptr_read, tag_instances_global);
    const std::uint32_t tag_off = frame.push_ebp_and_tag_off(veh_tag);
    const std::uint32_t veh_tag_data = memory.load32(
        veh_tag_data_read, tag_table + tag_off + 8u);

    const std::uint32_t cand_obj = frame.call_verify_cand_unit(verify_unit_object_target);
    const bool has_cand_obj = frame.test_nonzero_dword(cand_obj);
    memory.store32(local_cand_team_init_write, frame.esp_off(0xcu), invalid_handle);
    if (has_cand_obj) {
        const std::uint16_t cand_team = memory.load16(
            cand_team_read, cand_obj + offsetof(ObjectRecord, team_index));
        memory.store16(local_cand_team_low16_write, frame.esp_off(0xcu), cand_team);
        frame.note(Outcome::cand_resolved_team);
    } else {
        frame.note(Outcome::cand_null_team);
    }

    const std::uint32_t first_child = memory.load32(
        veh_first_child_read, veh_ptr + offsetof(ObjectRecord, first_child_handle));
    frame.set_iter_esi();
    memory.store32(iter_parent_write, frame.esp_off(0x10u), frame.vehicle_handle());
    memory.store32(iter_child_write, frame.esp_off(0x14u), invalid_handle);
    memory.store16(iter_seat_write, frame.esp_off(0x18u), invalid_seat);
    memory.store32(iter_next_write, frame.esp_off(0x1cu), first_child);

    std::uint32_t child_obj = frame.call_iter_first(occupant_iter_next_target);
    if (!frame.test_nonzero_dword(child_obj)) {
        frame.note(Outcome::empty_vehicle_allowed);
        frame.finish_allowed_loop();
        return;
    }

    for (;;) {
        const std::uint16_t cur_seat = memory.load16(iter_cur_seat_read, frame.esp_off(0x18u));
        const std::uint16_t req_seat = memory.load16(arg_req_seat_cmp_read, frame.esp_off(0x24u));
        if (frame.seat_equals(cur_seat, req_seat)) {
            (void)memory.load32(iter_cur_child_same_read, frame.esp_off(0x14u));
            const std::uint32_t occ_obj = frame.call_verify_occ_unit(verify_unit_object_target);
            if (!frame.test_nonzero_dword_set_esi_neg1(occ_obj)) {
                frame.note(Outcome::same_seat_occ_null);
            } else {
                frame.zero_esi();
                (void)memory.load16(occ_team_read, occ_obj + offsetof(ObjectRecord, team_index));
                frame.note(Outcome::same_seat_occ_resolved);
            }
            (void)memory.load32(local_cand_team_read, frame.esp_off(0xcu));
            const std::uint8_t friendly = frame.call_teams_friendly(teams_friendly_target);
            if (!frame.test_nonzero_byte(friendly)) {
                frame.note(Outcome::same_seat_hostile_denied);
                frame.finish_denied();
                return;
            }
            frame.note(Outcome::same_seat_friendly);
        } else {
            if (frame.seat_equals(cur_seat, invalid_seat)) {
                frame.note(Outcome::other_seat_invalid);
            } else {
                const std::uint32_t seats_ptr = memory.load32(
                    veh_seats_ptr_read, veh_tag_data + offsetof(VehicleTagHeader, seats_ptr));
                const std::uint32_t seat_def = frame.compute_seat_def_ptr(cur_seat, seats_ptr);
                const std::uint32_t seat_flags = memory.load32(
                    seat_def_flags_read, seat_def + offsetof(SeatDefinition, flags));
                if (!frame.is_boarding_seat(seat_flags)) {
                    frame.note(Outcome::other_seat_not_boarding);
                } else {
                    const std::uint16_t req_seat2 = memory.load16(
                        arg_req_seat_board_read, frame.esp_off(0x24u));
                    const std::uint16_t target_seat = memory.load16(
                        seat_def_target_read, seat_def + offsetof(SeatDefinition, boarding_target_seat));
                    if (!frame.seat_equals(target_seat, req_seat2)) {
                        frame.note(Outcome::other_seat_other_target);
                    } else {
                        const std::uint32_t blk = memory.load32(
                            child_block_handle_read, child_obj + offsetof(ObjectRecord, boarding_block_handle));
                        if (!frame.is_invalid_handle(blk)) {
                            frame.note(Outcome::boarding_blocked_handle);
                            frame.finish_denied();
                            return;
                        }
                        (void)memory.load32(iter_cur_child_board_read, frame.esp_off(0x14u));
                        const std::uint8_t has_act = frame.call_unit_has_action(unit_has_action_target);
                        if (frame.test_nonzero_byte(has_act)) {
                            frame.note(Outcome::boarding_blocked_action);
                            frame.finish_denied();
                            return;
                        }
                        frame.note(Outcome::boarding_allowed_continue);
                    }
                }
            }
        }

        frame.set_iter_esi();
        child_obj = frame.call_iter_next(occupant_iter_next_target);
        if (!frame.test_nonzero_dword(child_obj)) break;
    }

    frame.finish_allowed_loop();
}

} // namespace vehicle_seat_entry_allowed
} // namespace halo2::native_vehicle_seat_entry_allowed

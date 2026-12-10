#pragma once
// Native TU1.5 AI group within-player-distance check (2802F0).
// Pure logic: iterates actors in an AI group via 0x27CAA0/0x27CB30 and checks
// whether any active player unit's position (+0x30..+0x38) lies strictly
// within max_distance (XMM3) of an actor's position (+0x238..+0x240).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_group_within_player_distance {

inline constexpr std::uint32_t players_table_global = 0x4f54f4u;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t stack_frame_bytes = 0x30u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t iterator_init_target = 0x27caa0u;
inline constexpr std::uint32_t iterator_next_target = 0x27cb30u;

struct PlayersTable {
    std::uint8_t reserved0[0x24];
    std::uint32_t stride;
    std::uint8_t reserved1[0x10];
    std::uint32_t alloc_count;
    std::uint8_t reserved2[0x8];
    std::uint32_t data;
    std::uint32_t active_bitset;
};
static_assert(offsetof(PlayersTable, stride) == 0x24u);
static_assert(offsetof(PlayersTable, alloc_count) == 0x38u);
static_assert(offsetof(PlayersTable, data) == 0x44u);
static_assert(offsetof(PlayersTable, active_bitset) == 0x48u);

struct PlayerRecord {
    std::uint8_t reserved[0x2c];
    std::uint32_t unit_handle;
};
static_assert(offsetof(PlayerRecord, unit_handle) == 0x2cu);

struct ObjectTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data;
};
static_assert(offsetof(ObjectTable, data) == 0x44u);

struct ObjectHeader {
    std::uint8_t reserved[0x8];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeader, object_ptr) == 0x8u);

struct ObjectPosition {
    std::uint8_t reserved[0x30];
    std::uint32_t x_bits;
    std::uint32_t y_bits;
    std::uint32_t z_bits;
};
static_assert(offsetof(ObjectPosition, x_bits) == 0x30u);
static_assert(offsetof(ObjectPosition, y_bits) == 0x34u);
static_assert(offsetof(ObjectPosition, z_bits) == 0x38u);

struct ActorPosition {
    std::uint8_t reserved[0x238];
    std::uint32_t x_bits;
    std::uint32_t y_bits;
    std::uint32_t z_bits;
};
static_assert(offsetof(ActorPosition, x_bits) == 0x238u);
static_assert(offsetof(ActorPosition, y_bits) == 0x23cu);
static_assert(offsetof(ActorPosition, z_bits) == 0x240u);

namespace ai_group_within_player_distance {

enum class Access : unsigned {
    players_table_read,
    players_count_read,
    players_bitset_ptr_read,
    players_bitset_word_read,
    players_stride_read,
    players_data_read,
    player_unit_handle_read,
    obj_table_ptr_read,
    obj_table_data_read,
    obj_header_ptr_read,
    obj_pos_z_read,
    actor_pos_z_read,
    obj_pos_x_read,
    actor_pos_x_read,
    obj_pos_y_read,
    actor_pos_y_read,
};

enum class Outcome : unsigned {
    no_actors,
    none_within_distance_empty_players,
    none_within_distance_far_or_no_unit,
    within_distance,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.prologue_and_init_iterator(iterator_init_target, iterator_next_target);
    std::uint32_t actor_ptr = frame.eax_reg();
    if (frame.is_null_actor(actor_ptr)) {
        frame.finish_no_actors();
        return Outcome::no_actors;
    }

    frame.push_ebp();
    const std::uint32_t players_tbl = memory.load32(players_table_read, players_table_global);
    frame.push_edi();

    bool checked_any_unit = false;
    while (true) {
        std::uint32_t player_idx = frame.init_player_index();
        while (true) {
            if (!frame.increment_player_index_nonneg(player_idx)) break;
            const std::uint32_t count = memory.load32(players_count_read, players_tbl + offsetof(PlayersTable, alloc_count));
            if (!frame.is_player_in_range(player_idx, count)) break;

            const std::uint32_t bitset = memory.load32(players_bitset_ptr_read, players_tbl + offsetof(PlayersTable, active_bitset));
            bool found_active = false;
            while (true) {
                const std::uint32_t word_off = frame.compute_bitset_word_and_mask(player_idx);
                const std::uint32_t word = memory.load32(players_bitset_word_read, bitset + word_off);
                if (frame.test_bitset_word(word)) {
                    found_active = true;
                    break;
                }
                if (!frame.advance_bitset_index(player_idx, count)) break;
            }
            if (!found_active) break;

            if (frame.is_invalid_handle(player_idx)) break;
            const std::uint32_t stride = memory.load32(players_stride_read, players_tbl + offsetof(PlayersTable, stride));
            const std::uint32_t data = memory.load32(players_data_read, players_tbl + offsetof(PlayersTable, data));
            const std::uint32_t player_ptr = frame.compute_player_ptr(stride, player_idx, data);
            if (frame.was_zero_flag()) break;

            const std::uint32_t unit_handle = memory.load32(player_unit_handle_read, player_ptr + offsetof(PlayerRecord, unit_handle));
            if (frame.is_invalid_handle(unit_handle)) continue;

            checked_any_unit = true;
            const std::uint32_t obj_tbl = memory.load32(obj_table_ptr_read, object_header_table_global);
            const std::uint32_t obj_data = memory.load32(obj_table_data_read, obj_tbl + offsetof(ObjectTable, data));
            const std::uint32_t idx3 = frame.compute_object_index3(unit_handle);
            const std::uint32_t obj_ptr = memory.load32(obj_header_ptr_read, obj_data + idx3 * 4u + offsetof(ObjectHeader, object_ptr));

            const std::uint32_t oz = memory.load32(obj_pos_z_read, obj_ptr + offsetof(ObjectPosition, z_bits));
            frame.load_dz_obj(oz);
            const std::uint32_t az = memory.load32(actor_pos_z_read, actor_ptr + offsetof(ActorPosition, z_bits));
            frame.sub_dz_actor(az);

            const std::uint32_t ox = memory.load32(obj_pos_x_read, obj_ptr + offsetof(ObjectPosition, x_bits));
            frame.load_dx_obj(ox);
            const std::uint32_t ax = memory.load32(actor_pos_x_read, actor_ptr + offsetof(ActorPosition, x_bits));
            frame.sub_dx_actor(ax);

            const std::uint32_t oy = memory.load32(obj_pos_y_read, obj_ptr + offsetof(ObjectPosition, y_bits));
            frame.load_dy_obj(oy);
            const std::uint32_t ay = memory.load32(actor_pos_y_read, actor_ptr + offsetof(ActorPosition, y_bits));
            if (frame.sub_dy_and_check_within(obj_ptr, ay)) {
                frame.finish_found();
                return Outcome::within_distance;
            }
        }

        actor_ptr = frame.call_next_actor(iterator_next_target);
        if (frame.is_null_actor(actor_ptr)) {
            frame.finish_not_found();
            return checked_any_unit ? Outcome::none_within_distance_far_or_no_unit
                                    : Outcome::none_within_distance_empty_players;
        }
    }
}

} // namespace ai_group_within_player_distance
} // namespace halo2::native_ai_group_within_player_distance

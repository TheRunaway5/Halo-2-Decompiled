#pragma once
// Native TU1.5 AI actor active-state setter (1E9460).
// Pure systems logic: checks if the actor's active flag (+0x9) already matches
// the requested state; on activation, verifies eligibility via 1E96A0, wakes a
// linked group (+0x7C -> 0x50EEF8 array, stride 0x50) via 272520 when inactive,
// sets active=1, and increments ai_globals+0x36A; on deactivation, sets active=0,
// stores current tick (+0x10), and decrements ai_globals+0x36A.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_actor_set_active {

inline constexpr std::uint32_t ai_actors_array_ptr = 0x5020c8u;
inline constexpr std::uint32_t ai_groups_array_ptr = 0x50eef8u;
inline constexpr std::uint32_t ai_globals_ptr = 0x5020a8u;
inline constexpr std::uint32_t game_time_globals_ptr = 0x51df54u;
inline constexpr std::uint32_t actor_stride = 0x888u;
inline constexpr std::uint32_t group_stride = 0x50u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct AiGlobals {
    std::byte pad0[0x36a];
    std::uint16_t active_actor_count;
};
static_assert(offsetof(AiGlobals, active_actor_count) == 0x36au);

struct GameTimeGlobals {
    std::byte pad0[0x08];
    std::uint32_t tick_count;
};
static_assert(offsetof(GameTimeGlobals, tick_count) == 0x08u);

struct ActorRecord {
    std::byte pad0[0x09];
    std::uint8_t active;
    std::byte pada[0x06];
    std::uint32_t deactivated_tick;
    std::byte pad14[0x68];
    std::uint32_t group_handle;
    std::byte pad80[0x808];
};
static_assert(offsetof(ActorRecord, active) == 0x09u);
static_assert(offsetof(ActorRecord, deactivated_tick) == 0x10u);
static_assert(offsetof(ActorRecord, group_handle) == 0x7cu);
static_assert(sizeof(ActorRecord) == actor_stride);

struct GroupRecord {
    std::byte pad0[0x1c];
    std::uint8_t active;
    std::byte pad1d[0x33];
};
static_assert(offsetof(GroupRecord, active) == 0x1cu);
static_assert(sizeof(GroupRecord) == group_stride);

enum class Access : unsigned {
    actors_array_load,
    actors_data_load,
    actor_active_load,
    actor_group_handle_load,
    groups_array_load,
    groups_data_load,
    group_active_load,
    ai_globals_inc_load,
    actor_active_set_store,
    active_count_inc_read,
    active_count_inc_write,
    game_time_ptr_load,
    actor_active_clear_store,
    game_time_tick_load,
    ai_globals_dec_load,
    actor_deact_tick_store,
    active_count_dec_read,
    active_count_dec_write,
    count,
};

template<class Memory, class Frame>
void set_actor_active(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t actors_array = memory.load32(actors_array_load, ai_actors_array_ptr);
    frame.save_ebx();
    const std::uint32_t actors_data = memory.load32(actors_data_load, actors_array + offsetof(DataArray, data));
    const std::uint32_t actor_off = frame.save_esi_and_scale_actor();
    const std::uint32_t cur_active = memory.load8(
        actor_active_load, actor_off + actors_data + offsetof(ActorRecord, active));
    const std::uint32_t actor = frame.add_actor_base_and_cmp(actor_off, actors_data, cur_active);
    if (frame.already_matches_requested()) {
        frame.finish_true_common();
        return;
    }

    if (frame.wants_activate()) {
        if (!frame.call_can_activate()) {
            frame.finish_false();
            return;
        }
        const std::uint32_t group_handle = memory.load32(
            actor_group_handle_load, actor + offsetof(ActorRecord, group_handle));
        if (frame.has_linked_group(group_handle)) {
            const std::uint32_t groups_array = memory.load32(groups_array_load, ai_groups_array_ptr);
            const std::uint32_t groups_data = memory.load32(
                groups_data_load, groups_array + offsetof(DataArray, data));
            const std::uint32_t group_off = frame.scale_group_handle(group_handle);
            const std::uint32_t group_active = memory.load8(
                group_active_load, group_off + groups_data + offsetof(GroupRecord, active));
            if (frame.group_needs_wake(group_active)) {
                frame.call_wake_group();
            }
        }
        const std::uint32_t globals = memory.load32(ai_globals_inc_load, ai_globals_ptr);
        memory.store8(actor_active_set_store, actor + offsetof(ActorRecord, active), 1u);
        const std::uint32_t cur_cnt = memory.load16(
            active_count_inc_read, globals + offsetof(AiGlobals, active_actor_count));
        memory.store16(active_count_inc_write, globals + offsetof(AiGlobals, active_actor_count),
            frame.inc_u16(cur_cnt));
        frame.finish_true_activated();
        return;
    }

    const std::uint32_t game_time = memory.load32(game_time_ptr_load, game_time_globals_ptr);
    memory.store8(actor_active_clear_store, actor + offsetof(ActorRecord, active), 0u);
    const std::uint32_t tick = memory.load32(game_time_tick_load, game_time + offsetof(GameTimeGlobals, tick_count));
    const std::uint32_t globals = memory.load32(ai_globals_dec_load, ai_globals_ptr);
    memory.store32(actor_deact_tick_store, actor + offsetof(ActorRecord, deactivated_tick), tick);
    const std::uint32_t cur_cnt = memory.load16(
        active_count_dec_read, globals + offsetof(AiGlobals, active_actor_count));
    memory.store16(active_count_dec_write, globals + offsetof(AiGlobals, active_actor_count),
        frame.dec_u16(cur_cnt));
    frame.finish_true_common();
}

} // namespace halo2::native_ai_actor_set_active

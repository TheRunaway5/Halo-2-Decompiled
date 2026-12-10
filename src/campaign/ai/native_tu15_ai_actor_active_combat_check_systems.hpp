#pragma once
// Native TU1.5 AI actor active-combat check (1EA090).
// Pure systems logic: returns true (1) when the indexed AI actor is active
// (+0x9 != 0), has combat_status > 2 (+0x328), has combat_timer (+0x306)
// within 20 seconds (tick_rate * 20), and behavior query 1AFBD0(0x38) returns
// invalid (0xFFFF).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_actor_active_combat_check {

inline constexpr std::uint32_t ai_actors_array_ptr = 0x5020c8u;
inline constexpr std::uint32_t game_time_globals_ptr = 0x51df54u;
inline constexpr std::uint32_t actor_stride = 0x888u;
inline constexpr std::uint32_t min_combat_status = 2u;
inline constexpr std::uint32_t behavior_query_id = 0x38u;
inline constexpr std::uint32_t invalid_index16 = 0xffffu;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct GameTimeGlobals {
    std::byte pad0[0x02];
    std::int16_t tick_rate;
};
static_assert(offsetof(GameTimeGlobals, tick_rate) == 0x02u);

struct ActorRecord {
    std::byte pad0[0x09];
    std::uint8_t active;
    std::byte pada[0x2fc];
    std::int16_t combat_timer;
    std::byte pad308[0x20];
    std::int16_t combat_status;
    std::byte pad32a[0x55e];
};
static_assert(offsetof(ActorRecord, active) == 0x09u);
static_assert(offsetof(ActorRecord, combat_timer) == 0x306u);
static_assert(offsetof(ActorRecord, combat_status) == 0x328u);
static_assert(sizeof(ActorRecord) == actor_stride);

enum class Access : unsigned {
    actors_array_load,
    actors_data_load,
    actor_active_load,
    actor_combat_status_load,
    game_time_ptr_load,
    game_time_rate_load,
    actor_combat_timer_load,
    count,
};

template<class Memory, class Frame>
void check_actor_active_combat(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t actors_array = memory.load32(actors_array_load, ai_actors_array_ptr);
    const std::uint32_t actor_off = frame.scale_actor_and_save();
    const std::uint32_t actors_data = memory.load32(actors_data_load, actors_array + offsetof(DataArray, data));
    const std::uint32_t active = memory.load8(
        actor_active_load, actor_off + actors_data + offsetof(ActorRecord, active));
    const std::uint32_t actor = frame.add_actor_base_and_test_active(actor_off, actors_data, active);
    if (!frame.is_actor_active()) {
        frame.finish_false();
        return;
    }

    const std::uint32_t status = memory.load16(
        actor_combat_status_load, actor + offsetof(ActorRecord, combat_status));
    if (!frame.combat_status_above_min(status)) {
        frame.finish_false();
        return;
    }

    const std::uint32_t game_time = memory.load32(game_time_ptr_load, game_time_globals_ptr);
    const std::uint32_t tick_rate = frame.sextend_tick_rate(
        memory.load16(game_time_rate_load, game_time + offsetof(GameTimeGlobals, tick_rate)));
    const std::uint32_t timer = frame.sextend_combat_timer(
        memory.load16(actor_combat_timer_load, actor + offsetof(ActorRecord, combat_timer)));
    if (!frame.timer_within_window(timer, tick_rate)) {
        frame.finish_false();
        return;
    }

    if (frame.call_behavior_query_is_invalid()) {
        frame.finish_true();
        return;
    }
    frame.finish_false();
}

} // namespace halo2::native_ai_actor_active_combat_check

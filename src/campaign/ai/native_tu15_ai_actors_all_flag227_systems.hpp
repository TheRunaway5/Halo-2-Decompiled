#pragma once
// Native TU1.5 AI actors all-flag227 check (20B500).
// Pure logic: walks the active actor linked list (either global or per-squad)
// and ANDs each actor's +0x227 state byte into AL, short-circuiting on 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_actors_all_flag227 {

inline constexpr std::uint32_t ai_globals_global = 0x5020a8u;
inline constexpr std::uint32_t squads_table_global = 0x52be7cu;
inline constexpr std::uint32_t actors_table_global = 0x5020c8u;
inline constexpr std::uint32_t stack_frame_bytes = 0xcu;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t squad_stride = 0x98u;
inline constexpr std::uint32_t actor_stride = 0x888u;

struct AiGlobals {
    std::uint8_t reserved0;
    std::uint8_t enabled;
    std::uint8_t reserved1[0x12];
    std::uint32_t first_actor_datum;
};
static_assert(offsetof(AiGlobals, enabled) == 0x1u);
static_assert(offsetof(AiGlobals, first_actor_datum) == 0x14u);

struct DatumTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DatumTable, data) == 0x44u);

struct SquadEntry {
    std::uint8_t reserved[0x68];
    std::uint32_t first_actor_datum;
};
static_assert(offsetof(SquadEntry, first_actor_datum) == 0x68u);

struct ActorEntry {
    std::uint8_t reserved0[0x20];
    std::uint32_t next_actor_datum;
    std::uint8_t reserved1[0x203];
    std::uint8_t state_flag;
};
static_assert(offsetof(ActorEntry, next_actor_datum) == 0x20u);
static_assert(offsetof(ActorEntry, state_flag) == 0x227u);

namespace ai_actors_all_flag227 {

enum class Access : unsigned {
    ai_globals_read,
    ai_enabled_read,
    global_first_actor_read,
    squads_table_read,
    squads_data_read,
    squad_first_actor_read,
    local_head_uninit_read,
    actors_table_read,
    actors_data_read,
    actor_flag_read,
    actor_next_read,
};

enum class Outcome : unsigned {
    ai_disabled,
    global_list_all_set,
    squad_list_all_set,
    short_circuit_zero,
    empty_list,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.prologue();
    const std::uint32_t ai_g = memory.load32(ai_globals_read, ai_globals_global);
    const std::uint8_t enabled = memory.load8(ai_enabled_read, ai_g + offsetof(AiGlobals, enabled));
    const bool ai_on = frame.test_enabled_and_init_result(enabled);

    bool used_global = false;
    std::uint32_t cur_actor = invalid_datum;
    if (!ai_on) {
        cur_actor = memory.load32(local_head_uninit_read, frame.esp_off(0x10u));
    } else {
        const std::uint32_t squad_handle = frame.squad_handle();
        if (frame.is_invalid_datum(squad_handle)) {
            used_global = true;
            cur_actor = memory.load32(global_first_actor_read, ai_g + offsetof(AiGlobals, first_actor_datum));
        } else {
            const std::uint32_t squads_tbl = memory.load32(squads_table_read, squads_table_global);
            const std::uint32_t squads_data = memory.load32(squads_data_read, squads_tbl + offsetof(DatumTable, data));
            const std::uint32_t squad_off = frame.compute_squad_offset(squad_handle);
            cur_actor = memory.load32(squad_first_actor_read, squads_data + squad_off + offsetof(SquadEntry, first_actor_datum));
        }
    }

    const std::uint32_t actors_tbl = memory.load32(actors_table_read, actors_table_global);
    bool visited = false;
    bool zeroed = false;
    while (true) {
        if (!frame.is_enabled_byte(enabled)) break;
        if (frame.is_invalid_datum(cur_actor)) break;
        visited = true;
        const std::uint32_t actor_slot_src = frame.copy_actor_datum(cur_actor);
        const std::uint32_t actors_data = memory.load32(actors_data_read, actors_tbl + offsetof(DatumTable, data));
        const std::uint32_t actor_ptr = frame.resolve_actor_ptr(actor_slot_src, actors_data);
        const std::uint8_t flag_val = memory.load8(actor_flag_read, actor_ptr + offsetof(ActorEntry, state_flag));
        const bool still_nonzero = frame.and_result_flag(flag_val);
        cur_actor = memory.load32(actor_next_read, actor_ptr + offsetof(ActorEntry, next_actor_datum));
        if (!still_nonzero) {
            zeroed = true;
            break;
        }
    }

    frame.finish();
    if (!ai_on) return Outcome::ai_disabled;
    if (!visited) return Outcome::empty_list;
    if (zeroed) return Outcome::short_circuit_zero;
    return used_global ? Outcome::global_list_all_set : Outcome::squad_list_all_set;
}

} // namespace ai_actors_all_flag227
} // namespace halo2::native_ai_actors_all_flag227

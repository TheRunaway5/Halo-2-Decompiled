#pragma once
// Native TU1.5 AI prop activation helper (20BEB0).
// Pure systems logic: checks if the indexed prop's BSP matches the active BSP
// (0x474C24); if not yet active (flags_2 bit 7 clear), iterates its actor list
// via 20CFF0, calls 1E9460(actor, 1) for each actor (detaching via 20C190 and
// 20C220 when activation fails), sets flags_2 |= 0x80 and records the current
// tick at +0x78, and returns bit 7 of flags_2.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_activate {

inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t active_bsp_index_addr = 0x474c24u;
inline constexpr std::uint32_t ai_globals_ptr = 0x5020a8u;
inline constexpr std::uint32_t ai_actors_array_ptr = 0x5020c8u;
inline constexpr std::uint32_t game_time_globals_ptr = 0x51df54u;

inline constexpr std::uint32_t frame_size = 0x0cu;
inline constexpr std::uint32_t prop_stride = 0x98u;
inline constexpr std::uint32_t actor_stride = 0x888u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint8_t flags2_active_bit = 0x80u;
inline constexpr std::uint32_t flags2_active_shift = 7u;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct AiGlobals {
    std::byte pad0[0x01];
    std::uint8_t enabled;
};
static_assert(offsetof(AiGlobals, enabled) == 0x01u);

struct GameTimeGlobals {
    std::byte pad0[0x08];
    std::uint32_t tick_count;
};
static_assert(offsetof(GameTimeGlobals, tick_count) == 0x08u);

struct PropRecord {
    std::byte pad0[0x02];
    std::uint8_t flags_2;
    std::byte pad3[0x75];
    std::uint32_t activated_tick;
    std::byte pad7c[0x02];
    std::uint16_t bsp_index;
    std::byte pad80[0x18];
};
static_assert(offsetof(PropRecord, flags_2) == 0x02u);
static_assert(offsetof(PropRecord, activated_tick) == 0x78u);
static_assert(offsetof(PropRecord, bsp_index) == 0x7eu);
static_assert(sizeof(PropRecord) == prop_stride);

struct ActorRecord {
    std::byte pad0[0x20];
    std::uint32_t next_prop_actor;
    std::byte pad24[0x10];
    std::uint32_t detached_prop_handle;
    std::byte pad38[0x850];
};
static_assert(offsetof(ActorRecord, next_prop_actor) == 0x20u);
static_assert(offsetof(ActorRecord, detached_prop_handle) == 0x34u);
static_assert(sizeof(ActorRecord) == actor_stride);

enum class Access : unsigned {
    props_array_load,
    props_data_load,
    prop_handle_arg_load,
    prop_bsp_load,
    active_bsp_load,
    local_prop_ptr_store,
    prop_flags2_test_load,
    iter_next_actor_init_load,
    local_prop_ptr_reload,
    ai_globals_loop_load,
    ai_enabled_loop_load,
    actors_array_load,
    actors_data_load,
    actor_next_load,
    actor_detached_prop_store,
    game_time_ptr_load,
    game_time_tick_load,
    prop_flags2_or_read,
    prop_flags2_or_write,
    prop_tick_store,
    prop_flags2_return_load,
    count,
};

template<class Memory, class Frame>
void activate_prop(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    const std::uint32_t props_array = memory.load32(props_array_load, ai_props_array_ptr);
    const std::uint32_t props_data = memory.load32(props_data_load, props_array + offsetof(DataArray, data));
    frame.save_ebp();
    const std::uint32_t prop_handle = memory.load32(prop_handle_arg_load, frame.local(0x14u));
    std::uint32_t prop = frame.scale_prop_and_save_esi(prop_handle, props_data);
    const std::uint32_t prop_bsp = memory.load16(prop_bsp_load, prop + offsetof(PropRecord, bsp_index));
    const std::uint32_t active_bsp = memory.load16(active_bsp_load, active_bsp_index_addr);
    frame.compare_bsp(prop_bsp, active_bsp);
    memory.store32(local_prop_ptr_store, frame.local(0x18u), prop);

    if (frame.bsp_matches()) {
        const std::uint32_t cur_f2 = memory.load8(prop_flags2_test_load, prop + offsetof(PropRecord, flags_2));
        if (!frame.already_active(cur_f2)) {
            frame.save_loop_regs_and_init_iter(prop_handle);
            std::uint32_t actor_handle = memory.load32(iter_next_actor_init_load, frame.local(0x18u));
            for (;;) {
                const std::uint32_t globals = memory.load32(ai_globals_loop_load, ai_globals_ptr);
                const std::uint32_t enabled = memory.load8(
                    ai_enabled_loop_load, globals + offsetof(AiGlobals, enabled));
                if (!frame.loop_ai_enabled(enabled)) break;
                if (!frame.loop_has_actor(actor_handle)) break;

                const std::uint32_t actors_array = memory.load32(actors_array_load, ai_actors_array_ptr);
                const std::uint32_t actors_data = memory.load32(
                    actors_data_load, actors_array + offsetof(DataArray, data));
                const std::uint32_t actor = frame.compute_actor_ptr(actor_handle, actors_data);
                const std::uint32_t cur_actor = frame.save_cur_actor(actor_handle);
                actor_handle = memory.load32(actor_next_load, actor + offsetof(ActorRecord, next_prop_actor));
                if (!frame.call_activate_actor(cur_actor)) {
                    frame.push_detach_zero();
                    memory.store32(
                        actor_detached_prop_store, actor + offsetof(ActorRecord, detached_prop_handle), prop_handle);
                    frame.call_detach_handlers(cur_actor);
                }
                prop = memory.load32(local_prop_ptr_reload, frame.local(0x20u));
            }
            frame.restore_loop_regs();
        }

        const std::uint32_t game_time = memory.load32(game_time_ptr_load, game_time_globals_ptr);
        const std::uint32_t tick = memory.load32(
            game_time_tick_load, game_time + offsetof(GameTimeGlobals, tick_count));
        const std::uint32_t f2 = memory.load8(prop_flags2_or_read, prop + offsetof(PropRecord, flags_2));
        memory.store8(prop_flags2_or_write, prop + offsetof(PropRecord, flags_2), frame.set_active_bit(f2));
        memory.store32(prop_tick_store, prop + offsetof(PropRecord, activated_tick), tick);
    }

    frame.zero_eax();
    const std::uint32_t final_f2 = memory.load8(prop_flags2_return_load, prop + offsetof(PropRecord, flags_2));
    frame.finish_return(final_f2);
}

} // namespace halo2::native_ai_prop_activate

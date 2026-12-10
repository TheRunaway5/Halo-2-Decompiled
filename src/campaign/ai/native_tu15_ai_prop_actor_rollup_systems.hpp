#pragma once
// Native TU1.5 AI prop actor rollup and centroid update (20B620).
// Pure systems logic: clears prop combat flag bit 4 and resets rollup fields,
// walks the prop's actor linked list to aggregate unit/swarm counts, average
// health, hostility flags (1E7880/1EA090), and max combat status, clears dirty
// bit 0, recomputes the scaled centroid from actor positions, and optionally
// tail-calls 20C710 when squad timeout conditions are met.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_prop_actor_rollup {

inline constexpr std::uint32_t ai_props_array_ptr = 0x52be7cu;
inline constexpr std::uint32_t ai_globals_ptr = 0x5020a8u;
inline constexpr std::uint32_t ai_actors_array_ptr = 0x5020c8u;
inline constexpr std::uint32_t object_headers_ptr = 0x4ecbd0u;
inline constexpr std::uint32_t swarms_array_ptr = 0x510fa8u;
inline constexpr std::uint32_t prop_refs_array_ptr = 0x50eef0u;
inline constexpr std::uint32_t target_props_array_ptr = 0x50eef4u;
inline constexpr std::uint32_t zero_vec3_ptr = 0x474ce8u;
inline constexpr std::uint32_t scenario_ptr = 0x4ecc20u;
inline constexpr std::uint32_t game_time_globals_ptr = 0x51df54u;
inline constexpr std::uint32_t timeout_threshold_addr = 0x46a11cu;

inline constexpr std::uint32_t frame_size = 0x14u;
inline constexpr std::uint32_t prop_stride = 0x98u;
inline constexpr std::uint32_t actor_stride = 0x888u;
inline constexpr std::uint32_t swarm_stride = 0x34u;
inline constexpr std::uint32_t prop_ref_stride = 0x3cu;
inline constexpr std::uint32_t target_prop_stride = 0xc4u;
inline constexpr std::uint32_t squad_stride = 0x7cu;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t invalid_index16 = 0xffffu;
inline constexpr std::uint8_t flags2_clear_combat_mask = 0xefu;
inline constexpr std::uint8_t flags2_set_combat_bit = 0x10u;
inline constexpr std::uint8_t flags2_clear_friendly_mask = 0xdfu;
inline constexpr std::uint8_t flags3_clear_dirty_mask = 0xfeu;
inline constexpr std::uint32_t combat_status_alert_threshold = 7u;
inline constexpr std::uint8_t squad_flag_bit4 = 0x10u;
inline constexpr std::uint8_t squad_flag_bit5 = 0x20u;

struct DataArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DataArray, data) == 0x44u);

struct AiGlobals {
    std::byte pad0[0x01];
    std::uint8_t enabled;
    std::byte pad2[0x12];
    std::uint32_t first_orphan_actor;
};
static_assert(offsetof(AiGlobals, enabled) == 0x01u);
static_assert(offsetof(AiGlobals, first_orphan_actor) == 0x14u);

struct PropRecord {
    std::byte pad0[0x02];
    std::uint8_t flags_2;
    std::uint8_t flags_3;
    std::byte pad4[0x04];
    std::int16_t weight;
    std::int16_t count_a;
    std::int16_t weighted_count;
    std::byte pade[0x02];
    std::uint32_t avg_health;
    std::byte pad14[0x02];
    std::int16_t count_b;
    std::uint32_t centroid_x;
    std::uint32_t centroid_y;
    std::uint32_t centroid_z;
    std::byte pad24[0x02];
    std::int8_t max_alert_level;
    std::byte pad27[0x03];
    std::int16_t squad_index;
    std::byte pad2c[0x30];
    std::uint32_t last_update_time;
    std::byte pad60[0x08];
    std::uint32_t first_actor;
    std::byte pad6c[0x2c];
};
static_assert(offsetof(PropRecord, flags_2) == 0x02u);
static_assert(offsetof(PropRecord, flags_3) == 0x03u);
static_assert(offsetof(PropRecord, weight) == 0x08u);
static_assert(offsetof(PropRecord, count_a) == 0x0au);
static_assert(offsetof(PropRecord, weighted_count) == 0x0cu);
static_assert(offsetof(PropRecord, avg_health) == 0x10u);
static_assert(offsetof(PropRecord, count_b) == 0x16u);
static_assert(offsetof(PropRecord, centroid_x) == 0x18u);
static_assert(offsetof(PropRecord, centroid_y) == 0x1cu);
static_assert(offsetof(PropRecord, centroid_z) == 0x20u);
static_assert(offsetof(PropRecord, max_alert_level) == 0x26u);
static_assert(offsetof(PropRecord, squad_index) == 0x2au);
static_assert(offsetof(PropRecord, last_update_time) == 0x5cu);
static_assert(offsetof(PropRecord, first_actor) == 0x68u);
static_assert(sizeof(PropRecord) == prop_stride);

struct ActorRecord {
    std::byte pad0[0x07];
    std::uint8_t weight_factor;
    std::byte pad8[0x10];
    std::uint32_t unit_handle;
    std::uint32_t swarm_handle;
    std::uint32_t next_prop_actor;
    std::int16_t team;
    std::byte pad26[0x60];
    std::int16_t combat_status;
    std::byte pad88[0x1b0];
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
    std::byte pad244[0xf4];
    std::uint32_t target_prop_ref;
    std::byte pad33c[0x54c];
};
static_assert(offsetof(ActorRecord, weight_factor) == 0x07u);
static_assert(offsetof(ActorRecord, unit_handle) == 0x18u);
static_assert(offsetof(ActorRecord, swarm_handle) == 0x1cu);
static_assert(offsetof(ActorRecord, next_prop_actor) == 0x20u);
static_assert(offsetof(ActorRecord, team) == 0x24u);
static_assert(offsetof(ActorRecord, combat_status) == 0x86u);
static_assert(offsetof(ActorRecord, pos_x) == 0x238u);
static_assert(offsetof(ActorRecord, pos_y) == 0x23cu);
static_assert(offsetof(ActorRecord, pos_z) == 0x240u);
static_assert(offsetof(ActorRecord, target_prop_ref) == 0x338u);
static_assert(sizeof(ActorRecord) == actor_stride);

struct SwarmRecord {
    std::byte pad0[0x14];
    std::int16_t alive_count;
    std::int16_t total_count;
    std::byte pad18[0x1c];
};
static_assert(offsetof(SwarmRecord, alive_count) == 0x14u);
static_assert(offsetof(SwarmRecord, total_count) == 0x16u);
static_assert(sizeof(SwarmRecord) == swarm_stride);

struct PropRefRecord {
    std::byte pad0[0x08];
    std::uint32_t target_prop_handle;
    std::byte padc[0x30];
};
static_assert(offsetof(PropRefRecord, target_prop_handle) == 0x08u);
static_assert(sizeof(PropRefRecord) == prop_ref_stride);

struct TargetPropRecord {
    std::byte pad0[0x20];
    std::int16_t team;
    std::byte pad22[0xa2];
};
static_assert(offsetof(TargetPropRecord, team) == 0x20u);
static_assert(sizeof(TargetPropRecord) == target_prop_stride);

struct ScenarioHeader {
    std::byte pad0[0x244];
    std::uint32_t squads;
};
static_assert(offsetof(ScenarioHeader, squads) == 0x244u);

struct SquadRecord {
    std::byte pad0[0x24];
    std::uint32_t flags;
    std::byte pad28[0x26];
    std::int16_t zone_index;
    std::byte pad50[0x2c];
};
static_assert(offsetof(SquadRecord, flags) == 0x24u);
static_assert(offsetof(SquadRecord, zone_index) == 0x4eu);
static_assert(sizeof(SquadRecord) == squad_stride);

struct GameTimeGlobals {
    std::byte pad0[0x04];
    std::uint32_t tick_length;
    std::uint32_t tick_count;
};
static_assert(offsetof(GameTimeGlobals, tick_length) == 0x04u);
static_assert(offsetof(GameTimeGlobals, tick_count) == 0x08u);

enum class Access : unsigned {
    handle_arg_init,
    props_ptr_init,
    props_data_init,
    flags2_clear_read,
    flags2_clear_write,
    prop_count_b_init,
    prop_weighted_init,
    prop_count_a_init,
    prop_alert_init,
    ai_globals_init,
    prop_health_init,
    ai_enabled_init,
    local_prop_off_store,
    local_unfriendly_init,
    orphan_actor_init,
    local_next_actor_orphan,
    props_data_first_actor,
    prop_first_actor_init,
    local_next_actor_prop,
    handle_arg_reload,
    ai_globals_loop1,
    ai_enabled_loop1,
    local_next_actor_read,
    actors_ptr_loop1,
    actors_data_loop1,
    actor_unit_handle_load,
    actor_next_load,
    local_cur_actor_store,
    local_next_actor_store,
    obj_headers_ptr,
    obj_headers_data,
    obj_datum_ptr,
    obj_vitality_load,
    actor_swarm_handle_load,
    swarms_ptr,
    swarms_data,
    swarm_alive_load,
    swarm_total_load,
    prop_count_a_read,
    prop_count_a_write,
    actor_weight_factor_load,
    prop_health_add_load,
    prop_health_add_store,
    prop_weighted_read,
    prop_weighted_write,
    prop_count_b_read,
    prop_count_b_write,
    actor_target_ref_load,
    prop_refs_ptr,
    prop_refs_data,
    prop_ref_target_load,
    target_props_ptr,
    target_props_data,
    target_prop_team_load,
    actor_team_load,
    local_unfriendly_set,
    local_cur_actor_reload,
    prop_alert_read_cmp,
    actor_combat_cmp_alert,
    actor_combat_byte_load,
    prop_alert_write,
    actor_combat_cmp_thresh,
    local_prop_off_restore,
    flags2_set_read,
    flags2_set_write,
    local_unfriendly_read,
    flags2_friendly_read,
    flags2_friendly_write,
    prop_weight_final_load,
    prop_health_final_load,
    prop_health_final_store,
    flags3_dirty_read,
    flags3_dirty_write,
    ai_enabled_pass2_init,
    handle_arg_pass2_cmp,
    orphan_actor_pass2,
    props_ptr_pass2,
    props_data_pass2,
    prop_first_actor_pass2,
    local_next_actor_pass2,
    zero_vec_ptr_load,
    zero_vec_x_load,
    centroid_x_init,
    zero_vec_y_load,
    centroid_y_init,
    zero_vec_z_load,
    centroid_z_init,
    ai_globals_loop2,
    ai_enabled_loop2,
    actors_ptr_loop2,
    actors_data_loop2,
    actor_pos_x_load,
    centroid_x_add_load,
    actor_next_loop2,
    centroid_x_add_store,
    actor_pos_y_load,
    centroid_y_add_load,
    centroid_y_add_store,
    actor_pos_z_load,
    centroid_z_add_load,
    centroid_z_add_store,
    prop_count_a_scale_load,
    centroid_x_scale_load,
    centroid_x_scale_store,
    centroid_y_scale_load,
    centroid_y_scale_store,
    centroid_z_scale_load,
    centroid_z_scale_store,
    prop_squad_index_load,
    scenario_ptr_load,
    scenario_squads_load,
    squad_flags_load,
    squad_zone_index_load,
    prop_last_update_load,
    game_time_ptr_load,
    game_time_tick_load,
    game_time_len_load,
    timeout_thresh_load,
    count,
};

template<class Memory, class Frame>
void rollup_prop_actors(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    const std::uint32_t prop_handle = memory.load32(handle_arg_init, frame.local(0x18u));
    const std::uint32_t props_array = memory.load32(props_ptr_init, ai_props_array_ptr);
    const std::uint32_t prop_off = frame.init_xmm0_save_and_scale_prop(prop_handle);
    const std::uint32_t props_data = memory.load32(props_data_init, props_array + offsetof(DataArray, data));
    const std::uint32_t cur_f2 = memory.load8(flags2_clear_read, props_data + prop_off + offsetof(PropRecord, flags_2));
    memory.store8(flags2_clear_write, props_data + prop_off + offsetof(PropRecord, flags_2),
        frame.clear_flags2_combat(cur_f2));
    const std::uint32_t prop = frame.add_prop_base(props_data, prop_off);
    memory.store16(prop_count_b_init, prop + offsetof(PropRecord, count_b), 0u);
    memory.store16(prop_weighted_init, prop + offsetof(PropRecord, weighted_count), 0u);
    memory.store16(prop_count_a_init, prop + offsetof(PropRecord, count_a), 0u);
    memory.store8(prop_alert_init, prop + offsetof(PropRecord, max_alert_level), 0u);
    const std::uint32_t ai_globals = memory.load32(ai_globals_init, ai_globals_ptr);
    memory.store32(prop_health_init, prop + offsetof(PropRecord, avg_health), frame.xmm0_bits());
    const std::uint32_t enabled_init = memory.load8(ai_enabled_init, ai_globals + offsetof(AiGlobals, enabled));
    frame.test_enabled(enabled_init);
    memory.store32(local_prop_off_store, frame.local(0x10u), prop_off);
    memory.store8(local_unfriendly_init, frame.local(0x0fu), 0u);
    if (frame.is_ai_enabled_init()) {
        if (frame.prop_handle_is_invalid(prop_handle)) {
            const std::uint32_t first = memory.load32(
                orphan_actor_init, ai_globals + offsetof(AiGlobals, first_orphan_actor));
            memory.store32(local_next_actor_orphan, frame.local(0x1cu), first);
        } else {
            const std::uint32_t pdata = memory.load32(props_data_first_actor, props_array + offsetof(DataArray, data));
            const std::uint32_t first = memory.load32(
                prop_first_actor_init, pdata + prop_off + offsetof(PropRecord, first_actor));
            memory.store32(local_next_actor_prop, frame.local(0x1cu), first);
        }
    }

    (void)memory.load32(handle_arg_reload, frame.local(0x24u));
    frame.save_ebp();

    // Pass 1: Walk prop actor list for stats, hostility, and combat status.
    std::uint32_t last_ai_globals = 0u;
    for (;;) {
        last_ai_globals = memory.load32(ai_globals_loop1, ai_globals_ptr);
        const std::uint32_t enabled = memory.load8(ai_enabled_loop1, last_ai_globals + offsetof(AiGlobals, enabled));
        if (!frame.is_ai_enabled_loop1(enabled)) break;
        const std::uint32_t actor_handle = memory.load32(local_next_actor_read, frame.local(0x20u));
        if (!frame.has_next_actor_loop1(actor_handle)) break;

        const std::uint32_t actors_array = memory.load32(actors_ptr_loop1, ai_actors_array_ptr);
        const std::uint32_t actors_data = memory.load32(actors_data_loop1, actors_array + offsetof(DataArray, data));
        const std::uint32_t actor_off = frame.zero_xmm0_and_scale_actor(actor_handle);
        const std::uint32_t unit_handle = memory.load32(
            actor_unit_handle_load, actor_off + actors_data + offsetof(ActorRecord, unit_handle));
        const std::uint32_t actor = frame.add_actor_base_and_cmp_unit(actor_off, actors_data, unit_handle);
        const std::uint32_t next_actor = memory.load32(actor_next_load, actor + offsetof(ActorRecord, next_prop_actor));
        memory.store32(local_cur_actor_store, frame.local(0x1cu), actor_handle);
        memory.store32(local_next_actor_store, frame.local(0x20u), next_actor);

        if (frame.actor_has_unit()) {
            const std::uint32_t headers = memory.load32(obj_headers_ptr, object_headers_ptr);
            const std::uint32_t headers_data = memory.load32(obj_headers_data, headers + offsetof(DataArray, data));
            const std::uint32_t header_off = frame.scale_object_header(unit_handle);
            const std::uint32_t obj_ptr = memory.load32(obj_datum_ptr, headers_data + header_off + 0x08u);
            (void)memory.load32(obj_vitality_load, obj_ptr + 0xecu);
            frame.set_unit_count_one();
        } else {
            const std::uint32_t swarm_handle = memory.load32(
                actor_swarm_handle_load, actor + offsetof(ActorRecord, swarm_handle));
            if (frame.actor_has_swarm(swarm_handle)) {
                const std::uint32_t swarms_arr = memory.load32(swarms_ptr, swarms_array_ptr);
                const std::uint32_t swarms_data_ptr = memory.load32(
                    swarms_data, swarms_arr + offsetof(DataArray, data));
                const std::uint32_t swarm = frame.compute_swarm_ptr(swarm_handle, swarms_data_ptr);
                const std::uint32_t alive = memory.load16(swarm_alive_load, swarm + offsetof(SwarmRecord, alive_count));
                const std::uint32_t total = frame.sextend_swarm_total(
                    memory.load16(swarm_total_load, swarm + offsetof(SwarmRecord, total_count)));
                frame.compute_swarm_health_ratio(alive, total);
            }
        }

        const std::uint32_t cur_a = memory.load16(prop_count_a_read, prop + offsetof(PropRecord, count_a));
        memory.store16(prop_count_a_write, prop + offsetof(PropRecord, count_a), frame.add_actor_count_a(cur_a));
        (void)memory.load8(actor_weight_factor_load, actor + offsetof(ActorRecord, weight_factor));
        const std::uint32_t prev_health = memory.load32(prop_health_add_load, prop + offsetof(PropRecord, avg_health));
        memory.store32(prop_health_add_store, prop + offsetof(PropRecord, avg_health),
            frame.add_health_xmm0(prev_health));
        const std::uint32_t weighted_delta = frame.mul_weight_factor();
        const std::uint32_t cur_w = memory.load16(prop_weighted_read, prop + offsetof(PropRecord, weighted_count));
        memory.store16(prop_weighted_write, prop + offsetof(PropRecord, weighted_count),
            frame.add_u16(cur_w, weighted_delta));

        const std::uint32_t b_delta = frame.call_actor_active_and_mul(actor_handle);
        const std::uint32_t cur_b = memory.load16(prop_count_b_read, prop + offsetof(PropRecord, count_b));
        memory.store16(prop_count_b_write, prop + offsetof(PropRecord, count_b), frame.add_u16(cur_b, b_delta));

        const std::uint32_t target_ref = memory.load32(
            actor_target_ref_load, actor + offsetof(ActorRecord, target_prop_ref));
        if (!frame.has_target_ref(target_ref)) continue;

        const std::uint32_t refs_arr = memory.load32(prop_refs_ptr, prop_refs_array_ptr);
        const std::uint32_t refs_data = memory.load32(prop_refs_data, refs_arr + offsetof(DataArray, data));
        const std::uint32_t ref_ptr = frame.compute_prop_ref_ptr(target_ref, refs_data);
        const std::uint32_t tprop_handle = memory.load32(
            prop_ref_target_load, ref_ptr + offsetof(PropRefRecord, target_prop_handle));
        const std::uint32_t tprops_arr = memory.load32(target_props_ptr, target_props_array_ptr);
        const std::uint32_t tprops_data = memory.load32(target_props_data, tprops_arr + offsetof(DataArray, data));
        const std::uint32_t tprop_off = frame.scale_target_prop(tprop_handle);
        (void)memory.load16(target_prop_team_load, tprop_off + tprops_data + offsetof(TargetPropRecord, team));
        (void)memory.load16(actor_team_load, actor + offsetof(ActorRecord, team));
        if (frame.call_teams_unfriendly()) {
            memory.store8(local_unfriendly_set, frame.local(0x13u), 1u);
        }

        const std::uint32_t cur_actor = memory.load32(local_cur_actor_reload, frame.local(0x1cu));
        frame.call_actor_active_discard(cur_actor);

        const std::uint32_t cur_alert = frame.sextend_prop_alert(
            memory.load8(prop_alert_read_cmp, prop + offsetof(PropRecord, max_alert_level)));
        const std::uint32_t combat_st = memory.load16(
            actor_combat_cmp_alert, actor + offsetof(ActorRecord, combat_status));
        if (frame.combat_status_higher(combat_st, cur_alert)) {
            const std::uint32_t st_byte = memory.load8(
                actor_combat_byte_load, actor + offsetof(ActorRecord, combat_status));
            memory.store8(prop_alert_write, prop + offsetof(PropRecord, max_alert_level), st_byte);
        }

        const std::uint32_t st_chk = memory.load16(
            actor_combat_cmp_thresh, actor + offsetof(ActorRecord, combat_status));
        frame.compare_combat_threshold(st_chk);
        (void)memory.load32(local_prop_off_restore, frame.local(0x14u));
        if (frame.combat_status_at_least_threshold()) {
            const std::uint32_t f2 = memory.load8(flags2_set_read, prop + offsetof(PropRecord, flags_2));
            memory.store8(flags2_set_write, prop + offsetof(PropRecord, flags_2), frame.set_flags2_combat(f2));
        }
    }

    const std::uint32_t unfriendly = memory.load8(local_unfriendly_read, frame.local(0x13u));
    if (frame.pop_ebp_and_check_unfriendly(unfriendly)) {
        const std::uint32_t f2 = memory.load8(flags2_friendly_read, prop + offsetof(PropRecord, flags_2));
        memory.store8(flags2_friendly_write, prop + offsetof(PropRecord, flags_2), frame.clear_flags2_friendly(f2));
    }

    const std::uint32_t prop_weight = memory.load16(prop_weight_final_load, prop + offsetof(PropRecord, weight));
    if (frame.weight_positive(prop_weight)) {
        (void)memory.load32(prop_health_final_load, prop + offsetof(PropRecord, avg_health));
        const std::uint32_t clamped_health = frame.divide_and_clamp_health(prop_weight);
        memory.store32(prop_health_final_store, prop + offsetof(PropRecord, avg_health), clamped_health);
    }

    const std::uint32_t f3 = memory.load8(flags3_dirty_read, prop + offsetof(PropRecord, flags_3));
    memory.store8(flags3_dirty_write, prop + offsetof(PropRecord, flags_3), frame.clear_flags3_dirty(f3));

    // Pass 2: Sum actor positions into Prop::centroid and scale by count_a.
    const std::uint32_t enabled_p2 = memory.load8(
        ai_enabled_pass2_init, last_ai_globals + offsetof(AiGlobals, enabled));
    std::uint32_t p2_actor = 0u;
    if (frame.is_ai_enabled_pass2_init(enabled_p2)) {
        const std::uint32_t h_arg = memory.load32(handle_arg_pass2_cmp, frame.local(0x24u));
        if (frame.prop_handle_is_invalid_p2(h_arg)) {
            p2_actor = memory.load32(orphan_actor_pass2, last_ai_globals + offsetof(AiGlobals, first_orphan_actor));
        } else {
            const std::uint32_t p_arr = memory.load32(props_ptr_pass2, ai_props_array_ptr);
            const std::uint32_t p_data = memory.load32(props_data_pass2, p_arr + offsetof(DataArray, data));
            p2_actor = memory.load32(
                prop_first_actor_pass2, p_data + frame.prop_off_esi() + offsetof(PropRecord, first_actor));
        }
    } else {
        p2_actor = memory.load32(local_next_actor_pass2, frame.local(0x1cu));
    }

    const std::uint32_t zero_vec = memory.load32(zero_vec_ptr_load, zero_vec3_ptr);
    const std::uint32_t zx = memory.load32(zero_vec_x_load, zero_vec + 0x00u);
    const std::uint32_t centroid = frame.init_centroid_ptrs(prop + offsetof(PropRecord, centroid_x));
    memory.store32(centroid_x_init, centroid + 0x00u, zx);
    const std::uint32_t zy = memory.load32(zero_vec_y_load, zero_vec + 0x04u);
    memory.store32(centroid_y_init, centroid + 0x04u, zy);
    const std::uint32_t zz = memory.load32(zero_vec_z_load, zero_vec + 0x08u);
    memory.store32(centroid_z_init, centroid + 0x08u, zz);

    for (;;) {
        const std::uint32_t ag = memory.load32(ai_globals_loop2, ai_globals_ptr);
        const std::uint32_t en = memory.load8(ai_enabled_loop2, ag + offsetof(AiGlobals, enabled));
        if (!frame.is_ai_enabled_loop2(en)) break;
        if (!frame.has_next_actor_loop2(p2_actor)) break;

        frame.copy_p2_actor_to_eax(p2_actor);
        const std::uint32_t a_arr = memory.load32(actors_ptr_loop2, ai_actors_array_ptr);
        const std::uint32_t a_data = memory.load32(actors_data_loop2, a_arr + offsetof(DataArray, data));
        const std::uint32_t a_off = frame.scale_actor_eax(p2_actor);
        (void)memory.load32(actor_pos_x_load, a_off + a_data + offsetof(ActorRecord, pos_x));
        const std::uint32_t sx = frame.add_centroid_xmm0(memory.load32(centroid_x_add_load, centroid + 0x00u));
        p2_actor = memory.load32(actor_next_loop2, a_off + a_data + offsetof(ActorRecord, next_prop_actor));
        const std::uint32_t a_ptr = frame.add_actor_base_eax(a_off, a_data);
        memory.store32(centroid_x_add_store, centroid + 0x00u, sx);

        (void)memory.load32(actor_pos_y_load, a_ptr + offsetof(ActorRecord, pos_y));
        const std::uint32_t sy = frame.add_centroid_xmm0(memory.load32(centroid_y_add_load, centroid + 0x04u));
        memory.store32(centroid_y_add_store, centroid + 0x04u, sy);

        (void)memory.load32(actor_pos_z_load, a_ptr + offsetof(ActorRecord, pos_z));
        const std::uint32_t sz = frame.add_centroid_xmm0(memory.load32(centroid_z_add_load, centroid + 0x08u));
        memory.store32(centroid_z_add_store, centroid + 0x08u, sz);
    }

    const std::uint32_t count_a_sext = frame.sextend_count_a(
        memory.load16(prop_count_a_scale_load, prop + offsetof(PropRecord, count_a)));
    (void)memory.load32(centroid_x_scale_load, centroid + 0x00u);
    memory.store32(centroid_x_scale_store, centroid + 0x00u, frame.scale_centroid_first(count_a_sext));
    (void)memory.load32(centroid_y_scale_load, centroid + 0x04u);
    memory.store32(centroid_y_scale_store, centroid + 0x04u, frame.scale_centroid_next());
    (void)memory.load32(centroid_z_scale_load, centroid + 0x08u);
    memory.store32(centroid_z_scale_store, centroid + 0x08u, frame.scale_centroid_next());

    const std::uint32_t squad_idx = memory.load16(prop_squad_index_load, prop + offsetof(PropRecord, squad_index));
    if (!frame.has_squad(squad_idx)) {
        frame.finish_return();
        return;
    }

    const std::uint32_t scen = memory.load32(scenario_ptr_load, scenario_ptr);
    const std::uint32_t squads = memory.load32(scenario_squads_load, scen + offsetof(ScenarioHeader, squads));
    const std::uint32_t sq_off = frame.scale_squad(squad_idx);
    const std::uint32_t sq_flags = memory.load32(squad_flags_load, sq_off + squads + offsetof(SquadRecord, flags));
    const std::uint32_t squad = frame.add_squad_base(sq_off, squads);
    if (!frame.squad_bit4_set(sq_flags)) {
        if (!frame.squad_bit5_set(sq_flags)) {
            frame.finish_return();
            return;
        }
        const std::uint32_t zone_idx = memory.load16(squad_zone_index_load, squad + offsetof(SquadRecord, zone_index));
        if (!frame.squad_has_zone(zone_idx)) {
            frame.finish_return();
            return;
        }
    }

    const std::uint32_t last_time = memory.load32(prop_last_update_load, prop + offsetof(PropRecord, last_update_time));
    if (frame.last_time_invalid(last_time)) {
        frame.finish_tail_call();
        return;
    }

    const std::uint32_t gt = memory.load32(game_time_ptr_load, game_time_globals_ptr);
    const std::uint32_t now = memory.load32(game_time_tick_load, gt + offsetof(GameTimeGlobals, tick_count));
    const std::uint32_t tick_len = memory.load32(game_time_len_load, gt + offsetof(GameTimeGlobals, tick_length));
    const std::uint32_t thresh = memory.load32(timeout_thresh_load, timeout_threshold_addr);
    if (frame.elapsed_exceeds_threshold(now, last_time, tick_len, thresh)) {
        frame.finish_tail_call();
        return;
    }

    frame.finish_return();
}

} // namespace halo2::native_ai_prop_actor_rollup

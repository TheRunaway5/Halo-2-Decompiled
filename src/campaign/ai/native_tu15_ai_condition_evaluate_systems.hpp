#pragma once
// Native TU1.5 AI condition evaluator (29AFD0).
// Pure logic: evaluates scripted or 21-case table-dispatched AI squad-group
// conditions (living counts, strength ratios, alert/timer/zone/actor queries,
// player proximity via 2802F0, actor checks via 20B500/20B570), with optional
// result inversion via cond->flags bit 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_condition_evaluate {

inline constexpr std::uint32_t squad_groups_table_global = 0x52be80u;
inline constexpr std::uint32_t game_time_globals_global = 0x51df54u;
inline constexpr std::uint32_t scenario_globals_global = 0x4ecc20u;
inline constexpr std::uint32_t zone_query_context_global = 0x50ef04u;
inline constexpr std::uint32_t ai_globals_global = 0x5020a8u;
inline constexpr std::uint32_t guard_index_table_base = 0x29b30cu;
inline constexpr std::uint32_t guard_jump_table_base = 0x29b304u;
inline constexpr std::uint32_t case_jump_table_base = 0x29b320u;
inline constexpr std::uint32_t stack_frame_bytes = 0x14u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint16_t invalid_index16 = 0xffffu;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t group_stride = 0x38u;
inline constexpr std::uint32_t guard_table_max = 0x12u;
inline constexpr std::uint32_t case_table_max = 0x14u;
inline constexpr std::uint32_t group_handle_tag_bit = 0x40000000u;
inline constexpr std::uint8_t squad_flag_bit3 = 0x8u;
inline constexpr std::uint8_t invert_flag_bit = 0x1u;
inline constexpr std::uint32_t ret_pop_bytes = 12u;

inline constexpr std::uint32_t script_cond_target = 0x29ac70u;
inline constexpr std::uint32_t zone_check_target = 0x211750u;
inline constexpr std::uint32_t order_check_target = 0x29b380u;
inline constexpr std::uint32_t iter_init_target = 0x20d070u;
inline constexpr std::uint32_t iter_next_target = 0x20d0d0u;
inline constexpr std::uint32_t seconds_to_ticks_target = 0x1494f0u;
inline constexpr std::uint32_t global_cond_target = 0x22cb90u;

struct DatumTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data;
};
static_assert(offsetof(DatumTable, data) == 0x44u);

struct AiCondition {
    std::uint16_t kind;
    std::uint16_t script_index;
    std::uint16_t group_index;
    std::uint16_t count_threshold;
    std::uint32_t value_param;
    std::uint16_t order_index;
    std::uint8_t reserved0[0x22];
    std::uint16_t zone_index;
    std::uint8_t reserved1[0x2];
    std::uint8_t flags;
};
static_assert(offsetof(AiCondition, kind) == 0x0u);
static_assert(offsetof(AiCondition, script_index) == 0x2u);
static_assert(offsetof(AiCondition, group_index) == 0x4u);
static_assert(offsetof(AiCondition, count_threshold) == 0x6u);
static_assert(offsetof(AiCondition, value_param) == 0x8u);
static_assert(offsetof(AiCondition, order_index) == 0xcu);
static_assert(offsetof(AiCondition, zone_index) == 0x30u);
static_assert(offsetof(AiCondition, flags) == 0x34u);

struct SquadGroupEntry {
    std::uint8_t reserved0[0x18];
    std::uint32_t state_tick;
    std::uint8_t reserved1[0x7];
    std::uint8_t active;
    std::uint16_t living_count;
    std::uint8_t reserved2[0x2];
    std::uint8_t alert_flag;
    std::uint8_t reserved3[0x3];
    std::uint16_t field_2c;
    std::uint8_t reserved4[0x2];
    std::uint32_t strength_bits;
    std::uint16_t field_34;
};
static_assert(offsetof(SquadGroupEntry, state_tick) == 0x18u);
static_assert(offsetof(SquadGroupEntry, active) == 0x23u);
static_assert(offsetof(SquadGroupEntry, living_count) == 0x24u);
static_assert(offsetof(SquadGroupEntry, alert_flag) == 0x28u);
static_assert(offsetof(SquadGroupEntry, field_2c) == 0x2cu);
static_assert(offsetof(SquadGroupEntry, strength_bits) == 0x30u);
static_assert(offsetof(SquadGroupEntry, field_34) == 0x34u);

struct GameTimeGlobals {
    std::uint8_t reserved[0x8];
    std::uint32_t current_tick;
};
static_assert(offsetof(GameTimeGlobals, current_tick) == 0x8u);

struct ScenarioGlobals {
    std::uint8_t reserved[0x1bc];
    std::uint32_t zones_ptr;
};
static_assert(offsetof(ScenarioGlobals, zones_ptr) == 0x1bcu);

struct ZoneEntry {
    std::uint8_t reserved[0x24];
    std::uint32_t param;
};
static_assert(offsetof(ZoneEntry, param) == 0x24u);

struct AiGlobals {
    std::uint8_t reserved[0x36c];
    std::uint32_t combat_tick;
};
static_assert(offsetof(AiGlobals, combat_tick) == 0x36cu);

namespace ai_condition_evaluate {

enum class Access : unsigned {
    arg_cond_ptr_read,
    cond_script_idx_read,
    arg_out_err_script_read,
    cond_group_idx_read,
    arg_default_group_read,
    groups_table_read,
    groups_data_read,
    cond_kind_read,
    guard_index_read,
    guard_jump_read,
    group_active_read,
    case_jump_read,
    group_living_ge_read,
    cond_count_ge_read,
    group_living_le_read,
    cond_count_le_read,
    group_strength_ge_read,
    cond_strength_ge_read,
    cond_strength_le_read,
    group_strength_le_read,
    group_alert_read,
    cond_ticks_read,
    group_tick_read,
    time_globals_tick_read,
    current_tick_read,
    cond_zone_pos_read,
    scen_globals_pos_read,
    scen_zones_pos_read,
    zone_ctx_pos_write,
    zone_param_pos_read,
    cond_zone_neg_read,
    scen_globals_neg_read,
    scen_zones_neg_read,
    zone_ctx_neg_write,
    zone_param_neg_read,
    cond_order0_read,
    arg_out_err0_read,
    out_err0_write,
    cond_order1_read,
    arg_out_err1_read,
    out_err1_write,
    group_f34_ge_read,
    cond_f34_ge_read,
    group_f34_le_read,
    cond_f34_le_read,
    iter_squad_20b500_read,
    iter_squad_20b570_read,
    iter_squad_flag_read,
    group_f2c_ge_read,
    cond_f2c_ge_read,
    group_f2c_le_read,
    cond_f2c_le_read,
    cond_dist_param_read,
    ai_globals_combat_read,
    ai_combat_tick_check_read,
    cond_combat_sec_read,
    time_globals_combat_read,
    current_tick_combat_read,
    ai_combat_tick_sub_read,
    cond_invert_flags_read,
};

enum class Outcome : unsigned {
    script_condition,
    inactive_group_early_exit,
    case_living_ge,
    case_living_le,
    case_strength_ge,
    case_strength_le,
    case_alert,
    case_ticks_since,
    case_zone_positive,
    case_zone_negative,
    case_order_false,
    case_order_true,
    case_field34_ge,
    case_field34_le,
    case_actors_flag227,
    case_actors_have_target,
    case_squad_flag_bit3,
    case_field2c_ge,
    case_field2c_le,
    case_player_distance,
    case_combat_timer,
    case_global_dispatch,
    case_passthrough_or_oob,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.prologue();
    const std::uint32_t cond = memory.load32(arg_cond_ptr_read, frame.esp_off(0x20u));
    const std::uint16_t script_idx = memory.load16(cond_script_idx_read, cond + offsetof(AiCondition, script_index));
    if (!frame.is_invalid16(script_idx)) {
        (void)memory.load32(arg_out_err_script_read, frame.esp_off(0x28u));
        frame.call_script_condition_and_finish(script_cond_target);
        return Outcome::script_condition;
    }

    const std::uint16_t raw_grp = memory.load16(cond_group_idx_read, cond + offsetof(AiCondition, group_index));
    std::uint32_t grp_handle = frame.sext_and_check_group(raw_grp);
    if (frame.was_zero_flag()) {
        grp_handle = memory.load32(arg_default_group_read, frame.esp_off(0x24u));
    }

    const std::uint32_t grp_slot = frame.compute_group_offset_and_push(grp_handle);
    const std::uint32_t groups_tbl = memory.load32(groups_table_read, squad_groups_table_global);
    const std::uint32_t groups_data = memory.load32(groups_data_read, groups_tbl + offsetof(DatumTable, data));
    const std::uint16_t raw_kind = memory.load16(cond_kind_read, cond + offsetof(AiCondition, kind));
    const std::uint32_t kind = frame.sext_kind(raw_kind);
    const std::uint32_t group_ptr = frame.resolve_group_ptr(groups_data);

    if (frame.is_u32_le(kind, guard_table_max)) {
        const std::uint8_t g_idx = memory.load8(guard_index_read, guard_index_table_base + kind);
        const std::uint32_t g_target = memory.load32(guard_jump_read, guard_jump_table_base + std::uint32_t(g_idx) * 4u);
        const std::uint32_t g_branch = frame.canonical_branch_target(g_target);
        if (g_branch == 0x29b035u) {
            if (frame.is_null_dword(group_ptr)) {
                frame.finish_after_push();
                return Outcome::inactive_group_early_exit;
            }
            const std::uint8_t act = memory.load8(group_active_read, group_ptr + offsetof(SquadGroupEntry, active));
            if (frame.is_zero_byte_cmp(act)) {
                frame.finish_after_push();
                return Outcome::inactive_group_early_exit;
            }
        } else if (g_branch != 0x29b047u) {
            frame.throw_bad_branch();
        }
    }

    Outcome outcome = Outcome::case_passthrough_or_oob;
    if (!frame.is_u32_le(kind, case_table_max)) {
        frame.clear_result_bl();
    } else {
        const std::uint32_t raw_target = memory.load32(case_jump_read, case_jump_table_base + kind * 4u);
        const std::uint32_t target = frame.canonical_branch_target(raw_target);
        switch (target) {
        case 0x29b057u: {
            const std::uint16_t v = memory.load16(group_living_ge_read, group_ptr + offsetof(SquadGroupEntry, living_count));
            const std::uint16_t t = memory.load16(cond_count_ge_read, cond + offsetof(AiCondition, count_threshold));
            frame.cmp16_set_ge(v, t);
            outcome = Outcome::case_living_ge;
            break;
        }
        case 0x29b067u: {
            const std::uint16_t v = memory.load16(group_living_le_read, group_ptr + offsetof(SquadGroupEntry, living_count));
            const std::uint16_t t = memory.load16(cond_count_le_read, cond + offsetof(AiCondition, count_threshold));
            frame.cmp16_set_le(v, t);
            outcome = Outcome::case_living_le;
            break;
        }
        case 0x29b077u: {
            const std::uint32_t s_bits = memory.load32(group_strength_ge_read, group_ptr + offsetof(SquadGroupEntry, strength_bits));
            frame.load_xmm0(s_bits);
            const std::uint32_t t_bits = memory.load32(cond_strength_ge_read, cond + offsetof(AiCondition, value_param));
            frame.eval_float_ge(t_bits);
            outcome = Outcome::case_strength_ge;
            break;
        }
        case 0x29b08du: {
            const std::uint32_t t_bits = memory.load32(cond_strength_le_read, cond + offsetof(AiCondition, value_param));
            frame.load_xmm0(t_bits);
            const std::uint32_t s_bits = memory.load32(group_strength_le_read, group_ptr + offsetof(SquadGroupEntry, strength_bits));
            frame.eval_float_ge(s_bits);
            outcome = Outcome::case_strength_le;
            break;
        }
        case 0x29b0a3u: {
            (void)memory.load8(group_alert_read, group_ptr + offsetof(SquadGroupEntry, alert_flag));
            outcome = Outcome::case_alert;
            break;
        }
        case 0x29b0abu: {
            const std::uint16_t dt_raw = memory.load16(cond_ticks_read, cond + offsetof(AiCondition, count_threshold));
            const std::uint32_t g_tick = memory.load32(group_tick_read, group_ptr + offsetof(SquadGroupEntry, state_tick));
            const std::uint32_t tg = memory.load32(time_globals_tick_read, game_time_globals_global);
            const std::uint32_t cur = memory.load32(current_tick_read, tg + offsetof(GameTimeGlobals, current_tick));
            frame.eval_ticks_gt(dt_raw, g_tick, cur);
            outcome = Outcome::case_ticks_since;
            break;
        }
        case 0x29b0c7u: {
            const std::uint16_t zone_idx = memory.load16(cond_zone_pos_read, cond + offsetof(AiCondition, zone_index));
            if (frame.is_invalid16_const(zone_idx)) {
                frame.clear_result_bl();
            } else {
                const std::uint32_t z5 = frame.sext_zone_mul5(zone_idx);
                const std::uint32_t scen = memory.load32(scen_globals_pos_read, scenario_globals_global);
                const std::uint32_t zones = memory.load32(scen_zones_pos_read, scen + offsetof(ScenarioGlobals, zones_ptr));
                const std::uint32_t ctx = frame.tag_group_handle_and_zone_ptr(grp_slot, zones, z5);
                memory.store32(zone_ctx_pos_write, zone_query_context_global, ctx);
                const std::uint32_t zp = memory.load32(zone_param_pos_read, frame.eax_reg() + offsetof(ZoneEntry, param));
                frame.call_zone_check(zp, zone_check_target, false);
            }
            outcome = Outcome::case_zone_positive;
            break;
        }
        case 0x29b105u: {
            const std::uint16_t zone_idx = memory.load16(cond_zone_neg_read, cond + offsetof(AiCondition, zone_index));
            if (frame.is_invalid16_const(zone_idx)) {
                frame.clear_result_bl();
            } else {
                const std::uint32_t z5 = frame.sext_zone_mul5(zone_idx);
                const std::uint32_t scen = memory.load32(scen_globals_neg_read, scenario_globals_global);
                const std::uint32_t zones = memory.load32(scen_zones_neg_read, scen + offsetof(ScenarioGlobals, zones_ptr));
                const std::uint32_t ctx = frame.tag_group_handle_and_zone_ptr(grp_slot, zones, z5);
                memory.store32(zone_ctx_neg_write, zone_query_context_global, ctx);
                const std::uint32_t zp = memory.load32(zone_param_neg_read, frame.eax_reg() + offsetof(ZoneEntry, param));
                frame.call_zone_check(zp, zone_check_target, true);
            }
            outcome = Outcome::case_zone_negative;
            break;
        }
        case 0x29b149u: {
            frame.zero_eax();
            const std::uint16_t ord = memory.load16(cond_order0_read, cond + offsetof(AiCondition, order_index));
            if (frame.is_invalid16_const(ord)) {
                const std::uint32_t err_ptr = memory.load32(arg_out_err0_read, frame.esp_off(0x30u));
                memory.store8(out_err0_write, err_ptr, 1u);
            } else {
                frame.call_order_check(false, order_check_target);
            }
            outcome = Outcome::case_order_false;
            break;
        }
        case 0x29b170u: {
            frame.zero_eax();
            const std::uint16_t ord = memory.load16(cond_order1_read, cond + offsetof(AiCondition, order_index));
            if (frame.is_invalid16_const(ord)) {
                const std::uint32_t err_ptr = memory.load32(arg_out_err1_read, frame.esp_off(0x30u));
                memory.store8(out_err1_write, err_ptr, 1u);
            } else {
                frame.call_order_check(true, order_check_target);
            }
            outcome = Outcome::case_order_true;
            break;
        }
        case 0x29b197u: {
            if (!frame.is_null_dword(group_ptr)) {
                const std::uint16_t v = memory.load16(group_f34_ge_read, group_ptr + offsetof(SquadGroupEntry, field_34));
                const std::uint16_t t = memory.load16(cond_f34_ge_read, cond + offsetof(AiCondition, count_threshold));
                frame.cmp16_set_ge(v, t);
            }
            outcome = Outcome::case_field34_ge;
            break;
        }
        case 0x29b1afu: {
            if (!frame.is_null_dword(group_ptr)) {
                const std::uint16_t v = memory.load16(group_f34_le_read, group_ptr + offsetof(SquadGroupEntry, field_34));
                const std::uint16_t t = memory.load16(cond_f34_le_read, cond + offsetof(AiCondition, count_threshold));
                frame.cmp16_set_le(v, t);
            }
            outcome = Outcome::case_field34_le;
            break;
        }
        case 0x29b1c7u: {
            if (!frame.is_invalid32(grp_handle)) {
                frame.init_squad_iterator_true(iter_init_target, 0x29b1d4u, 0x29b1d9u);
                while (true) {
                    const std::uint32_t sq = frame.next_squad_iterator(iter_next_target, 0x29b1e4u, 0x29b1e9u);
                    if (frame.is_null_dword(sq)) break;
                    (void)memory.load32(iter_squad_20b500_read, frame.esp_off(0x18u));
                    if (!frame.call_20b500_and_accumulate()) break;
                }
            }
            outcome = Outcome::case_actors_flag227;
            break;
        }
        case 0x29b203u: {
            if (!frame.is_invalid32(grp_handle)) {
                frame.init_squad_iterator_true(iter_init_target, 0x29b210u, 0x29b215u);
                while (true) {
                    const std::uint32_t sq = frame.next_squad_iterator(iter_next_target, 0x29b21bu, 0x29b220u);
                    if (frame.is_null_dword(sq)) break;
                    (void)memory.load32(iter_squad_20b570_read, frame.esp_off(0x18u));
                    if (!frame.call_20b570_and_accumulate()) break;
                }
            }
            outcome = Outcome::case_actors_have_target;
            break;
        }
        case 0x29b23au: {
            if (!frame.is_invalid32(grp_handle)) {
                std::uint32_t sq = frame.init_and_first_squad_false(iter_init_target, iter_next_target);
                while (!frame.is_null_dword(sq)) {
                    const std::uint8_t sflags = memory.load8(iter_squad_flag_read, sq + 0x2u);
                    if (frame.test_squad_flag_bit3(sflags)) {
                        frame.set_result_bl_one();
                        break;
                    }
                    sq = frame.next_squad_iterator(iter_next_target, 0x29b26eu, 0x29b273u);
                }
            }
            outcome = Outcome::case_squad_flag_bit3;
            break;
        }
        case 0x29b279u: {
            if (!frame.is_null_dword(group_ptr)) {
                const std::uint16_t v = memory.load16(group_f2c_ge_read, group_ptr + offsetof(SquadGroupEntry, field_2c));
                const std::uint16_t t = memory.load16(cond_f2c_ge_read, cond + offsetof(AiCondition, count_threshold));
                frame.cmp16_set_ge(v, t);
            }
            outcome = Outcome::case_field2c_ge;
            break;
        }
        case 0x29b28au: {
            if (!frame.is_null_dword(group_ptr)) {
                const std::uint16_t v = memory.load16(group_f2c_le_read, group_ptr + offsetof(SquadGroupEntry, field_2c));
                const std::uint16_t t = memory.load16(cond_f2c_le_read, cond + offsetof(AiCondition, count_threshold));
                frame.cmp16_set_le(v, t);
            }
            outcome = Outcome::case_field2c_le;
            break;
        }
        case 0x29b29bu: {
            if (!frame.is_null_dword(group_ptr)) {
                const std::uint32_t dist_bits = memory.load32(cond_dist_param_read, cond + offsetof(AiCondition, value_param));
                frame.call_2802f0_distance(dist_bits, grp_slot);
            }
            outcome = Outcome::case_player_distance;
            break;
        }
        case 0x29b2b3u: {
            const std::uint32_t ai_g = memory.load32(ai_globals_combat_read, ai_globals_global);
            const std::uint32_t c_tick = memory.load32(ai_combat_tick_check_read, ai_g + offsetof(AiGlobals, combat_tick));
            if (frame.is_invalid32(c_tick)) {
                frame.set_result_bl_one();
            } else {
                const std::uint32_t sec = memory.load32(cond_combat_sec_read, cond + offsetof(AiCondition, value_param));
                const std::uint32_t tg = memory.load32(time_globals_combat_read, game_time_globals_global);
                (void)memory.load32(current_tick_combat_read, tg + offsetof(GameTimeGlobals, current_tick));
                frame.call_seconds_to_ticks(sec, seconds_to_ticks_target);
                const std::uint32_t c_tick2 = memory.load32(ai_combat_tick_sub_read, ai_g + offsetof(AiGlobals, combat_tick));
                frame.eval_combat_elapsed(c_tick2);
            }
            outcome = Outcome::case_combat_timer;
            break;
        }
        case 0x29b2e2u: {
            frame.call_global_cond(global_cond_target);
            outcome = Outcome::case_global_dispatch;
            break;
        }
        case 0x29b2edu: {
            outcome = Outcome::case_passthrough_or_oob;
            break;
        }
        default:
            frame.throw_bad_branch();
            break;
        }
    }

    const std::uint8_t flg = memory.load8(cond_invert_flags_read, cond + offsetof(AiCondition, flags));
    frame.apply_optional_invert(flg);
    frame.finish_after_push();
    return outcome;
}

} // namespace ai_condition_evaluate
} // namespace halo2::native_ai_condition_evaluate

#pragma once
// Boundary adapter for AI condition evaluator, 29AFD0
// (native_tu15_ai_condition_evaluate_systems.hpp).
// ABI: [ESP+4] = cond_ptr, [ESP+8] = default_group, [ESP+0xC] = out_error_ptr -> AL = bool (RET 12).
// HALO2_REFERENCE_AI_CONDITION_EVALUATE=1 restores the translated body.
// HALO2_VERIFY_AI_CONDITION_EVALUATE=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_condition_evaluate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_ai_condition_evaluate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_condition_evaluate;
using Access = logic::ai_condition_evaluate::Access;
using Outcome = logic::ai_condition_evaluate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_CONDITION_EVALUATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_CONDITION_EVALUATE"); return v; }
enum Branch : unsigned {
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
    branch_count,
};
static_assert(unsigned(Outcome::case_passthrough_or_oob) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI condition evaluate"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

inline constexpr std::uint32_t sites[]{
    0x29afd5u, // arg_cond_ptr_read
    0x29afdeu, // cond_script_idx_read
    0x29afe4u, // arg_out_err_script_read
    0x29aff5u, // cond_group_idx_read
    0x29b001u, // arg_default_group_read
    0x29b014u, // groups_table_read
    0x29b01au, // groups_data_read
    0x29b01du, // cond_kind_read
    0x29b027u, // guard_index_read
    0x29b02eu, // guard_jump_read
    0x29b03du, // group_active_read
    0x29b050u, // case_jump_read
    0x29b057u, // group_living_ge_read
    0x29b05bu, // cond_count_ge_read
    0x29b067u, // group_living_le_read
    0x29b06bu, // cond_count_le_read
    0x29b077u, // group_strength_ge_read
    0x29b07cu, // cond_strength_ge_read
    0x29b08du, // cond_strength_le_read
    0x29b092u, // group_strength_le_read
    0x29b0a3u, // group_alert_read
    0x29b0abu, // cond_ticks_read
    0x29b0afu, // group_tick_read
    0x29b0b2u, // time_globals_tick_read
    0x29b0b8u, // current_tick_read
    0x29b0c7u, // cond_zone_pos_read
    0x29b0dbu, // scen_globals_pos_read
    0x29b0e0u, // scen_zones_pos_read
    0x29b0efu, // zone_ctx_pos_write
    0x29b0f5u, // zone_param_pos_read
    0x29b105u, // cond_zone_neg_read
    0x29b119u, // scen_globals_neg_read
    0x29b11eu, // scen_zones_neg_read
    0x29b12du, // zone_ctx_neg_write
    0x29b133u, // zone_param_neg_read
    0x29b14bu, // cond_order0_read
    0x29b164u, // arg_out_err0_read
    0x29b168u, // out_err0_write
    0x29b172u, // cond_order1_read
    0x29b18bu, // arg_out_err1_read
    0x29b18fu, // out_err1_write
    0x29b19fu, // group_f34_ge_read
    0x29b1a3u, // cond_f34_ge_read
    0x29b1b7u, // group_f34_le_read
    0x29b1bbu, // cond_f34_le_read
    0x29b1f1u, // iter_squad_20b500_read
    0x29b228u, // iter_squad_20b570_read
    0x29b260u, // iter_squad_flag_read
    0x29b27du, // group_f2c_ge_read
    0x29b281u, // cond_f2c_ge_read
    0x29b28eu, // group_f2c_le_read
    0x29b292u, // cond_f2c_le_read
    0x29b29fu, // cond_dist_param_read
    0x29b2b3u, // ai_globals_combat_read
    0x29b2b9u, // ai_combat_tick_check_read
    0x29b2c2u, // cond_combat_sec_read
    0x29b2c5u, // time_globals_combat_read
    0x29b2cbu, // current_tick_combat_read
    0x29b2d4u, // ai_combat_tick_sub_read
    0x29b2edu, // cond_invert_flags_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cond_invert_flags_read) + 1u);

template<class State, class Route, class Fn20b500, class Fn20b570, class Fn2802f0> struct Adapter : Port<State> {
    Route route;
    Fn20b500 fn_20b500;
    Fn20b570 fn_20b570;
    Fn2802f0 fn_2802f0;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, Fn20b500 f0, Fn20b570 f1, Fn2802f0 f2)
        : Port<State>(s, c, t, {}), route(r), fn_20b500(f0), fn_20b570(f1), fn_2802f0(f2) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t eax_reg() const { return this->gp[eax]; }
    bool was_zero_flag() const { return this->flags.zf; }

    void prologue() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x29afd3u, this->gp[ebx]);
        this->push(0x29afd4u, this->gp[edi]);
    }

    bool is_invalid16(std::uint16_t v) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::invalid_datum, 4);
        const std::uint32_t bl = this->gp[ebx] & 0xffu;
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->flags.logic(bl ^ bl, 1) & 0xffu);
        this->flags.minus(v, this->gp[ecx] & 0xffffu, 2);
        return this->flags.zf;
    }

    void call_script_condition_and_finish(std::uint32_t target) {
        this->call_routed(route, 0x29afe8u, 0x29afedu, target);
        this->gp[edi] = this->pop(0x29afedu);
        this->gp[ebx] = this->pop(0x29afeeu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x29aff2u, logic::ret_pop_bytes);
        this->publish(0x29aff2u);
    }

    std::uint32_t sext_and_check_group(std::uint16_t raw_grp) {
        this->flags.minus(raw_grp, this->gp[ecx] & 0xffffu, 2);
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw_grp)));
        return this->gp[eax];
    }

    std::uint32_t compute_group_offset_and_push(std::uint32_t grp_handle) {
        const std::uint32_t slot = this->flags.logic(grp_handle & logic::datum_index_mask, 4);
        this->gp[ecx] = slot;
        this->gp[edx] = this->flags.product(slot, logic::group_stride);
        this->push(0x29b012u, this->gp[ebp]);
        this->push(0x29b013u, this->gp[esi]);
        return slot;
    }

    std::uint32_t sext_kind(std::uint16_t raw_kind) const {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw_kind)));
    }

    std::uint32_t resolve_group_ptr(std::uint32_t groups_data) {
        this->gp[edx] = this->flags.plus(this->gp[edx], groups_data, 4);
        return this->gp[edx];
    }

    bool is_u32_le(std::uint32_t value, std::uint32_t bound) {
        this->flags.minus(value, bound, 4);
        return this->flags.cf || this->flags.zf;
    }

    std::uint32_t canonical_branch_target(std::uint32_t target) const { return target; }

    [[noreturn]] void throw_bad_branch() const {
        throw std::runtime_error("Required original solver dispatch target unavailable");
    }

    bool is_null_dword(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }

    bool is_zero_byte_cmp(std::uint8_t v) {
        this->flags.minus(v, 0u, 1);
        return this->flags.zf;
    }

    bool is_invalid16_const(std::uint16_t v) {
        this->flags.minus(v, logic::invalid_index16, 2);
        return this->flags.zf;
    }

    bool is_invalid32(std::uint32_t v) {
        this->flags.minus(v, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    void clear_result_bl() {
        const std::uint32_t bl = this->gp[ebx] & 0xffu;
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->flags.logic(bl ^ bl, 1) & 0xffu);
    }

    void set_result_bl_one() {
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | 1u;
    }

    void cmp16_set_ge(std::uint16_t a, std::uint16_t b) {
        this->flags.minus(a, b, 2);
        const std::uint32_t res = (this->flags.sf == this->flags.of) ? 1u : 0u;
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | res;
    }

    void cmp16_set_le(std::uint16_t a, std::uint16_t b) {
        this->flags.minus(a, b, 2);
        const std::uint32_t res = (this->flags.zf || (this->flags.sf != this->flags.of)) ? 1u : 0u;
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | res;
    }

    void load_xmm0(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }

    void eval_float_ge(std::uint32_t rhs_bits) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(rhs_bits), false);
        if (this->flags.cf) clear_result_bl();
        else set_result_bl_one();
    }

    void eval_ticks_gt(std::uint16_t dt_raw, std::uint32_t g_tick, std::uint32_t cur) {
        const std::uint32_t dt = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(dt_raw)));
        const std::uint32_t sum = this->flags.plus(dt, g_tick, 4);
        this->gp[eax] = sum;
        this->flags.minus(cur, sum, 4);
        const std::uint32_t res = (!this->flags.zf && (this->flags.sf == this->flags.of)) ? 1u : 0u;
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | res;
    }

    std::uint32_t sext_zone_mul5(std::uint16_t z) {
        const std::uint32_t s32 = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(z)));
        this->gp[eax] = s32;
        const std::uint32_t z5 = s32 + s32 * 4u;
        this->gp[edx] = z5;
        return z5;
    }

    std::uint32_t tag_group_handle_and_zone_ptr(std::uint32_t grp_slot, std::uint32_t zones, std::uint32_t z5) {
        this->gp[ecx] = this->flags.logic(grp_slot | logic::group_handle_tag_bit, 4);
        this->gp[eax] = zones + z5 * 8u;
        return this->gp[ecx];
    }

    void call_zone_check(std::uint32_t zp, std::uint32_t target, bool negate) {
        this->push(negate ? 0x29b136u : 0x29b0f8u, zp);
        this->call_routed(route, negate ? 0x29b137u : 0x29b0f9u, negate ? 0x29b13cu : 0x29b0feu, target);
        if (!negate) {
            this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->gp[eax] & 0xffu);
        } else {
            this->gp[ebx] = this->gp[eax];
            std::uint32_t bl = this->gp[ebx] & 0xffu;
            bl = this->flags.minus(0u, bl, 1);
            bl = this->flags.borrow(bl, bl, 1);
            bl = this->flags.increment(bl, 1, false);
            this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (bl & 0xffu);
        }
    }

    void zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    void call_order_check(bool mode_flag, std::uint32_t target) {
        this->push(mode_flag ? 0x29b17cu : 0x29b155u, mode_flag ? 1u : 0u);
        this->push(mode_flag ? 0x29b17eu : 0x29b157u, this->gp[eax]);
        this->call_routed(route, mode_flag ? 0x29b17fu : 0x29b158u, mode_flag ? 0x29b184u : 0x29b15du, target);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->gp[eax] & 0xffu);
    }

    void init_squad_iterator_true(std::uint32_t init_target, std::uint32_t call_site, std::uint32_t ret_site) {
        this->gp[ecx] = this->gp[esp] + 0x10u;
        this->call_routed(route, call_site, ret_site, init_target);
        set_result_bl_one();
    }

    std::uint32_t next_squad_iterator(std::uint32_t next_target, std::uint32_t call_site, std::uint32_t ret_site) {
        this->gp[ecx] = this->gp[esp] + 0x10u;
        this->call_routed(route, call_site, ret_site, next_target);
        return this->gp[eax];
    }

    bool call_20b500_and_accumulate() {
        this->call(0x29b1f5u, 0x29b1fau, 0x20b500u, fn_20b500);
        const std::uint32_t bl = this->flags.logic((this->gp[ebx] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (bl & 0xffu);
        return !this->flags.zf;
    }

    bool call_20b570_and_accumulate() {
        this->call(0x29b22cu, 0x29b231u, 0x20b570u, fn_20b570);
        const std::uint32_t bl = this->flags.logic((this->gp[ebx] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (bl & 0xffu);
        return !this->flags.zf;
    }

    std::uint32_t init_and_first_squad_false(std::uint32_t init_target, std::uint32_t next_target) {
        this->gp[ecx] = this->gp[esp] + 0x10u;
        this->call_routed(route, 0x29b247u, 0x29b24cu, init_target);
        clear_result_bl();
        this->call_routed(route, 0x29b24eu, 0x29b253u, next_target);
        return this->gp[eax];
    }

    bool test_squad_flag_bit3(std::uint8_t sflags) {
        this->flags.logic(sflags & logic::squad_flag_bit3, 1);
        return !this->flags.zf;
    }

    void call_2802f0_distance(std::uint32_t dist_bits, std::uint32_t grp_slot) {
        this->s.xmm[3] = scalar(dist_bits);
        this->gp[ecx] = this->flags.logic(grp_slot | logic::group_handle_tag_bit, 4);
        this->call(0x29b2aau, 0x29b2afu, 0x2802f0u, fn_2802f0);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->gp[eax] & 0xffu);
    }

    void call_seconds_to_ticks(std::uint32_t sec, std::uint32_t target) {
        this->push(0x29b2ceu, sec);
        this->call_routed(route, 0x29b2cfu, 0x29b2d4u, target);
    }

    void eval_combat_elapsed(std::uint32_t c_tick2) {
        this->gp[edx] = this->flags.minus(this->gp[edx], c_tick2, 4);
        this->flags.minus(this->gp[edx], this->gp[eax], 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) clear_result_bl();
        else set_result_bl_one();
    }

    void call_global_cond(std::uint32_t target) {
        this->call_routed(route, 0x29b2e2u, 0x29b2e7u, target);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->gp[eax] & 0xffu);
    }

    void apply_optional_invert(std::uint8_t flg) {
        this->flags.logic(flg & logic::invert_flag_bit, 1);
        if (!this->flags.zf) {
            const std::uint32_t bl = this->gp[ebx] & 0xffu;
            this->flags.logic(bl & bl, 1);
            this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->flags.zf ? 1u : 0u);
        }
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_cond_ptr_read) this->gp[edi] = value;
        else if (a == arg_out_err_script_read || a == arg_default_group_read || a == scen_globals_pos_read
            || a == scen_zones_pos_read || a == scen_globals_neg_read || a == scen_zones_neg_read
            || a == arg_out_err1_read || a == cond_combat_sec_read)
            this->gp[eax] = value;
        else if (a == cond_group_idx_read || a == group_living_ge_read || a == cond_zone_pos_read
            || a == cond_zone_neg_read || a == cond_order0_read || a == cond_order1_read
            || a == group_f2c_ge_read)
            this->gp[eax] = (this->gp[eax] & ~0xffffu) | (value & 0xffffu);
        else if (a == cond_ticks_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == groups_table_read || a == group_tick_read || a == ai_globals_combat_read)
            this->gp[esi] = value;
        else if (a == cond_kind_read)
            this->gp[esi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == groups_data_read || a == guard_index_read) this->gp[ebp] = value;
        else if (a == group_living_le_read || a == group_f34_ge_read || a == group_f2c_le_read)
            this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (value & 0xffffu);
        else if (a == time_globals_tick_read || a == zone_param_pos_read || a == zone_param_neg_read
            || a == iter_squad_20b500_read || a == iter_squad_20b570_read)
            this->gp[ecx] = value;
        else if (a == group_f34_le_read)
            this->gp[edx] = (this->gp[edx] & ~0xffffu) | (value & 0xffffu);
        else if (a == current_tick_read || a == arg_out_err0_read || a == time_globals_combat_read
            || a == current_tick_combat_read)
            this->gp[edx] = value;
        else if (a == group_alert_read)
            this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (value & 0xffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish_after_push() {
        this->gp[esi] = this->pop(0x29b2f8u);
        this->gp[ebp] = this->pop(0x29b2f9u);
        this->gp[edi] = this->pop(0x29b2fau);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x29b2fdu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x29b301u, logic::ret_pop_bytes);
        this->publish(0x29b301u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_condition_evaluate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class Fn20b500, class Fn20b570, class Fn2802f0>
bool bridge(State &s, Reference reference, Route route, Fn20b500 f0, Fn20b570 f1, Fn2802f0 f2) {
    return run_owner(s, 0x29afd0u, 0x29b301u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, Fn20b500, Fn20b570, Fn2802f0>(v, c, t, route, f0, f1, f2);
        });
}
} // namespace halo2::native_ai_condition_evaluate_detail

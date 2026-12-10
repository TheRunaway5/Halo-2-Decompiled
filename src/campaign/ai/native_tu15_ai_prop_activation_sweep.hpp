#pragma once
// Boundary adapter for AI prop and orphan-actor activation sweep, 20A160
// (native_tu15_ai_prop_activation_sweep_systems.hpp).
// No args; RET 0.
// Direct children: 20A5D0 (RET 4), 20D180 (RET 8), 20D2D0, 20BEB0 (RET 4),
// 1E96A0, 1E9560 (RET 4), 218B20, 1E9460.
// Dispatched children: 20BF80, 11E600.
// HALO2_REFERENCE_AI_PROP_ACTIVATION_SWEEP=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_ACTIVATION_SWEEP=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_prop_activation_sweep_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <iterator>
#include <tuple>

namespace halo2::native_ai_prop_activation_sweep_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_ai_prop_activation_sweep;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_PROP_ACTIVATION_SWEEP");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_PROP_ACTIVATION_SWEEP");
    return value;
}

enum Branch : unsigned {
    init_ai_disabled,
    init_ai_enabled,
    p1_ai_disabled_done,
    index_negative_unreachable,
    p1_iter_end,
    p1_bit_skip,
    p1_bit_found,
    found_invalid_unreachable,
    prop_bsp_mismatch,
    prop_flag9_clear_check,
    prop_flag9_tick_invalid_check,
    prop_flag9_tick_valid_skip,
    prop_keep_already_true,
    prop_no_squad_sleep,
    prop_null_squad_sleep,
    prop_squad_flag1_clear_sleep,
    prop_squad_flag1_set_keep,
    keep_zero_after_zero_unreachable,
    sleep_ticks_ge_window,
    sleep_no_squad_deact,
    cluster_iter_empty,
    cluster_keep_already_true,
    cluster_word_count_zero,
    cluster_overlap_hit,
    cluster_overlap_miss,
    cluster_after_citer_keep,
    cluster_after_citer_miss,
    prop_already_active_next,
    prop_call_activate,
    prop_inactive_skip_deact,
    prop_timer_gt_step_dec,
    prop_timer_le_step_deact,
    p2_no_orphans,
    orphan_cannot_activate,
    orphan_visible_refresh,
    orphan_inactive_skip,
    orphan_timeout_expired,
    orphan_no_location,
    orphan_wrong_loc_type,
    orphan_cluster_invalid,
    orphan_cluster_bit_checked,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI prop activation sweep"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20a163u, 0x20a168u, 0x20a170u, 0x20a176u, 0x20a17au, 0x20a17eu, 0x20a183u, 0x20a189u,
    0x20a194u, 0x20a198u, 0x20a19du, 0x20a1a3u, 0x20a1a9u, 0x20a1adu, 0x20a1c0u, 0x20a1c5u,
    0x20a1d2u, 0x20a1d7u, 0x20a1ddu, 0x20a1e4u, 0x20a201u, 0x20a20bu, 0x20a20eu, 0x20a21cu,
    0x20a21fu, 0x20a225u, 0x20a22eu, 0x20a246u, 0x20a24cu, 0x20a25cu, 0x20a261u, 0x20a270u,
    0x20a27au, 0x20a280u, 0x20a286u, 0x20a296u, 0x20a29cu, 0x20a2a6u, 0x20a2b4u, 0x20a2bau,
    0x20a2ceu, 0x20a2d5u, 0x20a2dfu, 0x20a2ebu, 0x20a2f0u, 0x20a2f4u, 0x20a302u, 0x20a325u,
    0x20a334u, 0x20a33au, 0x20a34bu, 0x20a354u, 0x20a359u, 0x20a359u, 0x20a35fu, 0x20a367u,
    0x20a36cu, 0x20a375u, 0x20a37bu, 0x20a380u, 0x20a38au, 0x20a38eu, 0x20a3a5u, 0x20a3a9u,
    0x20a3acu, 0x20a3aeu, 0x20a3beu, 0x20a3d1u, 0x20a3ddu, 0x20a3e3u, 0x20a3ebu, 0x20a3f3u,
    0x20a3f9u, 0x20a3fdu, 0x20a401u, 0x20a406u, 0x20a40au, 0x20a435u, 0x20a43bu, 0x20a441u,
    0x20a447u, 0x20a44au, 0x20a454u, 0x20a45au, 0x20a46du, 0x20a484u, 0x20a496u, 0x20a49au,
    0x20a4a2u, 0x20a4adu, 0x20a4b3u, 0x20a4bbu, 0x20a4c3u, 0x20a4c9u, 0x20a4cdu, 0x20a4d1u,
    0x20a4d5u, 0x20a4d8u, 0x20a4e6u, 0x20a4ecu, 0x20a4fcu, 0x20a50du, 0x20a52au, 0x20a52fu,
    0x20a537u, 0x20a53fu, 0x20a545u, 0x20a54bu, 0x20a554u, 0x20a55au, 0x20a560u, 0x20a569u,
    0x20a577u, 0x20a582u, 0x20a59bu, 0x20a5a2u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class Direct, class Route>
struct Adapter : Port<State> {
    Direct &direct_child;
    Route &route_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &direct_in, Route &route_in)
        : Port<State>(state, cursor, trace, {}), direct_child(direct_in), route_child(route_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        using enum Access;
        switch (access) {
        case init_gt_ptr_load:
        case init_game_globals_load:
        case p1_ai_globals_load:
        case p1_iter_idx_load:
        case p1_squad_flags_load:
        case p1_sleep_gt_ptr_load:
        case local_citer_bsp_load:
        case local_bsp_global_reload:
        case p1_bsp_cluster_cnt_load:
        case p2_gt_tick_load:
        case local_cur_tick_seen_load:
        case local_cur_tick_to_load:
        case p2_up_vec_ptr_load:
        case local_out_cluster_load:
            gp[eax] = value;
            break;
        case init_gt_rate_load:
        case p1_entry_salt_load:
        case local_citer_zone_load:
            gp[ecx] = sextend16(value);
            break;
        case init_ai_globals_load:
        case p1_props_arr_bsp_load:
        case p1_scen_load:
        case p1_citer_scen_load:
        case p1_act_gt_ptr_load:
        case p2_ai_globals_load:
        case p2_actors_arr_load:
        case p2_timeout_gt_ptr_load:
        case local_to_reload:
        case p2_actors_arr_loc_load:
        case local_vis_mask_cluster_load:
            gp[ecx] = value;
            break;
        case init_bsp_global_load:
        case init_props_arr_load:
        case p1_arr_bits_load:
        case p1_arr_cap_load:
        case p1_arr_datum_size_load:
        case p1_props_data_bsp_load:
        case p1_scen_squads_load:
        case local_step_deact_load:
        case p1_citer_bsps_load:
        case p2_gt_ptr_load:
        case p2_actors_data_load:
        case local_vis_mask_orphan_load:
        case p2_actor_seen_to_load:
        case p2_actors_data_loc_load:
            gp[edx] = value;
            break;
        case init_ai_enabled_load:
        case local_keep_flag_after_citer_load:
        case p1_prop_flags2_act_load:
        case p2_actor_active_load:
            set_low_byte(gp[eax], value);
            break;
        case p1_ai_enabled_load:
        case local_keep_flag_or_load:
        case p2_actor_has_loc_load:
            set_low_byte(gp[ecx], value);
            break;
        case p1_iter_arr_load:
            gp[edi] = value;
            break;
        case p1_arr_count_load:
        case local_vis_mask_inner_load:
        case p1_vis_word_load:
            gp[esi] = value;
            break;
        case p1_arr_data_load:
        case local_vis_mask_20a5d0_load:
        case p1_bsp_zones_load:
            gp[ebx] = value;
            break;
        case p1_prop_bsp_load:
        case p1_prop_squad_load:
        case p1_prop_act_timer_load:
        case local_act_i16_load:
            set_low_word(gp[eax], value);
            break;
        case p1_prop_flags23_load:
            set_low_word(gp[ebx], value);
            break;
        case p1_sleep_gt_rate_load:
            gp[eax] = sextend16(value);
            break;
        case p1_sleep_ticks_cmp_load:
        case p1_act_gt_rate_load:
        case p2_timeout_gt_rate_load:
            gp[edx] = sextend16(value);
            break;
        case p1_prop_flags23_deact_load:
            set_low_word(gp[ecx], value);
            break;
        case local_step_sleep_load:
            set_low_word(gp[edx], value);
            break;
        case local_keep_flag_loop_load:
            set_low_byte(gp[ebx], value);
            break;
        case p2_orphan_head_load:
        case p2_actor_next_load:
            gp[ebp] = value;
            break;
        case p2_half_const_load:
            x[0] = _mm_set_ss(fp_math::f(value));
            break;
        case p2_up_x_load:
        case p2_up_y_load:
        case p2_up_z_load:
            x[1] = _mm_set_ss(fp_math::f(value));
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t dl_byte() const { return this->gp[edx] & 0xffu; }
    std::uint32_t sextend_init_rate(std::uint32_t) const { return this->gp[ecx]; }
    std::uint32_t sextend_salt(std::uint32_t) const { return this->gp[ecx]; }
    std::uint32_t sextend_eax(std::uint32_t) const { return this->gp[eax]; }
    std::uint32_t sextend_edx(std::uint32_t) const { return this->gp[edx]; }
    std::uint32_t sextend_ecx(std::uint32_t) const { return this->gp[ecx]; }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
    }

    std::uint32_t cvt_rate_to_f32(std::uint32_t rate) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(rate));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void x87_push_f32(std::uint32_t bits) {
        this->s.fp.push(fp_math::ext(fp_math::f(bits)));
        this->s.fp.status &= ~0x200u;
    }

    std::uint32_t x87_spill_i32_pop() {
        auto &fp = this->s.fp;
        const std::uint32_t bits = physics_contact_runtime_detail::integer_spill(fp.st(0), fp.status);
        fp.pop();
        return bits;
    }

    std::uint32_t add_vis_mask_offset(std::uint32_t gglob) {
        this->gp[eax] = this->flags.plus(gglob, logic::visibility_mask_offset, 4);
        return this->gp[eax];
    }

    void test_init_enabled(std::uint32_t en) {
        this->flags.logic(en & 0xffu, 1);
    }

    bool init_ai_is_enabled() {
        if (this->flags.zf) {
            this->reached(Branch::init_ai_disabled);
            return false;
        }
        this->reached(Branch::init_ai_enabled);
        return true;
    }

    void save_callee_regs() {
        auto &gp = this->gp;
        this->push(0x20a1b5u, gp[ebx]);
        this->push(0x20a1b6u, gp[ebp]);
        this->push(0x20a1b7u, gp[esi]);
        this->push(0x20a1b8u, gp[edi]);
    }

    bool p1_ai_is_enabled(std::uint32_t en) {
        this->gp[ebp] = this->flags.logic(0u, 4);
        this->flags.logic(en & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::p1_ai_disabled_done);
            return false;
        }
        return true;
    }

    std::uint32_t inc_iter_idx(std::uint32_t idx) {
        this->gp[eax] = this->flags.increment(idx, 4, false);
        return this->gp[eax];
    }

    bool iter_index_negative() {
        if (this->flags.sf) {
            this->reached(Branch::index_negative_unreachable);
            return true;
        }
        return false;
    }

    bool iter_index_lt_count(std::uint32_t idx, std::uint32_t cnt) {
        this->flags.minus(idx, cnt, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::p1_iter_end);
            return false;
        }
        return true;
    }

    std::uint32_t iter_bit_word_addr(std::uint32_t bits, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = idx;
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[ebx] = 1u;
        gp[ebx] = this->flags.shift(gp[ebx], gp[ecx] & 0xffu, 4);
        gp[ecx] = idx;
        gp[ecx] = this->flags.right(gp[ecx], 5u, 4, true);
        return bits + gp[ecx] * 4u;
    }

    bool iter_bit_is_set(std::uint32_t word) {
        this->flags.logic(word & this->gp[ebx], 4);
        if (!this->flags.zf) {
            this->reached(Branch::p1_bit_found);
            return true;
        }
        this->reached(Branch::p1_bit_skip);
        return false;
    }

    bool iter_found_invalid(std::uint32_t idx) {
        this->flags.minus(idx, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::found_invalid_unreachable);
            return true;
        }
        return false;
    }

    bool iter_scan_continue(std::uint32_t idx, std::uint32_t cnt) {
        this->flags.minus(idx, cnt, 4);
        if (this->flags.sf != this->flags.of) return true;
        this->reached(Branch::p1_iter_end);
        return false;
    }

    std::uint32_t finalize_iter_not_found() {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(gp[ecx] | logic::invalid_handle, 4);
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        this->flags.logic(gp[ebp], 4);
        gp[edi] = gp[ecx];
        return gp[edi];
    }

    std::uint32_t mul_datum_offset(std::uint32_t dsz, std::uint32_t idx) {
        this->gp[edx] = this->flags.product(dsz, idx);
        return this->gp[edx];
    }

    std::uint32_t add_entry_base_and_shift_salt(std::uint32_t off, std::uint32_t data, std::uint32_t salt) {
        auto &gp = this->gp;
        gp[edx] = this->flags.plus(off, data, 4);
        gp[ecx] = this->flags.shift(salt, 0x10u, 4);
        return gp[edx];
    }

    std::uint32_t finalize_iter_found(std::uint32_t idx, std::uint32_t prop) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(gp[ecx] | idx, 4);
        gp[ebp] = prop;
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        this->flags.logic(gp[ebp], 4);
        gp[edi] = gp[ecx];
        return gp[edi];
    }

    bool has_next_prop(std::uint32_t) const { return !this->flags.zf; }

    std::uint32_t scale_prop_for_bsp(std::uint32_t prop_idx) {
        auto &gp = this->gp;
        gp[eax] = prop_idx;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::prop_stride);
        return gp[eax];
    }

    bool prop_bsp_matches(std::uint32_t pbsp, std::uint32_t absp) {
        this->flags.minus(pbsp & 0xffffu, absp & 0xffffu, 2);
        if (!this->flags.zf) {
            this->reached(Branch::prop_bsp_mismatch);
            return false;
        }
        return true;
    }

    void zero_ebx() { this->gp[ebx] = this->flags.logic(0u, 4); }
    void zero_eax() { this->gp[eax] = this->flags.logic(0u, 4); }

    std::uint32_t extract_flag9(std::uint32_t) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.right(gp[ebx], 9u, 4, false);
        set_low_byte(gp[ebx], this->flags.logic((gp[ebx] & 0xffu) & 1u, 1));
        return gp[ebx] & 0xffu;
    }

    bool flag9_is_clear() {
        if (this->flags.zf) {
            this->reached(Branch::prop_flag9_clear_check);
            return true;
        }
        return false;
    }

    bool activated_tick_is_invalid(std::uint32_t atick) {
        this->flags.minus(atick, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::prop_flag9_tick_invalid_check);
            return true;
        }
        this->reached(Branch::prop_flag9_tick_valid_skip);
        return false;
    }

    void call_prop_actor_check(std::uint32_t prop_idx) {
        this->push(0x20a28au, logic::prop_check_flag_arg);
        this->gp[ecx] = prop_idx;
        this->call(0x20a291u, 0x20a296u, 0x20a5d0u, [&](State &v) { direct_child(v, 0x20a5d0u); });
    }

    std::uint32_t or_keep_flag(std::uint32_t cur_k) {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], this->flags.logic((cur_k & 0xffu) | (gp[eax] & 0xffu), 1));
        return gp[ecx] & 0xffu;
    }

    void copy_keep_to_bl(std::uint32_t keep) {
        set_low_byte(this->gp[ebx], keep);
    }

    void copy_al_to_bl(std::uint32_t keep) {
        set_low_byte(this->gp[ebx], keep);
    }

    bool keep_is_nonzero(std::uint32_t keep) {
        this->flags.logic(keep & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::prop_keep_already_true);
            return true;
        }
        return false;
    }

    bool prop_has_squad(std::uint32_t sq_idx) {
        this->flags.minus(sq_idx & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::prop_no_squad_sleep);
            return false;
        }
        return true;
    }

    std::uint32_t compute_prop_squad_ptr(std::uint32_t sq_idx, std::uint32_t sqs) {
        auto &gp = this->gp;
        gp[eax] = sextend16(sq_idx);
        gp[eax] = this->flags.product(gp[eax], logic::squad_stride);
        gp[eax] = this->flags.plus(gp[eax], sqs, 4);
        return gp[eax];
    }

    bool prop_squad_nonnull() {
        if (this->flags.zf) {
            this->reached(Branch::prop_null_squad_sleep);
            return false;
        }
        return true;
    }

    std::uint32_t extract_squad_flag1(std::uint32_t sq_fl) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(sq_fl, 1u, 4, false);
        set_low_byte(gp[eax], this->flags.logic((gp[eax] & 0xffu) & 1u, 1));
        return gp[eax] & 0xffu;
    }

    bool squad_flag1_is_clear() {
        if (this->flags.zf) {
            this->reached(Branch::prop_squad_flag1_clear_sleep);
            return true;
        }
        this->reached(Branch::prop_squad_flag1_set_keep);
        return false;
    }

    void test_bl(std::uint32_t keep) {
        this->flags.logic(keep & 0xffu, 1);
    }

    bool keep_nonzero_after_zero() {
        if (!this->flags.zf) return true;
        this->reached(Branch::keep_zero_after_zero_unreachable);
        return false;
    }

    std::uint32_t add_sleep_ticks(std::uint32_t cur, std::uint32_t step) {
        return this->flags.plus(cur & 0xffffu, step & 0xffffu, 2);
    }

    bool sleep_ticks_lt_window(std::uint32_t st, std::uint32_t tr) {
        auto &gp = this->gp;
        gp[ecx] = tr + tr * 4u;
        gp[ecx] = this->flags.shift(gp[ecx], 2u, 4);
        this->flags.minus(st, gp[ecx], 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::sleep_ticks_ge_window);
            return false;
        }
        return true;
    }

    bool sleep_prop_has_squad(std::uint32_t sq_idx) {
        this->flags.minus(sq_idx & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::sleep_no_squad_deact);
            return false;
        }
        return true;
    }

    std::uint32_t call_cluster_iter_init_and_next(std::uint32_t prop_idx) {
        auto &gp = this->gp;
        this->push(0x20a309u, 2u);
        this->push(0x20a30bu, 0xfu);
        gp[edx] = prop_idx;
        gp[esi] = gp[esp] + 0x58u;
        this->call(0x20a313u, 0x20a318u, 0x20d180u, [&](State &v) { direct_child(v, 0x20d180u); });
        gp[edx] = gp[esi];
        this->call(0x20a31au, 0x20a31fu, 0x20d2d0u, [&](State &v) { direct_child(v, 0x20d2d0u); });
        return gp[eax];
    }

    bool cluster_iter_valid(std::uint32_t ret) {
        this->flags.minus(ret & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::cluster_iter_empty);
            return false;
        }
        return true;
    }

    bool cluster_keep_is_nonzero() {
        this->flags.logic(this->gp[ebx] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::cluster_keep_already_true);
            return true;
        }
        return false;
    }

    std::uint32_t scale_bsp_entry(std::uint32_t bsp_i) {
        this->gp[eax] = this->flags.product(bsp_i, logic::bsp_entry_stride);
        return this->gp[eax];
    }

    std::uint32_t scale_zone_entry(std::uint32_t z_i) {
        this->gp[ecx] = this->flags.product(z_i, logic::zone_stride);
        return this->gp[ecx];
    }

    std::int32_t init_word_overlap_scan(std::uint32_t cl_cnt, std::uint32_t z_off, std::uint32_t zones) {
        auto &gp = this->gp;
        gp[eax] = this->flags.plus(cl_cnt, 0x1fu, 4);
        gp[eax] = this->flags.right(gp[eax], 5u, 4, true);
        gp[ecx] = this->flags.plus(z_off, zones, 4);
        set_low_byte(gp[edx], this->flags.logic(0u, 1));
        gp[eax] = this->flags.increment(gp[eax], 4, true);
        return static_cast<std::int32_t>(gp[eax]);
    }

    bool word_scan_nonneg() {
        if (this->flags.sf) {
            this->reached(Branch::cluster_word_count_zero);
            return false;
        }
        return true;
    }

    std::uint32_t init_zone_word_ptr(std::int32_t w_idx) {
        this->gp[ecx] = 0x3cu + this->gp[ecx] + std::uint32_t(w_idx) * 4u;
        return this->gp[ecx];
    }

    std::uint32_t and_overlap_words(std::uint32_t vw, std::uint32_t zw) {
        this->gp[esi] = this->flags.logic(vw & zw, 4);
        return this->gp[esi];
    }

    void record_overlap_if_nonzero() {
        if (this->flags.zf) {
            this->reached(Branch::cluster_overlap_miss);
        } else {
            this->reached(Branch::cluster_overlap_hit);
            set_low_byte(this->gp[edx], 1u);
        }
    }

    std::tuple<std::int32_t, std::uint32_t, bool> step_word_overlap_scan() {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(gp[eax], 4, true);
        gp[ecx] = this->flags.minus(gp[ecx], 4u, 4);
        this->flags.logic(gp[eax], 4);
        return {static_cast<std::int32_t>(gp[eax]), gp[ecx], this->flags.sf == this->flags.of};
    }

    std::uint32_t call_cluster_iter_next() {
        this->gp[edx] = this->gp[esp] + 0x50u;
        this->call(0x20a3c6u, 0x20a3cbu, 0x20d2d0u, [&](State &v) { direct_child(v, 0x20d2d0u); });
        return this->gp[eax];
    }

    bool after_citer_keep_nonzero(std::uint32_t k) {
        this->flags.logic(k & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::cluster_after_citer_miss);
            return false;
        }
        this->reached(Branch::cluster_after_citer_keep);
        return true;
    }

    std::uint32_t scale_active_timer(std::uint32_t tr, std::uint32_t scale_bits) {
        auto &x = this->s.xmm;
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(tr));
        x[0] = ordered_mul_ss(x[0], _mm_set_ss(fp_math::f(scale_bits)));
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    bool prop_already_active_bit7(std::uint32_t f2) {
        this->flags.logic(f2 & 0xffu, 1);
        if (this->flags.sf) {
            this->reached(Branch::prop_already_active_next);
            return true;
        }
        return false;
    }

    void call_activate_prop(std::uint32_t prop_idx) {
        this->reached(Branch::prop_call_activate);
        this->push(0x20a415u, prop_idx);
        this->call(0x20a416u, 0x20a41bu, 0x20beb0u, [&](State &v) { direct_child(v, 0x20beb0u); });
    }

    bool prop_active_bit7_set_word(std::uint32_t f23) {
        set_low_word(this->gp[ecx], this->flags.logic((f23 & 0xffffu) & logic::flags_active_bit, 2));
        return !this->flags.zf;
    }

    bool prop_timer_gt_step(std::uint32_t cur_t, std::uint32_t step) {
        this->gp[esi] = sextend16(cur_t);
        this->flags.minus(this->gp[esi], step, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::prop_timer_le_step_deact);
            return false;
        }
        this->reached(Branch::prop_timer_gt_step_dec);
        return true;
    }

    std::uint32_t sub_prop_timer(std::uint32_t cur_t, std::uint32_t step) {
        this->gp[eax] = this->flags.minus(cur_t & 0xffffu, step, 4);
        return this->gp[eax] & 0xffffu;
    }

    bool prop_cx_nonzero_deactivate() {
        this->flags.logic(this->gp[ecx] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::prop_inactive_skip_deact);
            return false;
        }
        return true;
    }

    void call_deactivate_prop(std::uint32_t prop_idx) {
        this->gp[edx] = prop_idx;
        this->call_routed(route_child, 0x20a42bu, 0x20a430u, 0x20bf80u);
    }

    void compare_orphan_valid(std::uint32_t orphan) {
        this->flags.minus(orphan, logic::invalid_handle, 4);
    }

    bool orphan_handle_valid() {
        if (this->flags.zf) {
            this->reached(Branch::p2_no_orphans);
            return false;
        }
        return true;
    }

    std::uint32_t scale_orphan_actor(std::uint32_t orphan) {
        auto &gp = this->gp;
        gp[esi] = orphan;
        gp[esi] = this->flags.logic(gp[esi] & 0xffffu, 4);
        gp[esi] = this->flags.product(gp[esi], logic::actor_stride);
        return gp[esi];
    }

    std::uint32_t save_cur_orphan(std::uint32_t orphan) {
        this->gp[edi] = orphan;
        return orphan;
    }

    std::uint32_t add_orphan_base_and_prep_1e96a0(std::uint32_t off, std::uint32_t data, std::uint32_t cur_actor) {
        auto &gp = this->gp;
        gp[esi] = this->flags.plus(off, data, 4);
        gp[eax] = cur_actor;
        set_low_byte(gp[ebx], this->flags.logic(0u, 1));
        return gp[esi];
    }

    bool call_orphan_can_activate() {
        this->call(0x20a477u, 0x20a47cu, 0x1e96a0u, [&](State &v) { direct_child(v, 0x1e96a0u); });
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::orphan_cannot_activate);
            return false;
        }
        return true;
    }

    bool call_orphan_actor_check(std::uint32_t cur_actor, std::uint32_t vis_mask) {
        auto &gp = this->gp;
        this->push(0x20a488u, vis_mask);
        gp[eax] = cur_actor;
        this->call(0x20a48bu, 0x20a490u, 0x1e9560u, [&](State &v) { direct_child(v, 0x1e9560u); });
        set_low_byte(gp[ebx], gp[eax] & 0xffu);
        this->flags.logic(gp[ebx] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::orphan_visible_refresh);
            return true;
        }
        return false;
    }

    bool orphan_is_currently_active(std::uint32_t act_b) {
        this->flags.logic(act_b & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::orphan_inactive_skip);
            return false;
        }
        return true;
    }

    std::uint32_t scale_orphan_timeout(std::uint32_t tr, std::uint32_t scale_bits) {
        auto &x = this->s.xmm;
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(tr));
        x[0] = ordered_mul_ss(x[0], _mm_set_ss(fp_math::f(scale_bits)));
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    bool orphan_within_timeout(std::uint32_t now_t, std::uint32_t seen_t, std::uint32_t lim_t) {
        auto &gp = this->gp;
        gp[eax] = this->flags.minus(now_t, seen_t, 4);
        this->flags.minus(gp[eax], lim_t, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::orphan_timeout_expired);
            return false;
        }
        return true;
    }

    std::uint32_t scale_orphan_loc_actor(std::uint32_t cur_actor) {
        auto &gp = this->gp;
        gp[eax] = cur_actor;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::actor_stride);
        return gp[eax];
    }

    std::uint32_t add_orphan_loc_base(std::uint32_t off, std::uint32_t data) {
        this->gp[eax] = this->flags.plus(off, data, 4);
        return this->gp[eax];
    }

    bool orphan_has_location(std::uint32_t has_loc) {
        this->flags.logic(has_loc & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::orphan_no_location);
            return false;
        }
        return true;
    }

    bool orphan_location_type_valid(std::uint32_t ltype) {
        this->flags.minus(ltype & 0xffffu, logic::actor_valid_loc_type, 2);
        if (!this->flags.zf) {
            this->reached(Branch::orphan_wrong_loc_type);
            return false;
        }
        return true;
    }

    void call_get_actor_pos(std::uint32_t actor) {
        auto &gp = this->gp;
        gp[esi] = this->flags.plus(actor, logic::actor_loc_pos_offset, 4);
        gp[eax] = gp[esp] + 0x30u;
        this->call(0x20a525u, 0x20a52au, 0x218b20u, [&](State &v) { direct_child(v, 0x218b20u); });
    }

    std::uint32_t offset_pos_component(std::uint32_t pos_bits) {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[1] = ordered_add_ss(x[1], _mm_set_ss(fp_math::f(pos_bits)));
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    void prepare_cluster_query_args() {
        this->gp[edx] = this->gp[esp] + 0x3cu;
        this->gp[esi] = this->gp[esp] + 0x28u;
    }

    void call_cluster_query() {
        this->call_routed(route_child, 0x20a57du, 0x20a582u, 0x11e600u);
    }

    bool orphan_cluster_valid(std::uint32_t cl) {
        this->flags.minus(cl & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::orphan_cluster_invalid);
            return false;
        }
        return true;
    }

    std::uint32_t sextend_cluster_and_mask(std::uint32_t cl) {
        auto &gp = this->gp;
        gp[eax] = sextend16(cl);
        gp[ecx] = gp[eax];
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[edx] = 1u;
        gp[edx] = this->flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
        return gp[eax];
    }

    std::uint32_t cluster_word_addr(std::uint32_t vm_c, std::uint32_t cl_sext) {
        this->gp[eax] = this->flags.right(cl_sext, 5u, 4, true);
        return vm_c + this->gp[eax] * 4u;
    }

    void set_bl_from_cluster_bit(std::uint32_t cword) {
        this->reached(Branch::orphan_cluster_bit_checked);
        this->flags.logic(cword & this->gp[edx], 4);
        set_low_byte(this->gp[ebx], this->flags.zf ? 0u : 1u);
    }

    void call_orphan_set_active(std::uint32_t cur_actor) {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], gp[ebx] & 0xffu);
        gp[eax] = cur_actor;
        this->call(0x20a5acu, 0x20a5b1u, 0x1e9460u, [&](State &v) { direct_child(v, 0x1e9460u); });
    }

    bool orphan_has_more(std::uint32_t orphan) {
        this->flags.minus(orphan, logic::invalid_handle, 4);
        return !this->flags.zf;
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20a5bau);
        gp[esi] = this->pop(0x20a5bbu);
        gp[ebp] = this->pop(0x20a5bcu);
        gp[ebx] = this->pop(0x20a5bdu);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x20a5c1u, 0u);
        this->publish(0x20a5c1u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::sweep_prop_activation(memory, *this);
    }
};

template<class State, class Reference, class Direct, class Route>
bool bridge(State &s, Reference reference, Direct direct_child, Route route_child) {
    return run_owner(s, 0x20a160u, 0x20a5c1u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Direct, Route>{v, cursor, trace, direct_child, route_child};
        });
}

} // namespace halo2::native_ai_prop_activation_sweep_detail

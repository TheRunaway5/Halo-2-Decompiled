#pragma once
// Thin ABI boundary for native TU1.5 vehicle suspension update (F8BD0).
// HALO2_REFERENCE_VEHICLE_SUSPENSION_UPDATE=1 restores the translated body.
// HALO2_VERIFY_VEHICLE_SUSPENSION_UPDATE=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_wake_tree.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_vehicle_suspension_update_systems.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <atomic>
#include <cstdint>
#include <iterator>

namespace halo2::native_vehicle_suspension_update_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_vehicle_suspension_update;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool enabled = flag("HALO2_REFERENCE_VEHICLE_SUSPENSION_UPDATE");
    return enabled;
}
inline bool verify_mode() {
    static const bool enabled = flag("HALO2_VERIFY_VEHICLE_SUSPENSION_UPDATE");
    return enabled;
}

enum Branch : unsigned {
    flag_disabled,
    no_points,
    prev_quant_max,
    prev_quant_scaled,
    marker_count_not_1,
    marker_name_zero,
    no_regions,
    region_not_damaged,
    region_damaged,
    marker_nonzero_flag,
    force_full_sweep,
    tick_mod_neg,
    tick_sweep,
    cached_max,
    cached_scaled,
    fallback_no_havok,
    fallback_havok_inactive,
    fallback_null_body,
    fallback_sphere_miss,
    sweep_clamp_low,
    sweep_clamp_high,
    sweep_in_range,
    fallback_hit,
    fallback_miss,
    new_max_delta,
    smooth_avg,
    quant_changed,
    quant_same,
    impact_clamp_low,
    impact_clamp_high,
    impact_in_range,
    notify_changed,
    exit_set_bit0,
    exit_clear_bit0,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Vehicle suspension update"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xf8bd6u, 0xf8bddu, 0xf8be3u, 0xf8bf0u, 0xf8bf7u, 0xf8bfbu, 0xf8bfdu, 0xf8c0cu,
    0xf8c10u, 0xf8c1bu, 0xf8c20u, 0xf8c24u, 0xf8c2eu, 0xf8c35u, 0xf8c50u, 0xf8c65u,
    0xf8c6du, 0xf8c71u, 0xf8c77u, 0xf8c7du, 0xf8c83u, 0xf8c8au, 0xf8c92u, 0xf8c9au,
    0xf8ca2u, 0xf8caau, 0xf8cb0u, 0xf8cb4u, 0xf8cd0u, 0xf8cd7u, 0xf8ce2u, 0xf8cf3u,
    0xf8cfbu, 0xf8cffu, 0xf8d13u, 0xf8d30u, 0xf8d34u, 0xf8d40u, 0xf8d46u, 0xf8d50u,
    0xf8d55u, 0xf8e82u, 0xf8e85u, 0xf8e89u, 0xf8e8fu, 0xf8e99u, 0xf8e9fu, 0xf8ea5u,
    0xf8eabu, 0xf8d67u, 0xf8d6du, 0xf8d73u, 0xf8d79u, 0xf8d7fu, 0xf8d88u, 0xf8d8fu,
    0xf8d96u, 0xf8d9du, 0xf8da1u, 0xf8da8u, 0xf8daau, 0xf8db0u, 0xf8db4u, 0xf8dbau,
    0xf8dbeu, 0xf8dc1u, 0xf8dcbu, 0xf8dd1u, 0xf8dd5u, 0xf8ddbu, 0xf8de8u, 0xf8deeu,
    0xf8df2u, 0xf8df8u, 0xf8e05u, 0xf8e0bu, 0xf8e17u, 0xf8e29u, 0xf8e2fu, 0xf8e35u,
    0xf8e41u, 0xf8e50u, 0xf8e56u, 0xf8e6au, 0xf8e75u, 0xf8ebdu, 0xf8ec5u, 0xf8ed0u,
    0xf8edfu, 0xf8ee5u, 0xf8ef3u, 0xf8f01u, 0xf8f1bu, 0xf8f21u, 0xf8f27u, 0xf8f39u,
    0xf8f52u, 0xf8f5au, 0xf8f67u, 0xf8f6fu, 0xf8f8au, 0xf8f97u, 0xf8f9du, 0xf8faeu,
    0xf8fb7u, 0xf8fbdu, 0xf8fc3u, 0xf8fd0u, 0xf8fd7u, 0xf8fddu, 0xf8fecu, 0xf8ff4u,
    0xf8ffau, 0xf900bu, 0xf901au, 0xf901fu, 0xf9026u, 0xf902au, 0xf902du, 0xf903bu,
    0xf9053u, 0xf9057u, 0xf9061u, 0xf9069u, 0xf9074u, 0xf9083u, 0xf9093u, 0xf909bu,
    0xf90a6u, 0xf90aeu, 0xf90b4u, 0xf90b8u, 0xf90c0u, 0xf90c7u, 0xf90d2u, 0xf90d7u,
    0xf90e0u, 0xf90ecu, 0xf90f5u, 0xf90fbu, 0xf90fbu, 0xf910eu, 0xf910eu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }
inline std::uint32_t sx16(std::uint32_t v) { return std::uint32_t(std::int32_t(std::int16_t(v))); }

template<class State, class Dispatch, class Direct>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Direct &direct;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Dispatch &disp, Direct &dir)
        : Port<State>(state, cursor, trace, {}), dispatch(disp), direct(dir) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case arg_obj_handle:
        case vehicle_tag_handle:
        case vehicle_tag_def:
        case reload_tag_def_1:
        case regions_table_ptr:
        case xform_px:
        case axis_z:
        case havok_comp_handle:
        case arg_obj_handle_16b:
        case reload_smoothed_comp:
        case model_tag_handle_2:
        case reload_impact_scale:
        case load_effect_vec_a:
        case arg_obj_handle_bda50: gp[eax] = value; break;
        case objects_table:
        case arg_obj_handle_bad60:
        case reload_regions_ptr:
        case xform_py:
        case axis_x:
        case game_time_ptr:
        case havok_table:
        case tags_table_2:
        case arg_obj_handle_18be:
        case load_effect_vec_b: gp[ecx] = value; break;
        case objects_data:
        case model_tag_handle_1:
        case model_tag_def_1:
        case region_count:
        case region_dmg_idx:
        case xform_pz:
        case axis_y:
        case game_tick_count:
        case havok_flags:
        case reload_raw_for_quant:
        case reload_vehicle_sub:
        case model_tag_def_2:
        case reload_tag_def_2: gp[edx] = value; break;
        case havok_data:
        case impact_effect_tag: gp[ebx] = value; break;
        case iter_susp_idx: gp[ebp] = value; break;
        case tags_table_1:
        case iter_marker_name:
        case iter_region_name:
        case havok_body_ptr: gp[esi] = value; break;
        case vehicle_entry: gp[edi] = value; break;
        case vehicle_sub_offset: gp[ebx] = sx16(value); break;
        case vehicle_field_118: gp[edx] = sx16(value); break;
        case vehicle_field_11a: gp[ecx] = sx16(value); break;
        case tag_flags_byte: set_low_byte(gp[ecx], value); break;
        case prev_quant_byte:
        case arg_update_flag_1:
        case cached_raw_byte:
        case arg_update_flag_2:
        case arg_update_flag_3:
        case load_any_changed:
        case arg_update_flag_exit:
        case load_impact_return: set_low_byte(gp[eax], value); break;
        case region_dmg_state:
            gp[edx] = (gp[edx] & 0xffff0000u) | (std::uint32_t(std::int16_t(std::int8_t(value))) & 0xffffu);
            break;
        case load_old_quant: gp[ecx] = value & 0xffu; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t edx_reg() const { return this->gp[edx]; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.vehicle_sub = gp[ebx];
        kept.susp_idx = gp[ebp];
        kept.tags_or_marker = gp[esi];
        kept.vehicle = gp[edi];
    }

    void call_dir(std::uint32_t pc, std::uint32_t target, Kept &kept) {
        this->call(pc, pc + 5u, target, [&](State &v) { direct(v, target); });
        refresh(kept);
    }

    void open_frame() { this->gp[esp] = this->flags.minus(this->gp[esp], 0xecu, 4); }

    std::uint32_t prepare_obj_and_save_ebx(std::uint32_t h) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(h & logic::handle_mask, 4);
        this->push(0xf8bebu, gp[ebx]);
        return gp[eax] = gp[eax] * 3u;
    }

    void save_esi() { this->push(0xf8befu, this->gp[esi]); }
    void save_edi() { this->push(0xf8bf6u, this->gp[edi]); }

    std::uint32_t tag_offset(std::uint32_t tag_h) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(tag_h & logic::handle_mask, 4);
        return gp[eax] = this->flags.shift(gp[eax], 4u, 4);
    }

    std::uint32_t compute_sub_and_test_flag(std::uint32_t sub_off, std::uint32_t veh, std::uint32_t tflags) {
        const auto sub = this->gp[ebx] = this->flags.plus(sx16(sub_off), veh, 4);
        this->flags.logic((tflags & 0xffu) & 1u, 1);
        return sub;
    }

    bool suspension_disabled() {
        if (!this->flags.zf) { this->reached(flag_disabled); return true; }
        return false;
    }

    std::uint32_t compute_region_index(std::uint32_t f118) {
        auto &gp = this->gp;
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        gp[eax] = 0x66666667u;
        const auto prod = std::int64_t(std::int32_t(gp[eax])) * std::int32_t(sx16(f118));
        gp[eax] = std::uint32_t(prod);
        gp[edx] = std::uint32_t(std::uint64_t(prod) >> 32u);
        this->flags.cf = this->flags.of = (prod != std::int64_t(std::int32_t(gp[eax])));
        gp[edx] = this->flags.right(gp[edx], 2u, 4, true);
        gp[eax] = this->flags.right(gp[edx], 0x1fu, 4, false);
        return gp[eax] = this->flags.plus(gp[eax], gp[edx], 4);
    }

    std::uint32_t compute_regions_and_save_ebp(std::uint32_t f11a, std::uint32_t veh, std::uint32_t idx,
                                               std::uint32_t mtag, Kept &kept) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(mtag & logic::handle_mask, 4);
        gp[ecx] = this->flags.plus(sx16(f11a), veh, 4);
        this->push(0xf8c5bu, gp[ebp]);
        kept.susp_idx = gp[ebp] = this->flags.logic(gp[ebp] | logic::none, 4);
        gp[ecx] = gp[ecx] + idx * 2u;
        gp[edx] = this->flags.shift(gp[edx], 4u, 4);
        return gp[ecx];
    }

    std::uint32_t iter_addr() { return this->gp[eax] = this->gp[esp] + 0x60u; }

    bool call_1e5160_initial(std::uint32_t, std::uint32_t, Kept &kept) {
        call_dir(0xf8cb9u, 0x1e5160u, kept);
        this->test8(this->gp[eax]);
        if (this->flags.zf) { this->reached(no_points); return false; }
        return true;
    }

    bool prev_quant_is_max(std::uint32_t b) {
        this->flags.minus(b & 0xffu, 0xffu, 1);
        const bool is_max = this->flags.zf;
        this->reached(is_max ? prev_quant_max : prev_quant_scaled);
        return is_max;
    }

    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }
    void set_xmm1(std::uint32_t bits) { this->s.xmm[1] = scalar(bits); }
    void set_xmm1_xmm0(std::uint32_t b1, std::uint32_t b0) {
        this->s.xmm[1] = scalar(b1);
        this->s.xmm[0] = scalar(b0);
    }

    void convert_byte_to_xmm0(std::uint32_t b) {
        this->gp[eax] = b & 0xffu;
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::int32_t(this->gp[eax]));
    }

    void mul_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(bits));
    }

    void prepare_bad60_args(std::uint32_t marker, std::uint32_t obj_h, Kept &kept) {
        auto &gp = this->gp;
        this->push(0xf8d06u, 1u);
        this->push(0xf8d08u, marker);
        this->push(0xf8d09u, obj_h);
        set_low_byte(gp[ecx], this->flags.logic(0u, 1));
        kept.vehicle_sub = gp[ebx] = gp[esp] + 0x98u;
    }

    bool call_bad60_and_check(Kept &kept) {
        call_dir(0xf8d19u, 0xbad60u, kept);
        this->flags.minus(this->gp[eax] & 0xffffu, 1u, 2);
        if (!this->flags.zf) { this->reached(marker_count_not_1); return false; }
        this->flags.logic(kept.tags_or_marker & kept.tags_or_marker, 4);
        if (this->flags.zf) { this->reached(marker_name_zero); return false; }
        return true;
    }

    bool has_regions(std::uint32_t cnt) {
        this->gp[ecx] = this->flags.logic(0u, 4);
        this->flags.logic(cnt & cnt, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(no_regions);
            return false;
        }
        return true;
    }

    void noop_ebx() {}
    bool equals_u32(std::uint32_t a, std::uint32_t b) { this->flags.minus(a, b, 4); return this->flags.zf; }
    bool not_none(std::uint32_t v) { this->flags.minus(v, logic::none, 4); return !this->flags.zf; }

    bool region_is_damaged(std::uint32_t, std::uint32_t thresh) {
        this->flags.minus(this->gp[edx] & 0xffffu, thresh & 0xffffu, 2);
        const bool dmg = (this->flags.sf == this->flags.of);
        this->reached(dmg ? region_damaged : region_not_damaged);
        return dmg;
    }

    bool advance_region(std::uint32_t &idx, std::uint32_t &ptr, std::uint32_t cnt) {
        auto &gp = this->gp;
        idx = gp[ecx] = this->flags.increment(idx, 4, false);
        ptr = gp[eax] = this->flags.plus(ptr, 0x4cu, 4);
        this->flags.minus(idx, cnt, 4);
        return this->flags.sf != this->flags.of;
    }

    void compare_marker_flag(std::uint32_t w) { this->flags.minus(w & 0xffffu, 0u, 2); }
    std::uint32_t vehicle_axis_addr(std::uint32_t veh) { return this->gp[eax] = veh + 0x7cu; }

    void ray_mul_x() {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[1], x[0]);
    }
    void ray_add_x(std::uint32_t ox) {
        auto &x = this->s.xmm;
        x[2] = ordered_add_ss(x[2], scalar(ox));
    }
    void ray_mul_y(std::uint32_t dy) {
        auto &x = this->s.xmm;
        x[2] = scalar(dy);
        x[3] = ordered_mul_ss(x[2], x[0]);
    }
    void ray_add_y(std::uint32_t oy) {
        auto &x = this->s.xmm;
        x[3] = ordered_add_ss(x[3], scalar(oy));
    }
    void ray_mul_z(std::uint32_t dz) {
        auto &x = this->s.xmm;
        x[3] = scalar(dz);
        x[4] = ordered_mul_ss(x[3], x[0]);
    }
    void ray_add_z(std::uint32_t oz) {
        auto &x = this->s.xmm;
        x[4] = ordered_add_ss(x[4], scalar(oz));
    }
    void ray_zero_x4_x0() {
        auto &x = this->s.xmm;
        x[4] = _mm_xor_ps(x[4], x[4]);
        x[0] = x[4];
    }
    void ray_scale_dir(std::uint32_t len_y) {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(x[0], scalar(len_y));
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[2] = ordered_mul_ss(x[2], x[0]);
        x[3] = ordered_mul_ss(x[3], x[0]);
    }

    bool marker_flag_is_nonzero() {
        if (!this->flags.zf) { this->reached(marker_nonzero_flag); return true; }
        return false;
    }

    bool update_flag_nonzero(std::uint32_t b) {
        this->test8(b);
        if (this->flags.zf) { this->reached(force_full_sweep); return false; }
        return true;
    }

    bool tick_should_sweep(std::uint32_t tick, std::uint32_t susp_idx) {
        auto &gp = this->gp;
        gp[edx] = this->flags.plus(tick, susp_idx, 4);
        gp[edx] = this->flags.logic(gp[edx] & 0x80000003u, 4);
        if (this->flags.sf) {
            this->reached(tick_mod_neg);
            gp[edx] = this->flags.increment(gp[edx], 4, true);
            gp[edx] = this->flags.logic(gp[edx] | 0xfffffffcu, 4);
            gp[edx] = this->flags.increment(gp[edx], 4, false);
        }
        if (this->flags.zf) { this->reached(tick_sweep); return true; }
        return false;
    }

    bool cached_byte_is_max(std::uint32_t b) {
        this->flags.minus(b & 0xffu, 0xffu, 1);
        const bool is_max = this->flags.zf;
        this->reached(is_max ? cached_max : cached_scaled);
        return is_max;
    }

    bool havok_handle_valid(std::uint32_t h) {
        this->flags.minus(h, logic::none, 4);
        if (this->flags.zf) { this->reached(fallback_no_havok); return false; }
        return true;
    }

    std::uint32_t havok_entry_offset(std::uint32_t h) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(h & logic::handle_mask, 4);
        gp[eax] = gp[eax] * 5u;
        return gp[eax] = this->flags.shift(gp[eax], 5u, 4);
    }

    std::uint32_t havok_entry_and_test(std::uint32_t off, std::uint32_t hdata, std::uint32_t hflags) {
        auto &gp = this->gp;
        const auto entry = gp[eax] = this->flags.plus(off, hdata, 4);
        gp[edx] = this->flags.right(hflags, 5u, 4, false);
        this->flags.logic((gp[edx] & 0xffu) & 1u, 1);
        return entry;
    }

    bool havok_active() {
        if (this->flags.zf) { this->reached(fallback_havok_inactive); return false; }
        return true;
    }

    bool havok_body_nonzero(std::uint32_t body) {
        this->flags.logic(body & body, 4);
        if (this->flags.zf) { this->reached(fallback_null_body); return false; }
        return true;
    }

    bool call_185670_sweep(Kept &kept) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(gp[edx] | logic::none, 4);
        gp[eax] = gp[esp] + 0x30u;
        call_dir(0xf8f12u, 0x185670u, kept);
        this->test8(gp[eax]);
        if (this->flags.zf) { this->reached(fallback_sphere_miss); return false; }
        return true;
    }

    void sweep_ratio_a(std::uint32_t slen, std::uint32_t szoff, std::uint32_t sht) {
        auto &x = this->s.xmm;
        x[0] = scalar(slen);
        x[1] = scalar(szoff);
        x[2] = scalar(sht);
        x[2] = ordered_mul_ss(x[2], x[0]);
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[2] = _mm_sub_ss(x[2], x[1]);
    }

    bool sweep_ratio_b(std::uint32_t one) {
        auto &x = this->s.xmm;
        x[1] = scalar(one);
        x[2] = _mm_div_ss(x[2], x[0]);
        x[0] = _mm_sub_ss(x[1], x[2]);
        x[2] = _mm_xor_ps(x[2], x[2]);
        this->flags.scalar_compare(x[2], x[0], false);
        const bool low = !this->flags.cf && !this->flags.zf;
        if (low) this->reached(sweep_clamp_low);
        return low;
    }

    bool sweep_above_one() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[0], x[1], false);
        const bool high = !this->flags.cf && !this->flags.zf;
        this->reached(high ? sweep_clamp_high : sweep_in_range);
        return high;
    }

    bool call_16bda0_fallback(std::uint32_t obj_h, Kept &kept) {
        auto &gp = this->gp;
        this->push(0xf8f76u, logic::none);
        this->push(0xf8f78u, obj_h);
        gp[ecx] = gp[esp] + 0x38u;
        this->push(0xf8f7du, gp[ecx]);
        this->push(0xf8f7eu, 0x8c2du);
        call_dir(0xf8f83u, 0x16bda0u, kept);
        this->test8(gp[eax]);
        return !this->flags.zf;
    }

    void set_fallback_result(std::uint32_t one, bool hit) {
        this->s.xmm[0] = scalar(one);
        if (!hit) {
            this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
            this->reached(fallback_miss);
        } else {
            this->reached(fallback_hit);
        }
    }

    std::uint32_t call_121e30_raw(std::uint32_t val, Kept &kept) {
        this->push(0xf8fa1u, val);
        this->push(0xf8fa2u, logic::float_one_bits);
        this->push(0xf8fa7u, 0u);
        call_dir(0xf8fa9u, 0x121e30u, kept);
        return this->gp[eax] & 0xffu;
    }

    void compute_delta(std::uint32_t pcomp) {
        auto &x = this->s.xmm;
        x[2] = scalar(pcomp);
        x[0] = _mm_sub_ss(x[1], x[2]);
    }

    bool delta_exceeds_max(std::uint32_t cur_max) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(cur_max), false);
        if (!this->flags.cf && !this->flags.zf) { this->reached(new_max_delta); return true; }
        return false;
    }

    bool wants_smooth(std::uint32_t b) {
        this->test8(b);
        if (!this->flags.zf) { this->reached(smooth_avg); return true; }
        return false;
    }

    void smooth_add() { this->s.xmm[1] = ordered_add_ss(this->s.xmm[1], this->s.xmm[2]); }
    void smooth_mul(std::uint32_t half) { this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], scalar(half)); }

    std::uint32_t call_121e30_smoothed(std::uint32_t val, Kept &kept) {
        this->push(0xf8ffeu, val);
        this->push(0xf8fffu, logic::float_one_bits);
        this->push(0xf9004u, 0u);
        call_dir(0xf9006u, 0x121e30u, kept);
        return this->gp[eax] & 0xffu;
    }

    bool quant_changed(std::uint32_t old_q, std::uint32_t new_q) {
        auto &gp = this->gp;
        gp[eax] = new_q & 0xffu;
        this->flags.minus(old_q & 0xffu, gp[eax], 4);
        const bool chg = !this->flags.zf;
        this->reached(chg ? Branch::quant_changed : Branch::quant_same);
        return chg;
    }

    bool call_1e5160_next(std::uint32_t, Kept &kept) {
        this->gp[eax] = this->gp[esp] + 0x60u;
        call_dir(0xf9043u, 0x1e5160u, kept);
        this->test8(this->gp[eax]);
        return !this->flags.zf;
    }

    std::uint32_t set_ebp_none() { return this->gp[ebp] = this->flags.logic(this->gp[ebp] | logic::none, 4); }

    bool impact_tag_valid(std::uint32_t tag, std::uint32_t none_val) {
        this->flags.minus(tag, none_val, 4);
        return !this->flags.zf;
    }

    bool impact_above_thresh(std::uint32_t thresh, std::uint32_t mdelta) {
        auto &x = this->s.xmm;
        x[1] = scalar(thresh);
        x[0] = scalar(mdelta);
        this->flags.scalar_compare(x[0], x[1], false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool impact_update_enabled(std::uint32_t b) { this->test8(b); return !this->flags.zf; }
    void impact_sub_thresh() { this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[1]); }

    bool impact_scaled_below_zero(std::uint32_t scale) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(x[0], scalar(scale));
        x[1] = _mm_xor_ps(x[1], x[1]);
        this->flags.scalar_compare(x[1], x[0], false);
        const bool low = !this->flags.cf && !this->flags.zf;
        if (low) this->reached(impact_clamp_low);
        return low;
    }

    bool impact_compare_one(std::uint32_t one) {
        auto &x = this->s.xmm;
        x[1] = scalar(one);
        this->flags.scalar_compare(x[0], x[1], false);
        const bool within = this->flags.cf || this->flags.zf;
        this->reached(within ? impact_in_range : impact_clamp_high);
        return within;
    }

    void push_impact_scale(std::uint32_t val) { this->push(0xf90bfu, val); }
    void push_impact_tail(std::uint32_t none_val, std::uint32_t obj_h) {
        this->push(0xf90c5u, none_val);
        this->push(0xf90c6u, obj_h);
    }
    void call_18be50_effect(Kept &kept) { call_dir(0xf90cdu, 0x18be50u, kept); }

    bool test_any_changed_and_pop_ebp(std::uint32_t b) {
        this->test8(b);
        this->gp[ebp] = this->pop(0xf90ddu);
        if (!this->flags.zf) { this->reached(notify_changed); return true; }
        return false;
    }

    void call_bda50_notify(Kept &kept) {
        if (!native_frame_wake_tree::transfer_port(*this, 0xf90e7u, 0xf90ecu, this->gp[eax])) {
            auto route = [&](State &v, std::uint32_t t, std::uint32_t site) { dispatch(v, t, site); };
            this->call_routed(route, 0xf90e7u, 0xf90ecu, 0xbda50u);
        }
        refresh(kept);
    }

    bool test_exit_update_flag(std::uint32_t b) { this->test8(b); return !this->flags.zf; }

    std::uint32_t set_bit0(std::uint32_t b) {
        this->reached(exit_set_bit0);
        return this->flags.logic((b & 0xffu) | 1u, 1);
    }

    std::uint32_t clear_bit0(std::uint32_t b) {
        this->reached(exit_clear_bit0);
        return this->flags.logic((b & 0xffu) & 0xfeu, 1);
    }

    void finish_set() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xf9102u);
        gp[esi] = this->pop(0xf9103u);
        gp[ebx] = this->pop(0xf9104u);
        gp[esp] = this->flags.plus(gp[esp], 0xecu, 4);
        this->ret(0xf910bu, 8u);
        this->publish(0xf910bu);
    }

    void finish_clear() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xf9115u);
        gp[esi] = this->pop(0xf9116u);
        gp[ebx] = this->pop(0xf9117u);
        gp[esp] = this->flags.plus(gp[esp], 0xecu, 4);
        this->ret(0xf911eu, 8u);
        this->publish(0xf911eu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::update_suspension(memory, *this);
    }
};

template<class State, class Reference, class Dispatch, class Direct>
bool bridge(State &state, Reference reference, Dispatch dispatch, Direct direct) {
    return run_owner(state, 0xf8bd0u, 0xf911eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Dispatch, Direct>{v, cursor, trace, dispatch, direct};
        });
}

} // namespace halo2::native_vehicle_suspension_update_detail

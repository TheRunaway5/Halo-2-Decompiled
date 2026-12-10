#pragma once
// Boundary adapter for render visibility batch submitter, 2CBD0
// (native_tu15_render_visibility_batch_submit_systems.hpp).
// Register args: EAX = group_index, ECX = shader_pass_index, EDX = batch_type;
// stack args: 21 dwords [esp+4..84], RET 84.
// Direct children: 16AC0 (RET 4), 44930 (RET 4), 2CFE0 (RET 0), 449D0 (RET 4),
// 135DC0 (RET 0). Dispatched child: 30270 (RET 4).
// HALO2_REFERENCE_RENDER_VISIBILITY_BATCH_SUBMIT=1 restores the translated body.
// HALO2_VERIFY_RENDER_VISIBILITY_BATCH_SUBMIT=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "rendering/shadows/native_tu15_render_visibility_batch_submit_systems.hpp"
#include <iterator>
#include <utility>

namespace halo2::native_render_visibility_batch_submit_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_render_visibility_batch_submit;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_RENDER_VISIBILITY_BATCH_SUBMIT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_RENDER_VISIBILITY_BATCH_SUBMIT");
    return value;
}

enum Branch : unsigned {
    cap_reached_rollback,
    group_invalid_rollback,
    bucket_invalid_skip,
    bucket_max_updated,
    bucket_max_kept,
    bucket_populate_obj_invalid,
    bucket_force_full_lod,
    bucket_force_near_lod,
    bucket_call_30270,
    obj_handle_invalid_skip,
    obj_cap_reached_skip,
    obj_registered,
    lod_neg_zero,
    lod_over_255,
    lod_call_16ac0,
    dctx_alpha_skip,
    alpha_alt_neg,
    alpha_alt_over_255,
    alpha_alt_in_range,
    alpha_base_neg,
    alpha_base_over_255,
    alpha_base_in_range,
    dctx_2cfe0_nonnull,
    dctx_2cfe0_null,
    commit_449d0_failed_rollback,
    rglob_flag_zero_inc,
    rglob_flag_nonzero_skip,
    header_bit6_clear,
    extra_idx_zero_skip,
    extra_idx_call_135dc0,
    shader_pass_resolved,
    shader_pass_null_fallback,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Render visibility batch submit"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x2cbd2u, 0x2cbd9u, 0x2cbe7u, 0x2cbfbu, 0x2cc0cu, 0x2cc0fu, 0x2cc13u, 0x2cc16u,
    0x2cc2au, 0x2cc39u, 0x2cc40u, 0x2cc43u, 0x2cc5fu, 0x2cc62u, 0x2cc64u, 0x2cc68u,
    0x2cc6bu, 0x2cc76u, 0x2cc7au, 0x2cc7du, 0x2cc82u, 0x2cc85u, 0x2cc96u, 0x2cc9eu,
    0x2cca6u, 0x2ccabu, 0x2ccaeu, 0x2ccbbu, 0x2ccc2u, 0x2ccd4u, 0x2ccdfu, 0x2cce8u,
    0x2ccf3u, 0x2ccf9u, 0x2ccfeu, 0x2cd00u, 0x2cd03u, 0x2cd06u, 0x2cd09u, 0x2cd0cu,
    0x2cd10u, 0x2cd13u, 0x2cd1bu, 0x2cd25u, 0x2cd2du, 0x2cd3au, 0x2cd50u, 0x2cd58u,
    0x2cd5du, 0x2cd62u, 0x2cd6cu, 0x2cd74u, 0x2cd79u, 0x2cd7eu, 0x2cd86u, 0x2cd8bu,
    0x2cd90u, 0x2cd95u, 0x2cd9cu, 0x2cda0u, 0x2cda9u, 0x2cdb5u, 0x2cdbbu, 0x2cdc0u,
    0x2cdc7u, 0x2cdc7u, 0x2cdcdu, 0x2cdd3u, 0x2cddbu, 0x2cde1u, 0x2cde7u, 0x2cdfau,
    0x2ce13u, 0x2ce19u, 0x2ce2cu, 0x2ce4bu, 0x2ce55u, 0x2ce5bu, 0x2ce67u, 0x2ce6fu,
    0x2ce75u, 0x2ce87u, 0x2ce98u, 0x2ce9du, 0x2cea3u, 0x2cec3u, 0x2cec6u, 0x2cedbu,
    0x2cedfu, 0x2ceecu, 0x2cef1u, 0x2cef6u, 0x2cefdu, 0x2cf0eu, 0x2cf10u, 0x2cf33u,
    0x2cf3eu, 0x2cf44u, 0x2cf4eu, 0x2cf4eu, 0x2cf54u, 0x2cf6au, 0x2cf71u, 0x2cf84u,
    0x2cf87u, 0x2cf91u, 0x2cf99u, 0x2cfa2u, 0x2cfafu, 0x2cfb9u, 0x2cfc5u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class Direct, class Route>
struct Adapter : Port<State> {
    Direct &direct_child;
    Route &route_child;
    bool cap_exceeded{false};

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &direct_in, Route &route_in)
        : Port<State>(state, cursor, trace, {}), direct_child(direct_in), route_child(route_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        using enum Access;
        switch (access) {
        case arg_bucket_load:
        case center_x_load:
        case center_y_load:
            gp[ebp] = value;
            break;
        case batch_cnt_load:
        case arg_geom_key_load:
        case arg_vertex_data_load:
        case arg_flags_packed_load:
        case batch_header_old_load:
        case arg_mat_flags_load:
        case batch_meta_old_load:
        case batch_meta_bptr_load:
        case batch_meta_bucket_load:
        case arg_center_ptr_load:
        case obj_cnt_cmp_load:
        case obj_cnt_idx_load:
        case batch_meta_44930_load:
        case batch_draw_ctx_2cfe0_load:
        case draw_ctx_id_load:
        case render_globals_flag_load:
        case batch_header_bit6_load:
        case batch_shader_pass_check_load:
            gp[eax] = value;
            break;
        case arg_sub_index_load:
        case arg_nibble_flags_load:
        case batch_nibble_read2:
        case arg_use_alt_alpha_load:
            gp[eax] = (gp[eax] & 0xffffff00u) | (value & 0xffu);
            break;
        case arg_draw_ctx_load:
        case arg_extra_ptr_load:
        case arg_render_data_bucket_load:
        case arg_flags_44930_load:
        case batch_geom_key_2cfe0_load:
        case batch_geom_key_449d0_load:
            gp[edx] = value;
            break;
        case batch_nibble_read1:
        case arg_force_full_lod_load:
        case global_full_lod_load:
        case arg_force_near_lod_load:
        case global_near_lod_load:
            gp[edx] = (gp[edx] & 0xffffff00u) | (value & 0xffu);
            break;
        case arg_sort_key_load:
            gp[edx] = (gp[edx] & 0xffff0000u) | (value & 0xffffu);
            break;
        case arg_render_data_bptr_load:
        case arg_bounds_radius_load:
        case scratch_lod_44_16ac0_load:
        case batch_draw_ctx_alpha_load:
        case batch_header_2cfe0_load:
        case batch_header_fallback_load:
        case rollback_449d0_cnt_load:
        case rollback_early_cnt_load:
            gp[ecx] = value;
            break;
        case pass_meta_bits_load:
            gp[ecx] = value & 0xffffu;
            break;
        case pass_extra_idx_load:
            gp[eax] = (gp[eax] & 0xffff0000u) | (value & 0xffffu);
            break;
        case center_z_load:
        case arg_obj_handle_load:
        case render_globals_load:
            gp[esi] = value;
            break;
        case arg_depth_bias_load:
        case near_pos_one_load:
        case near_neg_one_load:
        case full_neg_one_load:
        case full_pos_one_load:
        case scratch_lod_2c_load1:
        case scratch_lod_2c_load2:
        case arg_alt_alpha_load:
        case arg_base_alpha_load:
            x[0] = _mm_set_ss(fp_math::f(value));
            break;
        case arg_lod_alpha_load:
            x[2] = _mm_set_ss(fp_math::f(value));
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void save_ebx_ebp() {
        this->push(0x2cbd0u, this->gp[ebx]);
        this->push(0x2cbd1u, this->gp[ebp]);
    }

    void save_esi_from_eax() {
        this->push(0x2cbd6u, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
    }

    std::uint32_t inc_and_check_batch_cap(std::uint32_t batch_idx) {
        auto &gp = this->gp;
        gp[ebx] = batch_idx;
        gp[eax] = this->flags.increment(batch_idx, 4, false);
        this->flags.minus(gp[ebx], logic::max_batches, 4);
        cap_exceeded = (this->flags.sf == this->flags.of);
        return gp[eax];
    }

    bool batch_slot_and_group_valid() {
        if (cap_exceeded) {
            this->reached(Branch::cap_reached_rollback);
            return false;
        }
        this->flags.minus(this->gp[esi], logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::group_invalid_rollback);
            return false;
        }
        return true;
    }

    std::uint32_t rollback_early_prepare(std::uint32_t cur) {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x2cfbfu);
        gp[eax] = this->flags.logic(gp[eax] | logic::invalid_handle, 4);
        gp[ecx] = this->flags.increment(cur, 4, true);
        gp[ebp] = this->pop(0x2cfc4u);
        return gp[ecx];
    }

    void finish_rollback_early() {
        this->gp[ebx] = this->pop(0x2cfcbu);
        this->ret(0x2cfccu, 84u);
        this->publish(0x2cfccu);
    }

    std::uint32_t save_edi_and_compute_batch_ptr(std::uint32_t batch_idx) {
        auto &gp = this->gp;
        this->push(0x2cbffu, gp[edi]);
        gp[edi] = sextend16(batch_idx);
        gp[edi] = this->flags.shift(gp[edi], 5u, 4);
        gp[edi] = this->flags.plus(gp[edi], logic::batch_table_base, 4);
        return gp[edi];
    }

    void pack_header_part1(std::uint32_t fl_pack) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(fl_pack & 0x1fffffu, 4);
        gp[edx] = this->flags.logic(gp[edx] & 0xffu, 4);
        gp[edx] = this->flags.shift(gp[edx], 0x15u, 4);
        gp[edx] = this->flags.logic(gp[edx] | gp[eax], 4);
    }

    std::uint32_t pack_header_part2(std::uint32_t old_hdr) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(gp[ecx] & 0x7ffu, 4);
        gp[eax] = this->flags.logic(old_hdr & 0xe0000000u, 4);
        gp[edx] = this->flags.logic(gp[edx] | gp[eax], 4);
        return gp[edx];
    }

    void shift_shader_pass() {
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 9u, 4);
    }

    void pack_meta_fields(std::uint32_t bucket_arg, std::uint32_t mat_fl) {
        auto &gp = this->gp;
        gp[esi] = this->flags.logic(gp[esi] & 0x1ffu, 4);
        gp[ecx] = this->flags.logic(gp[ecx] | gp[esi], 4);
        gp[ecx] = this->flags.shift(gp[ecx], 5u, 4);
        gp[eax] = this->flags.logic(mat_fl & 0xfu, 4);
        gp[ebp] = this->flags.logic(bucket_arg & 0x1fu, 4);
        gp[ecx] = this->flags.logic(gp[ecx] | gp[ebp], 4);
        gp[ecx] = this->flags.shift(gp[ecx], 4u, 4);
        gp[ecx] = this->flags.logic(gp[ecx] | gp[eax], 4);
    }

    std::uint32_t merge_meta_high_bits(std::uint32_t old_meta) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(old_meta & 0xe0000000u, 4);
        gp[ecx] = this->flags.logic(gp[ecx] | gp[eax], 4);
        return gp[ecx];
    }

    std::uint32_t xor_nibble_byte(std::uint32_t old_b, std::uint32_t arg_b) {
        this->gp[edx] = (this->gp[edx] & 0xffffff00u) | this->flags.logic((old_b ^ arg_b) & 0xffu, 1);
        return this->gp[edx] & 0xffu;
    }

    std::pair<std::uint32_t, std::uint32_t> finish_nibble_and_extract_bucket(
        std::uint32_t new_meta, std::uint32_t nib_xor, std::uint32_t nib_old2) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.right(new_meta, 4u, 4, false);
        gp[edx] = (gp[edx] & 0xffffff00u) | this->flags.logic((nib_xor & 0xfu) & 0xffu, 1);
        gp[eax] = (gp[eax] & 0xffffff00u) | this->flags.logic((nib_old2 ^ (gp[edx] & 0xffu)) & 0xffu, 1);
        gp[ecx] = this->flags.logic(gp[ecx] & logic::invalid_bucket, 4);
        this->flags.minus(gp[ecx], logic::invalid_bucket, 4);
        return {gp[eax] & 0xffu, gp[ecx]};
    }

    bool bucket_is_valid() {
        if (this->flags.zf) {
            this->reached(Branch::bucket_invalid_skip);
            return false;
        }
        return true;
    }

    std::uint32_t compute_bucket_plus1(std::uint32_t bucket_id) {
        this->gp[eax] = bucket_id + 1u;
        return this->gp[eax];
    }

    bool bucket_extends_max(std::uint32_t cur_max, std::uint32_t b_plus1) {
        this->flags.minus(cur_max, b_plus1, 4);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::bucket_max_kept);
            return false;
        }
        this->reached(Branch::bucket_max_updated);
        return true;
    }

    std::uint32_t extract_bucket_stride_offset(std::uint32_t meta_r) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(meta_r, 4u, 4, false);
        gp[eax] = this->flags.logic(gp[eax] & logic::invalid_bucket, 4);
        gp[eax] = gp[eax] + gp[eax] * 8u;
        return gp[eax] * 4u;
    }

    std::uint32_t extract_bucket_for_populate(std::uint32_t meta_b) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(meta_b, 4u, 4, false);
        gp[eax] = this->flags.logic(gp[eax] & logic::invalid_bucket, 4);
        this->flags.minus(gp[eax], logic::invalid_bucket, 4);
        return gp[eax];
    }

    bool obj_handle_valid(std::uint32_t oh) {
        this->flags.minus(oh, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::bucket_populate_obj_invalid);
            return false;
        }
        return true;
    }

    std::uint32_t scale_bucket_idx9(std::uint32_t b_id) {
        this->gp[ecx] = b_id + b_id * 8u;
        return this->gp[ecx];
    }

    std::uint32_t compute_bucket_ptr(std::uint32_t scaled9) {
        this->gp[ecx] = logic::bucket_table_base + scaled9 * 4u;
        this->gp[esi] = this->gp[eax];
        return this->gp[ecx];
    }

    std::uint32_t set_edx_bucket_center(std::uint32_t bptr) {
        this->gp[edx] = bptr + offsetof(logic::BucketRecord, center_x);
        return this->gp[edx];
    }

    bool byte_nonzero(std::uint32_t b) {
        this->flags.logic(b & 0xffu, 1);
        return !this->flags.zf;
    }

    void note_force_full_lod() { this->reached(Branch::bucket_force_full_lod); }
    void note_force_near_lod() { this->reached(Branch::bucket_force_near_lod); }

    void set_esi_bucket_planes(std::uint32_t bptr) {
        this->gp[esi] = bptr + offsetof(logic::BucketRecord, plane_0);
    }

    void call_compute_planes(std::uint32_t brad) {
        auto &gp = this->gp;
        this->reached(Branch::bucket_call_30270);
        this->push(0x2cd3eu, brad);
        gp[ecx] = logic::camera_basis_ptr;
        gp[edx] = logic::camera_pos_ptr;
        this->call_routed(route_child, 0x2cd49u, 0x2cd4eu, 0x30270u);
    }

    void cmp_obj_handle(std::uint32_t obj_h) {
        this->flags.minus(obj_h, logic::invalid_handle, 4);
    }

    bool obj_handle_non_invalid() {
        if (this->flags.zf) {
            this->reached(Branch::obj_handle_invalid_skip);
            return false;
        }
        return true;
    }

    bool obj_count_below_cap(std::uint32_t ocnt) {
        this->flags.minus(ocnt, logic::max_objects, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::obj_cap_reached_skip);
            return false;
        }
        this->reached(Branch::obj_registered);
        return true;
    }

    std::uint32_t inc32(std::uint32_t v) {
        return this->flags.increment(v, 4, false);
    }

    std::uint32_t mul_xmm2_mem(std::uint32_t scale_bits) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], _mm_set_ss(fp_math::f(scale_bits)));
        return fp_math::u(_mm_cvtss_f32(x[2]));
    }

    void floor_xmm0_against_zero(std::uint32_t zero_bits) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        gp[eax] = std::uint32_t(_mm_cvttss_si32(x[0]));
        x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(gp[eax]));
        x[1] = _mm_cmpneq_ss(x[1], x[0]);
        x[0] = _mm_cmplt_ss(x[0], _mm_set_ss(fp_math::f(zero_bits)));
        x[0] = _mm_and_ps(x[0], x[1]);
        gp[ecx] = std::uint32_t(_mm_movemask_ps(x[0]));
        gp[eax] = this->flags.minus(gp[eax], gp[ecx], 4);
    }

    bool lod_floor_negative() {
        this->flags.logic(this->gp[eax], 4);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::lod_neg_zero);
            return true;
        }
        return false;
    }

    std::uint32_t zero_eax_lod() {
        this->gp[eax] = this->flags.logic(0u, 4);
        return 0u;
    }

    bool lod_floor_above_255() {
        this->flags.minus(this->gp[eax], 0xffu, 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            this->reached(Branch::lod_over_255);
            return true;
        }
        return false;
    }

    std::uint32_t set_eax_255() {
        this->gp[eax] = 0xffu;
        return 0xffu;
    }

    std::uint32_t call_quantize_16ac0(std::uint32_t fl_arg) {
        this->reached(Branch::lod_call_16ac0);
        this->push(0x2ce4fu, fl_arg);
        this->call(0x2ce50u, 0x2ce55u, 0x16ac0u, [&](State &v) { direct_child(v, 0x16ac0u); });
        return this->gp[eax];
    }

    bool draw_ctx_and_obj_valid(std::uint32_t dctx, std::uint32_t obj_h) {
        this->flags.logic(dctx, 4);
        if (this->flags.zf) {
            this->reached(Branch::dctx_alpha_skip);
            return false;
        }
        this->flags.minus(obj_h, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::dctx_alpha_skip);
            return false;
        }
        return true;
    }

    bool use_alt_alpha(std::uint32_t b) {
        this->flags.logic(b & 0xffu, 1);
        return !this->flags.zf;
    }

    void mul_xmm0_and_cvtt_alpha(std::uint32_t scale_bits) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(x[0], _mm_set_ss(fp_math::f(scale_bits)));
        this->gp[eax] = std::uint32_t(_mm_cvttss_si32(x[0]));
        this->flags.logic(this->gp[eax], 4);
    }

    bool alpha_is_negative() {
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::alpha_alt_neg);
            return true;
        }
        return false;
    }

    std::uint32_t zero_eax_alpha() {
        this->gp[eax] = this->flags.logic(0u, 4);
        return 0u;
    }

    std::uint32_t clamp_alpha_255() {
        this->flags.minus(this->gp[eax], 0xffu, 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            this->reached(Branch::alpha_alt_over_255);
            this->gp[eax] = 0xffu;
        } else {
            this->reached(Branch::alpha_alt_in_range);
        }
        return this->gp[eax] & 0xffu;
    }

    std::uint32_t clamp_alpha_0_255() {
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::alpha_base_neg);
            this->gp[eax] = this->flags.logic(0u, 4);
            return 0u;
        }
        this->flags.minus(this->gp[eax], 0xffu, 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            this->reached(Branch::alpha_base_over_255);
            this->gp[eax] = 0xffu;
        } else {
            this->reached(Branch::alpha_base_in_range);
        }
        return this->gp[eax] & 0xffu;
    }

    std::uint32_t call_lookup_pass_44930_first(std::uint32_t fl_44, std::uint32_t batch_idx) {
        auto &gp = this->gp;
        gp[edx] = this->flags.right(fl_44, 0xcu, 4, false);
        gp[edx] = this->flags.logic(gp[edx] & 0xffffff01u, 4);
        this->push(0x2ced3u, gp[edx]);
        gp[eax] = batch_idx;
        this->call(0x2ced6u, 0x2cedbu, 0x44930u, [&](State &v) { direct_child(v, 0x44930u); });
        return gp[eax];
    }

    std::uint32_t merge_pass_meta_top3(std::uint32_t mbits, std::uint32_t cur_meta) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(cur_meta & 0x1fffffffu, 4);
        gp[ecx] = this->flags.shift(mbits & 0xffffu, 0x1du, 4);
        gp[ecx] = this->flags.logic(gp[ecx] | gp[eax], 4);
        return gp[ecx];
    }

    void test_dctx_2cfe0(std::uint32_t dctx) { this->flags.logic(dctx, 4); }

    bool dctx_2cfe0_nonnull() {
        if (this->flags.zf) {
            this->reached(Branch::dctx_2cfe0_null);
            return false;
        }
        this->reached(Branch::dctx_2cfe0_nonnull);
        return true;
    }

    void set_eax_invalid_for_2cfe0() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_handle, 4);
    }

    std::uint32_t call_hash_2cfe0(std::uint32_t upd_meta) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.right(upd_meta, 0x12u, 4, false);
        gp[ecx] = this->flags.logic(gp[ecx] & 0x7ffu, 4);
        this->call(0x2cf09u, 0x2cf0eu, 0x2cfe0u, [&](State &v) { direct_child(v, 0x2cfe0u); });
        return gp[eax];
    }

    std::uint32_t prepare_449d0(std::uint32_t hash_top, std::uint32_t hdr_2c,
                                std::uint32_t gkey_44, std::uint32_t batch_idx) {
        auto &gp = this->gp;
        gp[eax] = this->flags.shift(hash_top, 0x1du, 4);
        gp[esi] = gp[eax];
        gp[ecx] = this->flags.logic(hdr_2c & 0x1fffffffu, 4);
        gp[esi] = this->flags.logic(gp[esi] | gp[ecx], 4);
        this->flags.minus(gkey_44, logic::invalid_handle, 4);
        gp[edx] = (gp[edx] & 0xffffff00u) | (this->flags.zf ? 1u : 0u);
        gp[eax] = gp[esi];
        gp[eax] = this->flags.right(gp[eax], 0xcu, 4, false);
        gp[eax] = this->flags.logic(gp[eax] & 0xffffff01u, 4);
        this->push(0x2cf30u, gp[eax]);
        gp[eax] = batch_idx;
        return gp[esi];
    }

    bool call_commit_449d0() {
        this->call(0x2cf35u, 0x2cf3au, 0x449d0u, [&](State &v) { direct_child(v, 0x449d0u); });
        this->flags.logic(this->gp[eax], 4);
        if (this->flags.zf) {
            this->reached(Branch::commit_449d0_failed_rollback);
            return false;
        }
        return true;
    }

    std::uint32_t rollback_449d0_prepare(std::uint32_t cur) {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x2cfa8u);
        gp[esi] = this->pop(0x2cfa9u);
        gp[eax] = this->flags.logic(gp[eax] | logic::invalid_handle, 4);
        gp[ecx] = this->flags.increment(cur, 4, true);
        gp[ebp] = this->pop(0x2cfaeu);
        return gp[ecx];
    }

    void finish_rollback_449d0() {
        this->gp[ebx] = this->pop(0x2cfb5u);
        this->ret(0x2cfb6u, 84u);
        this->publish(0x2cfb6u);
    }

    bool render_globals_flag_zero(std::uint32_t rflag) {
        this->flags.logic(rflag, 4);
        if (this->flags.zf) {
            this->reached(Branch::rglob_flag_zero_inc);
            return true;
        }
        this->reached(Branch::rglob_flag_nonzero_skip);
        return false;
    }

    bool header_has_bit6(std::uint32_t hdr) {
        this->flags.logic((hdr & 0xffu) & 0x40u, 1);
        if (this->flags.zf) {
            this->reached(Branch::header_bit6_clear);
            return false;
        }
        return true;
    }

    std::uint32_t call_lookup_pass_44930_second(std::uint32_t hdr, std::uint32_t batch_idx) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(hdr, 0xcu, 4, false);
        gp[eax] = this->flags.logic(gp[eax] & 0xffffff01u, 4);
        this->push(0x2cf62u, gp[eax]);
        gp[eax] = batch_idx;
        this->call(0x2cf65u, 0x2cf6au, 0x44930u, [&](State &v) { direct_child(v, 0x44930u); });
        return gp[eax];
    }

    bool extra_index_nonzero(std::uint32_t eidx, std::uint32_t rglob) {
        this->flags.logic(eidx & 0xffffu, 2);
        this->gp[edx] = rglob;
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::extra_idx_zero_skip);
            return false;
        }
        this->reached(Branch::extra_idx_call_135dc0);
        return true;
    }

    std::uint32_t call_resolve_135dc0(std::uint32_t eidx) {
        this->gp[ecx] = eidx & 0xffffu;
        this->call(0x2cf7fu, 0x2cf84u, 0x135dc0u, [&](State &v) { direct_child(v, 0x135dc0u); });
        return this->gp[eax];
    }

    bool shader_pass_nonnull(std::uint32_t spass, std::uint32_t batch_idx) {
        this->flags.logic(spass, 4);
        this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (batch_idx & 0xffffu);
        if (!this->flags.zf) {
            this->reached(Branch::shader_pass_resolved);
            return true;
        }
        this->reached(Branch::shader_pass_null_fallback);
        return false;
    }

    std::uint32_t clear_bit6_set_bit0(std::uint32_t hdr) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(hdr & 0xffffffbfu, 4);
        gp[ecx] = this->flags.logic(gp[ecx] | 1u, 4);
        return gp[ecx];
    }

    void finish_bit6_fallback() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x2cf9bu);
        gp[esi] = this->pop(0x2cf9cu);
        gp[ebp] = this->pop(0x2cf9du);
        gp[ebx] = this->pop(0x2cf9eu);
        this->ret(0x2cf9fu, 84u);
        this->publish(0x2cf9fu);
    }

    void finish_normal_set_ax(std::uint32_t batch_idx) {
        this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (batch_idx & 0xffffu);
        finish_normal_keep_ax();
    }

    void finish_normal_keep_ax() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x2cfd2u);
        gp[esi] = this->pop(0x2cfd3u);
        gp[ebp] = this->pop(0x2cfd4u);
        gp[ebx] = this->pop(0x2cfd5u);
        this->ret(0x2cfd6u, 84u);
        this->publish(0x2cfd6u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::submit_visibility_batch(memory, *this);
    }
};

template<class State, class Reference, class Direct, class Route>
bool bridge(State &s, Reference reference, Direct direct_child, Route route_child) {
    return run_owner(s, 0x2cbd0u, 0x2cfd6u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Direct, Route>{v, cursor, trace, direct_child, route_child};
        });
}

} // namespace halo2::native_render_visibility_batch_submit_detail

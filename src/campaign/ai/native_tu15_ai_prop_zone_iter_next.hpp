#pragma once
// Boundary adapter for AI prop zone-iterator advance, 20D2D0
// (native_tu15_ai_prop_zone_iter_next_systems.hpp).
// Register arg: EDX = ZoneIterator*; returns EAX (zone_index or -1); RET 0.
// Shared across source_ai_frame and source_campaign_runtime.
// HALO2_REFERENCE_AI_PROP_ZONE_ITER_NEXT=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_ZONE_ITER_NEXT=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_prop_zone_iter_next_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>
#include <utility>

namespace halo2::native_ai_prop_zone_iter_next_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_prop_zone_iter_next;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_PROP_ZONE_ITER_NEXT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_PROP_ZONE_ITER_NEXT");
    return value;
}

enum Branch : unsigned {
    already_exhausted,
    ov_count_negative,
    ov_idx_reached_end,
    ov_mode2_accept,
    ov_flag_match,
    ov_flag_miss_next,
    ov_exhaust_exit,
    sq_group_a,
    sq_group_b,
    sq_cnt_nonpositive,
    sq_idx_reached_end,
    sq_area_flag_miss,
    sq_bsp_neg_skip,
    sq_bsp_oob_skip,
    sq_zone_neg_skip,
    sq_zone_oob_skip,
    sq_mode2_accept,
    sq_flag_match,
    sq_flag_miss_next,
    sq_exhaust_exit,
    fb_zone_neg_oob,
    fb_zone_ge_cnt_oob,
    fb_next_reached_end,
    fb_mode2_accept,
    fb_flag_match,
    fb_flag_miss_next,
    fb_exhaust_exit,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI prop zone iter next"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20d2d6u, 0x20d2dau, 0x20d2e3u, 0x20d2efu, 0x20d2f6u, 0x20d2f9u, 0x20d304u, 0x20d30eu,
    0x20d320u, 0x20d327u, 0x20d32cu, 0x20d331u, 0x20d337u, 0x20d34cu, 0x20d350u, 0x20d355u,
    0x20d359u, 0x20d363u, 0x20d369u, 0x20d370u, 0x20d373u, 0x20d37du, 0x20d384u, 0x20d38cu,
    0x20d394u, 0x20d399u, 0x20d39du, 0x20d3a4u, 0x20d3acu, 0x20d3b7u, 0x20d3c4u, 0x20d3c7u,
    0x20d3d1u, 0x20d3d8u, 0x20d3ddu, 0x20d3e2u, 0x20d3ecu, 0x20d3f1u, 0x20d3f5u, 0x20d3feu,
    0x20d404u, 0x20d40du, 0x20d415u, 0x20d41eu, 0x20d427u, 0x20d435u, 0x20d43bu, 0x20d447u,
    0x20d44cu, 0x20d452u, 0x20d45bu, 0x20d462u, 0x20d467u, 0x20d472u, 0x20d47au, 0x20d482u,
    0x20d486u, 0x20d48au, 0x20d492u, 0x20d49au, 0x20d49eu, 0x20d4b0u, 0x20d4b6u, 0x20d4c1u,
    0x20d4cbu, 0x20d4d9u, 0x20d4e2u, 0x20d4e8u, 0x20d4eeu, 0x20d4f4u, 0x20d4fbu, 0x20d501u,
    0x20d506u, 0x20d50du, 0x20d515u, 0x20d520u, 0x20d524u, 0x20d52cu, 0x20d52fu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}
inline std::uint32_t sextend8(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int8_t(raw & 0xffu)));
}

template<class State>
struct Adapter : Port<State> {
    bool sq_is_group_b{false};

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace)
        : Port<State>(state, cursor, trace, {}) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case iter_prop_idx_load:
        case ov_prop_ptr_reload:
        case ov_exhaust_res_load:
        case ov_hit_local_reload:
        case sq_exhaust_res_load:
        case shared_hit_local_reload:
        case fb_scen_load:
        case fb_exhaust_res_load:
        case final_res_load:
            gp[eax] = value;
            break;
        case props_array_load:
        case prop_override_handle_load:
        case fb_scen_bsps_load:
            gp[esi] = value;
            break;
        case props_data_load:
        case sq_areas_a_load:
        case sq_areas_b_load:
        case sq_cnt_ptr_reload:
        case sq_scen_load:
            gp[edi] = value;
            break;
        case prop_override_cnt_check_load:
        case sq_trig_init_load:
        case sq_trig_loop_load:
        case sq_area_type_load:
        case fb_mode2_load:
            gp[ecx] = (gp[ecx] & 0xffffff00u) | (value & 0xffu);
            break;
        case ov_next_idx_load:
            gp[esi] = (gp[esi] & 0xffff0000u) | (value & 0xffffu);
            break;
        case ov_bsp_entry_load:
        case sq_area_zone_load:
        case fb_next_idx_load:
            gp[edi] = (gp[edi] & 0xffff0000u) | (value & 0xffffu);
            break;
        case ov_zone_entry_load:
            gp[ebp] = (gp[ebp] & 0xffff0000u) | (value & 0xffffu);
            break;
        case ov_scen_load:
        case ov_zone_flags_load:
        case sq_bsp_zones_load:
        case sq_zone_flags_load:
        case fb_scen_bsps_reload:
        case fb_zone_flags_load:
            gp[ecx] = value;
            break;
        case ov_scen_bsps_load:
        case sq_cnt_val_load:
        case fb_iter_bsp_load:
            gp[ebx] = value;
            break;
        case ov_cnt_cmp_load:
            gp[ebx] = (gp[ebx] & 0xffff0000u) | (sextend8(value) & 0xffffu);
            break;
        case ov_mode2_load:
        case ov_mode1_load:
            gp[ebx] = (gp[ebx] & 0xffffff00u) | (value & 0xffu);
            break;
        case sq_ptr_load:
        case fb_bsp_zone_cnt_load:
        case fb_bsp_zones_load:
            gp[ebp] = value;
            break;
        case sq_next_idx_load:
            gp[ecx] = (gp[ecx] & 0xffff0000u) | (value & 0xffffu);
            break;
        case sq_area_flags_load:
            gp[ecx] = sextend16(value);
            break;
        case sq_area_bsp_load:
            gp[ebx] = (gp[ebx] & 0xffff0000u) | (value & 0xffffu);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t iter_ptr() const { return this->gp[edx]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t ebp_val() const { return this->gp[ebp]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }
    std::uint32_t sextend_area_flags(std::uint32_t) const { return this->gp[ecx]; }

    void open_frame_and_init_minus1() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::frame_size, 4);
        gp[ecx] = this->flags.logic(gp[ecx] | logic::invalid_handle, 4);
    }

    void cmp_next_minus1(std::uint32_t next_i) {
        this->flags.minus(next_i & 0xffffu, this->gp[ecx] & 0xffffu, 2);
    }

    bool already_exhausted() {
        if (this->flags.zf) {
            this->reached(Branch::already_exhausted);
            return true;
        }
        return false;
    }

    void finish_no_pops() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::frame_size, 4);
        this->ret(0x20d536u, 0u);
        this->publish(0x20d536u);
    }

    std::uint32_t scale_prop_and_save_3() {
        auto &gp = this->gp;
        gp[eax] = this->flags.product(gp[eax], logic::prop_stride);
        this->push(0x20d2ecu, gp[ebx]);
        this->push(0x20d2edu, gp[ebp]);
        this->push(0x20d2eeu, gp[esi]);
        return gp[eax];
    }

    void save_edi() { this->push(0x20d2f5u, this->gp[edi]); }

    std::uint32_t add_prop_base_and_cmp_ov(std::uint32_t poff, std::uint32_t pdata, std::uint32_t ov) {
        auto &gp = this->gp;
        gp[eax] = this->flags.plus(poff, pdata, 4);
        this->flags.minus(ov, gp[ecx], 4);
        return gp[eax];
    }

    bool has_override_handle() const { return !this->flags.zf; }

    bool override_count_nonneg(std::uint32_t cnt) {
        this->flags.logic(cnt & 0xffu, 1);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::ov_count_negative);
            return false;
        }
        return true;
    }

    void restore_4() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20d528u);
        gp[esi] = this->pop(0x20d529u);
        gp[ebp] = this->pop(0x20d52au);
        gp[ebx] = this->pop(0x20d52bu);
    }

    std::uint32_t sextend_ov_idx(std::uint32_t idx) {
        this->gp[ecx] = sextend16(idx);
        return this->gp[ecx];
    }

    std::pair<std::uint32_t, std::uint32_t> scale_ov_bsp_zone(std::uint32_t b_i, std::uint32_t z_i) {
        auto &gp = this->gp;
        gp[eax] = b_i & 0xffffu;
        gp[ecx] = sextend16(z_i);
        gp[eax] = this->flags.product(gp[eax], logic::bsp_entry_stride);
        gp[ecx] = this->flags.product(gp[ecx], logic::zone_stride);
        return {gp[eax], gp[ecx]};
    }

    std::uint32_t add_ov_zone_base(std::uint32_t z_off, std::uint32_t zones) {
        this->gp[ecx] = this->flags.plus(z_off, zones, 4);
        return this->gp[ecx];
    }

    std::uint32_t inc_ov_idx(std::uint32_t) {
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        return this->gp[esi] & 0xffffu;
    }

    std::uint32_t sextend_ov_cnt(std::uint32_t) const { return this->gp[ebx] & 0xffffu; }

    bool ov_idx_reached_end(std::uint32_t next_idx, std::uint32_t cnt_s) {
        this->flags.minus(next_idx & 0xffffu, cnt_s & 0xffffu, 2);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::ov_idx_reached_end);
            return true;
        }
        return false;
    }

    bool ov_mode2_accept(std::uint32_t m2) {
        this->flags.logic(m2 & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::ov_mode2_accept);
            return true;
        }
        return false;
    }

    bool ov_zone_flag_matches(std::uint32_t zfl, std::uint32_t m1) {
        this->gp[ecx] = this->flags.logic(zfl & 1u, 4);
        this->flags.minus(this->gp[ecx] & 0xffu, m1 & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::ov_flag_match);
            return true;
        }
        this->reached(Branch::ov_flag_miss_next);
        return false;
    }

    void pop_edi_for_ov_hit() { this->gp[edi] = this->pop(0x20d398u); }

    void pop_3_for_ov_hit() {
        this->gp[esi] = this->pop(0x20d3a1u);
        this->gp[ebp] = this->pop(0x20d3a2u);
        this->gp[ebx] = this->pop(0x20d3a3u);
    }

    void finish_ov_hit() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::frame_size, 4);
        this->ret(0x20d3abu, 0u);
        this->publish(0x20d3abu);
    }

    bool ov_loop_continue(std::uint32_t rem) {
        this->flags.minus(rem & 0xffffu, logic::invalid_index16, 2);
        if (!this->flags.zf) return true;
        this->reached(Branch::ov_exhaust_exit);
        return false;
    }

    void restore_4_ov_exhaust() {
        this->gp[edi] = this->pop(0x20d388u);
        this->gp[esi] = this->pop(0x20d389u);
        this->gp[ebp] = this->pop(0x20d38au);
        this->gp[ebx] = this->pop(0x20d38bu);
    }

    void finish_ov_exhaust() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::frame_size, 4);
        this->ret(0x20d393u, 0u);
        this->publish(0x20d393u);
    }

    bool has_squad_ptr(std::uint32_t sq) {
        this->flags.logic(sq, 4);
        return !this->flags.zf;
    }

    std::uint32_t select_sq_cnt_ptr(std::uint32_t trig, std::uint32_t sq) {
        this->flags.logic(trig & 0xffu, 1);
        this->gp[ecx] = sq + offsetof(logic::SquadRecord, group_b_count);
        if (this->flags.zf) {
            this->reached(Branch::sq_group_a);
            this->gp[ecx] = sq + offsetof(logic::SquadRecord, group_a_count);
        } else {
            this->reached(Branch::sq_group_b);
        }
        return this->gp[ecx];
    }

    void cmp_sq_cnt_zero(std::uint32_t cnt) { this->flags.minus(cnt, 0u, 4); }

    bool sq_cnt_positive() {
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::sq_cnt_nonpositive);
            return false;
        }
        return true;
    }

    bool sq_use_group_a(std::uint32_t trig) {
        this->flags.logic(trig & 0xffu, 1);
        sq_is_group_b = !this->flags.zf;
        return this->flags.zf;
    }

    void sq_clear_ecx_if_group_b() {
        if (sq_is_group_b) {
            this->gp[ecx] = this->flags.logic(0u, 4);
        }
    }

    std::uint32_t compute_area_ptr(std::uint32_t areas, std::uint32_t idx) {
        this->gp[esi] = sextend16(idx);
        this->gp[esi] = areas + this->gp[esi] * 8u;
        return this->gp[esi];
    }

    std::uint32_t inc_sq_idx(std::uint32_t) {
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
        return this->gp[ecx] & 0xffffu;
    }

    bool sq_idx_reached_end(std::uint32_t next_i, std::uint32_t cur_cnt) {
        this->gp[ecx] = sextend16(next_i);
        this->flags.minus(this->gp[ecx], cur_cnt, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::sq_idx_reached_end);
            return true;
        }
        return false;
    }

    std::uint32_t shift_area_type_bit(std::uint32_t atype) {
        this->gp[edi] = 1u;
        this->gp[edi] = this->flags.shift(this->gp[edi], atype & 0xffu, 4);
        return this->gp[edi];
    }

    bool sq_area_flag_matches(std::uint32_t af, std::uint32_t mask) {
        this->flags.logic(af & mask, 4);
        if (this->flags.zf) {
            this->reached(Branch::sq_area_flag_miss);
            return false;
        }
        return true;
    }

    bool sq_bsp_nonneg(std::uint32_t b_i) {
        this->flags.logic(b_i & 0xffffu, 2);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::sq_bsp_neg_skip);
            return false;
        }
        return true;
    }

    bool sq_bsp_in_bounds(std::uint32_t b_i, std::uint32_t b_cnt) {
        this->gp[ecx] = sextend16(b_i);
        this->flags.minus(this->gp[ecx], b_cnt, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::sq_bsp_oob_skip);
            return false;
        }
        return true;
    }

    std::uint32_t scale_sq_bsp(std::uint32_t b_i) {
        this->gp[ecx] = b_i & 0xffffu;
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::bsp_entry_stride);
        return this->gp[ecx];
    }

    std::uint32_t add_sq_bsp_base(std::uint32_t b_off, std::uint32_t bsps) {
        this->gp[ecx] = this->flags.plus(b_off, bsps, 4);
        return this->gp[ecx];
    }

    bool sq_zone_nonneg(std::uint32_t z_i) {
        this->flags.logic(z_i & 0xffffu, 2);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::sq_zone_neg_skip);
            return false;
        }
        return true;
    }

    bool sq_zone_in_bounds(std::uint32_t z_i, std::uint32_t z_cnt) {
        this->gp[esi] = sextend16(z_i);
        this->flags.minus(this->gp[esi], z_cnt, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::sq_zone_oob_skip);
            return false;
        }
        return true;
    }

    bool sq_mode2_accept(std::uint32_t m2) {
        this->flags.minus(m2 & 0xffu, 0u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::sq_mode2_accept);
            return true;
        }
        return false;
    }

    std::uint32_t scale_sq_zone() {
        this->gp[esi] = this->flags.product(this->gp[esi], logic::zone_stride);
        return this->gp[esi];
    }

    bool sq_zone_flag_matches(std::uint32_t zfl, std::uint32_t m1) {
        this->gp[ecx] = this->flags.logic(zfl & 1u, 4);
        this->flags.minus(this->gp[ecx] & 0xffu, m1 & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::sq_flag_match);
            return true;
        }
        this->reached(Branch::sq_flag_miss_next);
        return false;
    }

    bool sq_loop_continue(std::uint32_t rem) {
        this->flags.minus(rem & 0xffffu, logic::invalid_index16, 2);
        if (!this->flags.zf) return true;
        this->reached(Branch::sq_exhaust_exit);
        return false;
    }

    void restore_4_sq_exhaust() {
        this->gp[edi] = this->pop(0x20d476u);
        this->gp[esi] = this->pop(0x20d477u);
        this->gp[ebp] = this->pop(0x20d478u);
        this->gp[ebx] = this->pop(0x20d479u);
    }

    void finish_sq_exhaust() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::frame_size, 4);
        this->ret(0x20d481u, 0u);
        this->publish(0x20d481u);
    }

    void restore_4_shared_hit() {
        this->gp[edi] = this->pop(0x20d48eu);
        this->gp[esi] = this->pop(0x20d48fu);
        this->gp[ebp] = this->pop(0x20d490u);
        this->gp[ebx] = this->pop(0x20d491u);
    }

    void finish_shared_hit() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::frame_size, 4);
        this->ret(0x20d499u, 0u);
        this->publish(0x20d499u);
    }

    std::uint32_t scale_fb_bsp(std::uint32_t fb_bsp) {
        this->gp[ebx] = this->flags.product(fb_bsp, logic::bsp_entry_stride);
        return this->gp[ebx];
    }

    std::uint32_t add_fb_bsp_base(std::uint32_t bsps, std::uint32_t b_off) {
        this->gp[esi] = this->flags.plus(bsps, b_off, 4);
        return this->gp[esi];
    }

    bool fb_zone_nonneg(std::uint32_t z_i) {
        this->flags.logic(z_i & 0xffffu, 2);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::fb_zone_neg_oob);
            return false;
        }
        return true;
    }

    bool fb_zone_lt_count(std::uint32_t z_i, std::uint32_t z_cnt) {
        this->gp[ecx] = sextend16(z_i);
        this->flags.minus(this->gp[ecx], z_cnt, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::fb_zone_ge_cnt_oob);
            return false;
        }
        return true;
    }

    void set_ecx_minus1_fb_oob() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::invalid_handle, 4);
    }

    std::pair<std::uint32_t, std::uint32_t> compute_fb_zone_and_next(std::uint32_t zones, std::uint32_t) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.product(gp[ecx], logic::zone_stride);
        gp[esi] = gp[edi] + 1u;
        gp[ecx] = this->flags.plus(gp[ecx], zones, 4);
        return {gp[ecx], gp[esi] & 0xffffu};
    }

    std::uint32_t sextend_fb_next_and_save_zone(std::uint32_t next_i, std::uint32_t zone_ptr) {
        this->gp[esi] = sextend16(next_i);
        this->gp[ebp] = zone_ptr;
        return this->gp[esi];
    }

    bool fb_next_reached_end(std::uint32_t next_s, std::uint32_t z_cnt) {
        this->flags.minus(next_s, z_cnt, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::fb_next_reached_end);
            return true;
        }
        return false;
    }

    bool fb_mode2_accept(std::uint32_t m2) {
        this->flags.logic(m2 & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::fb_mode2_accept);
            return true;
        }
        return false;
    }

    bool fb_zone_flag_matches(std::uint32_t zfl, std::uint32_t m1) {
        this->gp[ecx] = this->flags.logic(zfl & 1u, 4);
        this->flags.minus(this->gp[ecx] & 0xffu, m1 & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::fb_flag_match);
            return true;
        }
        this->reached(Branch::fb_flag_miss_next);
        return false;
    }

    bool fb_loop_continue(std::uint32_t rem) {
        this->flags.minus(rem & 0xffffu, logic::invalid_index16, 2);
        if (!this->flags.zf) return true;
        this->reached(Branch::fb_exhaust_exit);
        return false;
    }

    void fb_reset_ecx_minus1() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::invalid_handle, 4);
    }

    void restore_4_fb_exhaust() {
        this->gp[edi] = this->pop(0x20d511u);
        this->gp[esi] = this->pop(0x20d512u);
        this->gp[ebp] = this->pop(0x20d513u);
        this->gp[ebx] = this->pop(0x20d514u);
    }

    void finish_fb_exhaust() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::frame_size, 4);
        this->ret(0x20d51cu, 0u);
        this->publish(0x20d51cu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::advance_prop_zone_iterator(memory, *this);
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x20d2d0u, 0x20d536u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State>{v, cursor, trace};
        });
}

} // namespace halo2::native_ai_prop_zone_iter_next_detail

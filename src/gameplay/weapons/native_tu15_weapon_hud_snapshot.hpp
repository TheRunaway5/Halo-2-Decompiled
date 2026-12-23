#pragma once
// Boundary adapter for weapon HUD telemetry snapshot builder, 1055F0
// (native_tu15_weapon_hud_snapshot_systems.hpp).
// ABI: stdcall (weapon_datum, WeaponHudStateLayout*) -> void (RET 8).
// Dispatches 0x1059C0, 0x10B330, 0xBCDF0, 0xBAD60.
// HALO2_REFERENCE_WEAPON_HUD_SNAPSHOT=1 restores the translated body.
// HALO2_VERIFY_WEAPON_HUD_SNAPSHOT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/weapons/native_tu15_weapon_hud_snapshot_systems.hpp"
#include "physics/runtime/native_tu15_frame_hud_reserve.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_weapon_hud_snapshot_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_weapon_hud_snapshot;
using Access = logic::weapon_hud_snapshot::Access;
using Outcome = logic::weapon_hud_snapshot::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WEAPON_HUD_SNAPSHOT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WEAPON_HUD_SNAPSHOT"); return v; }
enum Branch : unsigned {
    no_mags_no_tracking,
    mags_populated_only,
    tracking_acquire_ready,
    tracking_locking_with_marker,
    tracking_locked_on,
    secondary_charge_ready,
    backward_zero_fill,
    branch_count,
};
static_assert(unsigned(Outcome::backward_zero_fill) == Branch::backward_zero_fill);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Weapon HUD snapshot"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1055f6u, 0x105604u, 0x10560fu, 0x105614u, 0x105617u, 0x10561fu, 0x105623u, 0x10562eu,
    0x10563cu, 0x10563eu, 0x105644u, 0x105647u, 0x10564du, 0x105650u, 0x10565bu, 0x105663u,
    0x105668u, 0x105672u, 0x105675u, 0x105680u, 0x105683u, 0x10568au, 0x10568eu, 0x105698u,
    0x10569cu, 0x1056a0u, 0x1056a4u, 0x1056b0u, 0x1056b6u, 0x1056bcu, 0x1056c6u, 0x1056cau,
    0x1056d3u, 0x1056ddu, 0x1056ebu, 0x1056f2u, 0x1056f6u, 0x1056ffu, 0x10570au, 0x10570du,
    0x105713u, 0x105716u, 0x10571au, 0x105726u, 0x10572bu, 0x105732u, 0x105739u, 0x105742u,
    0x105746u, 0x10574au, 0x10574eu, 0x105753u, 0x105757u, 0x10575bu, 0x105761u, 0x105770u,
    0x105774u, 0x105782u, 0x105788u, 0x105793u, 0x1057a1u, 0x1057abu, 0x1057c9u, 0x1057deu,
    0x1057feu, 0x10580du, 0x10580fu, 0x10581du, 0x105821u, 0x105833u, 0x105839u, 0x105843u,
    0x105849u, 0x10585fu, 0x105863u, 0x105869u, 0x105870u, 0x10587au, 0x10587cu, 0x105883u,
    0x105886u, 0x105889u, 0x105892u, 0x105898u, 0x1058a0u, 0x1058a8u, 0x1058aeu, 0x1058b2u,
    0x1058b6u, 0x1058bcu, 0x1058c0u, 0x1058cfu, 0x1058dbu, 0x1058e2u, 0x1058e6u, 0x1058ecu,
    0x1058efu, 0x1058f3u, 0x1058f5u, 0x105904u, 0x105908u, 0x105912u, 0x105918u, 0x105927u,
    0x10592du, 0x105934u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::charged_ready_write) + 1u);

inline std::uint32_t widen8(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(raw & 0xffu)));
}
inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }
inline __m128 ordered_mul_ss(__m128 a, __m128 b) { return halo2::native_tu15_leaves::ordered_mul_ss(a, b); }

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &dc)
        : Port<State>(s, c, t, {}), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void dispatch_call(std::uint32_t target, std::uint32_t site, std::uint32_t next) {
        this->push(site, next);
        this->enter(target, [&](State &st) { dispatch_child(st, target, site, false); });
    }

    void sub_stack() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    void mask_datum_push_ebx_ebp(std::uint32_t datum) {
        this->gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        this->push(0x105602u, this->gp[ebx]);
        this->push(0x105603u, this->gp[ebp]);
    }

    std::uint32_t push_esi_triple(std::uint32_t) {
        this->push(0x10560bu, this->gp[esi]);
        this->gp[esi] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[esi];
    }

    std::uint32_t shift_triple(std::uint32_t triple) {
        this->gp[esi] = this->flags.shift(triple, 2u, 4);
        return this->gp[esi];
    }

    std::uint32_t compute_tag_off_edx(std::uint32_t tag) {
        this->gp[edx] = this->flags.logic(tag & 0xffffu, 4);
        this->gp[edx] = this->flags.shift(this->gp[edx], 4u, 4);
        return this->gp[edx];
    }

    std::uint32_t begin_hud_zero(std::uint32_t out_state) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        this->push(0x105634u, gp[edi]);
        gp[ecx] = logic::hud_state_dwords;
        gp[edi] = out_state;
        return out_state;
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    std::uint32_t compute_charge_fraction(std::uint32_t chg_b, std::uint32_t scale_bits) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(chg_b & 0xffu));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(scale_bits));
        return bits(this->s.xmm[0]);
    }

    std::uint32_t bit1_eax(std::uint32_t v) {
        auto &gp = this->gp;
        set_low_byte(gp[eax], this->flags.right(v & 0xffu, 1u, 1, false));
        set_low_byte(gp[eax], this->flags.logic((gp[eax] & 0xffu) & 1u, 1));
        return gp[eax] & 0xffu;
    }

    std::uint32_t bit1_ecx(std::uint32_t v) {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], this->flags.right(v & 0xffu, 1u, 1, false));
        set_low_byte(gp[ecx], this->flags.logic((gp[ecx] & 0xffu) & 1u, 1));
        return gp[ecx] & 0xffu;
    }

    bool test_mag_count_positive(std::uint32_t cnt) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.minus(cnt, this->gp[eax], 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    std::uint32_t compute_mag_def(std::uint32_t mag_idx, std::uint32_t mag_data) {
        auto &gp = this->gp;
        gp[edi] = mag_idx;
        gp[edi] = this->flags.product(gp[edi], logic::mag_def_stride);
        gp[edi] = this->flags.plus(gp[edi], mag_data, 4);
        return gp[edi];
    }

    std::uint32_t shift_mag_slot(std::uint32_t mag_idx) {
        this->gp[ecx] = this->flags.shift(mag_idx, 4u, 4);
        return this->gp[ecx];
    }

    bool test_mag_state_positive(std::uint32_t st_raw) {
        const std::uint32_t w = widen16(st_raw);
        this->flags.logic(w & w, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    bool test_mag_state_le_max(std::uint32_t st_raw) {
        this->flags.minus(widen16(st_raw), logic::max_valid_mag_state, 4);
        set_low_byte(this->gp[edx], 1u);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }

    std::uint32_t compute_mag_row5(std::uint32_t mag_idx) {
        this->gp[esi] = mag_idx + mag_idx * 4u;
        return this->gp[esi];
    }

    bool cmp_mag_state_zero(std::uint32_t st_raw) {
        this->flags.minus(st_raw & 0xffffu, 0u, 2);
        return this->flags.zf;
    }

    std::uint32_t compute_mag_row_ptr(std::uint32_t out_state, std::uint32_t row_off, bool st_zero) {
        this->gp[esi] = out_state + row_off * 2u;
        set_low_byte(this->gp[edx], st_zero ? 1u : 0u);
        return this->gp[esi];
    }

    std::uint32_t compute_mag_loaded_off(std::uint32_t mag_idx) {
        this->gp[ebx] = 0x14u + mag_idx + mag_idx * 4u;
        return this->gp[ebx];
    }

    void push_ammo_args(std::uint32_t w_arg) {
        this->push(0x105736u, 0u);
        this->push(0x105738u, w_arg);
    }

    std::uint32_t call_magazine_ammo_query() {
        static_assert(logic::magazine_ammo_query_target == native_frame_hud_reserve::target);
        native_frame_hud_reserve::query(*this, dispatch_child);
        return this->gp[eax] & 0xffffu;
    }

    std::uint32_t inc_mag_idx(std::uint32_t cur_i) {
        this->gp[eax] = this->flags.increment(cur_i, 4, false);
        return this->gp[eax];
    }

    bool more_mags(std::uint32_t next_i, std::uint32_t cnt) {
        this->gp[eax] = widen16(next_i);
        this->flags.minus(this->gp[eax], cnt, 4);
        return this->flags.sf != this->flags.of;
    }

    bool test_positive(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    bool eq16(std::uint32_t v, std::uint32_t imm) {
        this->flags.minus(v & 0xffffu, imm & 0xffffu, 2);
        return this->flags.zf;
    }

    bool gt16_zero(std::uint32_t v) {
        this->flags.minus(v & 0xffffu, 0u, 2);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    bool byte_is_zero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return this->flags.zf;
    }

    bool call_tracking_acquire(std::uint32_t w_arg) {
        auto &gp = this->gp;
        gp[eax] = w_arg;
        gp[ecx] = gp[esp] + 0x13u;
        this->push(0x1057b6u, gp[ecx]);
        gp[edx] = gp[esp] + 0x20u;
        this->push(0x1057bbu, gp[edx]);
        dispatch_call(logic::tracking_acquire_target, 0x1057bcu, 0x1057c1u);
        this->flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }

    bool is_lock_state_5_or_6(std::uint32_t b) {
        this->flags.minus(b & 0xffu, 5u, 1);
        if (this->flags.zf) return true;
        this->flags.minus(b & 0xffu, 6u, 1);
        return this->flags.zf;
    }

    bool neq32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return !this->flags.zf;
    }

    bool neq8(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a & 0xffu, b & 0xffu, 1);
        return !this->flags.zf;
    }

    bool eq8(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a & 0xffu, b & 0xffu, 1);
        return this->flags.zf;
    }

    std::uint32_t call_try_get_object(std::uint32_t lock_tgt) {
        this->push(0x1057edu, logic::invalid_datum);
        this->gp[eax] = lock_tgt;
        dispatch_call(logic::object_try_get_target, 0x1057f1u, 0x1057f6u);
        return this->gp[eax];
    }

    bool test_nonnull(std::uint32_t p) {
        this->flags.logic(p & p, 4);
        return !this->flags.zf;
    }

    std::uint32_t compute_tag_off_eax(std::uint32_t tag) {
        this->gp[eax] = this->flags.logic(tag & 0xffffu, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }

    std::uint32_t compute_tag_off_eax_test_node(std::uint32_t m_tag, std::uint32_t node_b) {
        this->gp[eax] = this->flags.logic(m_tag & 0xffffu, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        this->flags.logic((node_b & 0xffu) & (node_b & 0xffu), 1);
        return this->gp[eax];
    }

    bool node_nonnegative() const { return this->flags.sf == this->flags.of; }

    std::uint32_t widen8_ecx(std::uint32_t node_b) {
        this->gp[ecx] = widen8(node_b);
        return this->gp[ecx];
    }

    bool signed_lt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t mul_node_stride(std::uint32_t node_i) {
        this->gp[ecx] = this->flags.product(node_i, logic::model_node_stride);
        return this->gp[ecx];
    }

    std::uint32_t call_marker_query(std::uint32_t lock_tgt, std::uint32_t n_name) {
        auto &gp = this->gp;
        this->push(0x10584cu, 1u);
        this->push(0x10584eu, n_name);
        this->push(0x10584fu, lock_tgt);
        set_low_byte(gp[ecx], this->flags.logic((gp[ecx] & 0xffu) ^ (gp[ecx] & 0xffu), 1));
        gp[ebx] = gp[esp] + 0x30u;
        dispatch_call(logic::object_marker_query_target, 0x105856u, 0x10585bu);
        return gp[eax] & 0xffffu;
    }

    void set_eax_lock_pos(std::uint32_t out_state) { this->gp[eax] = out_state + 0x18u; }

    std::uint32_t scale_tps(std::uint32_t tps_raw, std::uint32_t scale_bits) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(widen16(tps_raw)));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(scale_bits));
        return bits(this->s.xmm[0]);
    }

    std::uint32_t x87_spill_int(std::uint32_t flt_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(flt_bits)));
        this->s.fp.status &= ~0x200u;
        const std::uint32_t out = physics_contact_runtime_detail::integer_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }

    std::uint32_t compute_lock_progress(std::uint32_t max_t, std::uint32_t cur_t_raw, std::uint32_t one_bits) {
        auto &x = this->s.xmm;
        x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(max_t));
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(widen16(cur_t_raw)));
        x[0] = _mm_div_ss(x[0], x[1]);
        x[1] = scalar(one_bits);
        x[1] = _mm_sub_ss(x[1], x[0]);
        return bits(x[1]);
    }

    std::uint32_t compute_tag_off_ecx(std::uint32_t tag) {
        this->gp[ecx] = this->flags.logic(tag & 0xffffu, 4);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 4u, 4);
        return this->gp[ecx];
    }

    bool check_charge_barrel_state(std::uint32_t f_bst) {
        this->gp[ecx] = logic::charge_barrel_type;
        this->flags.minus(f_bst & 0xffu, this->gp[ecx] & 0xffu, 1);
        return this->flags.zf;
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x105938u);
        gp[esi] = this->pop(0x105939u);
        gp[ebp] = this->pop(0x10593au);
        gp[ebx] = this->pop(0x10593bu);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x105942u, logic::stack_cleanup_bytes);
        this->publish(0x105942u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case weapon_datum_arg_read:
        case objects_array_read:
        case tag_instances_read:
        case age_read:
        case trigger_count_a_read:
        case trigger_data_a_read:
        case weapon_datum_track_read:
        case target_tag_read:
        case target_def_ptr_read:
        case target_model_tag_read:
        case model_def_ptr_read:
        case local_mag_idx_read:
        case final_objects_data_read:
        case final_weap_def_read:
        case final_trigger_data_read:
            gp[eax] = v;
            break;
        case out_state_arg_read:
            gp[ebp] = v;
            break;
        case objects_data_read:
        case heat_read:
        case mag_count_dword_read:
        case weapon_datum_mag_arg_read:
        case mag_count_loop_read:
        case model_node_name_read:
        case marker_x_read:
        case marker_z_read:
        case final_weap_tag_read:
        case final_trigger_count_read:
            gp[ecx] = v;
            break;
        case charge_byte_read:
            gp[ecx] = v & 0xffu;
            break;
        case weapon_obj_ptr_read:
        case local_entry_off_b_read:
        case local_weap_obj_reload:
        case local_weap_obj_marker_read:
            gp[ebx] = v;
            break;
        case weapon_tag_datum_read:
        case weapon_def_ptr_read:
        case loop_objects_array_a_read:
        case loop_objects_data_a_read:
        case loop_weap_obj_a_read:
        case loop_objects_array_b_read:
        case loop_objects_data_b_read:
        case loop_weap_obj_b_read:
        case local_weap_def_reload:
        case target_tags_ptr_read:
        case model_node_count_read:
        case model_node_data_read:
        case marker_y_read:
        case game_time_globals_read:
        case final_objects_array_read:
        case final_tags_ptr_read:
            gp[edx] = v;
            break;
        case flags_16c_read:
        case barrel_state_a_read:
            set_low_byte(gp[eax], v);
            break;
        case flags_16e_read:
        case lock_node_read:
            set_low_byte(gp[ecx], v);
            break;
        case mag_count_word_read:
            gp[eax] = (gp[eax] & 0xffff0000u) | (v & 0xffffu);
            break;
        case mag_loaded_read:
            gp[ecx] = (gp[ecx] & 0xffff0000u) | (v & 0xffffu);
            break;
        case mag_def_rounds_read:
        case mag_def_cap_read:
            gp[edx] = (gp[edx] & 0xffff0000u) | (v & 0xffffu);
            break;
        case local_flag_reload:
        case final_barrel_state_read:
            set_low_byte(gp[edx], v);
            break;
        case mag_data_read:
        case local_entry_off_a_read:
        case local_entry_off_after_loop_read:
        case local_entry_off_marker_read:
        case final_weap_obj_read:
            gp[esi] = v;
            break;
        case mag_state_a_read:
            gp[edx] = widen16(v);
            break;
        case lock_target_read:
            gp[edi] = v;
            break;
        case ticks_per_sec_read:
            gp[eax] = widen16(v);
            break;
        case lock_ticks_read:
            gp[ecx] = widen16(v);
            break;
        case local_lock_int_cvtsi:
            this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], static_cast<std::int32_t>(v));
            break;
        case unit_one_lock_read:
            this->s.xmm[1] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::weapon_hud_snapshot::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x1055f0u, 0x105942u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_child);
        });
}
} // namespace halo2::native_weapon_hud_snapshot_detail

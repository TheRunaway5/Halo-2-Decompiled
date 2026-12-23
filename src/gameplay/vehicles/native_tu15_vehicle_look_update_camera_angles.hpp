#pragma once
// Boundary adapter for vehicle camera look yaw/pitch update, 18A300
// (native_tu15_vehicle_look_update_camera_angles_systems.hpp).
// ABI: EAX=player_idx, stack (delta_yaw, delta_pitch), RET 8.
#include "gameplay/vehicles/native_tu15_vehicle_look_update_camera_angles_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cmath>
#include <cstring>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_vehicle_look_update_camera_angles_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_vehicle_look_update_camera_angles;
using Access = logic::vehicle_look_update_camera_angles::Access;
using Outcome = logic::vehicle_look_update_camera_angles::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VEHICLE_LOOK_UPDATE_CAMERA_ANGLES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VEHICLE_LOOK_UPDATE_CAMERA_ANGLES"); return v; }
enum Branch : unsigned { unseated, seated_no_yaw_clamp, seated_yaw_clamped_or_auto, seated_full_auto_level, branch_count };
static_assert(unsigned(Outcome::seated_full_auto_level) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vehicle look update camera angles"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x18a306u, 0x18a30cu, 0x18a323u, 0x18a329u, 0x18a32fu, 0x18a335u, 0x18a341u, 0x18a345u,
    0x18a350u, 0x18a355u, 0x18a35eu, 0x18a367u, 0x18a370u, 0x18a37bu, 0x18a37fu, 0x18a38cu,
    0x18a390u, 0x18a392u, 0x18a3a0u, 0x18a3aeu, 0x18a3b4u, 0x18a3c8u, 0x18a3ddu, 0x18a3efu,
    0x18a3f6u, 0x18a3fdu, 0x18a407u, 0x18a40fu, 0x18a417u, 0x18a41fu, 0x18a423u, 0x18a454u,
    0x18a45cu, 0x18a462u, 0x18a46eu, 0x18a47du, 0x18a483u, 0x18a48fu, 0x18a49bu, 0x18a4aau,
    0x18a4b3u, 0x18a4c4u, 0x18a4deu, 0x18a4e7u, 0x18a4f7u, 0x18a4feu, 0x18a505u, 0x18a514u,
    0x18a51du, 0x18a523u, 0x18a53fu, 0x18a544u, 0x18a560u, 0x18a565u, 0x18a571u, 0x18a575u,
    0x18a57au, 0x18a587u, 0x18a58au, 0x18a595u, 0x18a59du, 0x18a5afu, 0x18a5b5u, 0x18a5bau,
    0x18a5c0u, 0x18a5c5u, 0x18a5d1u, 0x18a5d9u, 0x18a5e2u, 0x18a5e8u, 0x18a5fau, 0x18a604u,
    0x18a60au, 0x18a612u, 0x18a61eu, 0x18a62au, 0x18a634u, 0x18a63au, 0x18a644u, 0x18a64au,
    0x18a654u, 0x18a660u, 0x18a668u, 0x18a671u, 0x18a67bu, 0x18a688u, 0x18a68eu, 0x18a699u,
    0x18a6a6u, 0x18a6b5u, 0x18a6c0u, 0x18a6c3u, 0x18a6c9u, 0x18a6d0u, 0x18a6dbu, 0x18a6e1u,
    0x18a6e5u, 0x18a6ebu, 0x18a6f1u, 0x18a70fu, 0x18a712u, 0x18a718u, 0x18a71eu, 0x18a724u,
    0x18a72eu, 0x18a732u, 0x18a737u, 0x18a73du, 0x18a759u, 0x18a75eu, 0x18a763u, 0x18a769u,
    0x18a771u, 0x18a77cu, 0x18a793u, 0x18a79fu, 0x18a7a5u, 0x18a7adu, 0x18a7c5u, 0x18a7cdu,
    0x18a7d5u, 0x18a7dau, 0x18a7e3u, 0x18a7eeu, 0x18a7f8u, 0x18a809u, 0x18a812u, 0x18a81au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::look_pitch_clamp_hi_w) + 1u);

template<class Adapter>
struct Memory64 : Memory<Adapter> {
    explicit Memory64(Adapter &a) : Memory<Adapter>(a) {}
    std::uint64_t read64_bits(Access a, std::uint32_t addr) {
        const __m128 raw = this->b.read_half(sites[unsigned(a)], addr, _mm_setzero_ps(), 0);
        std::uint64_t bits = 0u;
        std::memcpy(&bits, &raw, 8);
        return bits;
    }
};

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm2_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])); }
    std::uint32_t xmm3_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[3])); }
    std::uint32_t xmm5_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[5])); }
    std::uint32_t xmm6_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[6])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::look_table_ptr_r: case Access::globals_config_ptr_r:
        case Access::seat_veh_handle_r: case Access::local_cfg_ptr_r:
            this->gp[edx] = v; break;
        case Access::globals_ptr_r: case Access::seat_node_index_r:
        case Access::seat_params_ptr_r: case Access::time_globals_ptr_r:
            this->gp[ecx] = v; break;
        case Access::seat_index_1_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu); break;
        case Access::obj_hdr_ptr_r:
            this->gp[ebp] = v; break;
        case Access::obj_data_1_r: case Access::tag_table_ptr_r: case Access::obj_datum_2_r:
            this->gp[esi] = v; break;
        case Access::obj_datum_1_r: case Access::obj_tag_handle_r: case Access::tag_def_ptr_r:
        case Access::seat_veh_handle_2_r: case Access::obj_data_2_r:
            this->gp[eax] = v; break;
        case Access::look_auto_flag_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::seat_block_ptr_r:
            this->gp[ebx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter() {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0xa8u, 4);
    }
    std::uint32_t compute_look_and_push(std::uint32_t look_table, std::uint32_t def_pmin) {
        this->s.xmm[0] = from_bits(def_pmin);
        this->gp[ecx] = this->gp[eax];
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::kPlayerLookStride);
        this->push(0x18a31cu, this->gp[ebp]);
        this->push(0x18a31du, this->gp[esi]);
        this->push(0x18a31eu, this->gp[edi]);
        this->gp[edi] = 0x14u + this->gp[ecx] + look_table;
        return this->gp[edi];
    }
    void prepare_query_call(std::uint32_t def_pmax) {
        this->s.xmm[0] = from_bits(def_pmax);
        this->gp[esi] = this->gp[Register::esp] + 0x2cu;
    }
    void call_query_seat_camera() {
        this->call_routed(route, 0x18a34bu, 0x18a350u, logic::kQuerySeatCameraTarget);
    }
    bool check_seat_unseated(std::uint16_t seat_idx) {
        this->flags.minus(seat_idx, 0xffffu, 2);
        return this->flags.zf;
    }
    std::uint32_t add_yaw_and_zero_xmm1(std::uint32_t yaw0, std::uint32_t dyaw) {
        this->s.xmm[0] = ordered_sum_ss(from_bits(yaw0), from_bits(dyaw));
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        return xmm0_bits();
    }
    std::uint32_t compute_obj_slot(std::uint32_t veh_handle) {
        this->gp[eax] = this->flags.logic(veh_handle & 0xffffu, 4);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[eax] * 4u;
    }
    std::uint32_t compute_tag_off(std::uint32_t tag_h) {
        this->gp[eax] = this->flags.logic(tag_h & 0xffffu, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }
    std::uint32_t compute_seat_off_and_push_ebx(std::uint16_t seat_idx) {
        this->gp[esi] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(seat_idx)));
        this->gp[esi] = this->flags.product(this->gp[esi], 0xb0u);
        this->push(0x18a3adu, this->gp[ebx]);
        return this->gp[esi];
    }
    std::uint32_t add_seat_ptr(std::uint32_t seat_off, std::uint32_t seat_blk) {
        this->gp[esi] = this->flags.plus(seat_off, seat_blk, 4);
        return this->gp[esi];
    }
    bool is_nonzero_f32_against_xmm1(std::uint32_t v) {
        this->s.xmm[0] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], true);
        const auto ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }
    void call_get_orientation(std::uint32_t node_idx, std::uint32_t veh_handle) {
        this->push(0x18a3e0u, 1u);
        this->push(0x18a3e2u, node_idx);
        this->push(0x18a3e3u, veh_handle);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | this->flags.logic(0u, 1);
        this->gp[ebx] = this->gp[Register::esp] + 0x54u;
        this->call_routed(route, 0x18a3eau, 0x18a3efu, logic::kGetObjectOrientationTarget);
    }
    std::uint32_t compute_fpatan_and_load_bounds(
        std::uint32_t fy, std::uint32_t fx, std::uint32_t ymin, std::uint32_t ymax,
        std::uint32_t pi_b, std::uint32_t tpi_b) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(fy)));
        this->s.fp.status &= ~0x200u;
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(fx)));
        this->s.fp.status &= ~0x200u;
        this->s.xmm[6] = from_bits(ymin);
        this->s.fp.st(1) = native_tu15_x87::fpatan(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
        this->s.xmm[5] = from_bits(ymax);
        this->s.xmm[3] = from_bits(pi_b);
        this->s.xmm[7] = from_bits(tpi_b);
        const auto res = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return res;
    }
    void compute_yaw_span(std::uint32_t base_yaw) {
        this->s.xmm[0] = from_bits(base_yaw);
        this->s.xmm[6] = ordered_sum_ss(this->s.xmm[6], this->s.xmm[0]);
        this->s.xmm[5] = ordered_sum_ss(this->s.xmm[5], this->s.xmm[0]);
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[5], this->s.xmm[6]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], false);
        if (!this->flags.cf) this->s.xmm[0] = ordered_difference_ss(this->s.xmm[0], this->s.xmm[7]);
        this->s.xmm[4] = _mm_xor_ps(this->s.xmm[4], this->s.xmm[4]);
        this->s.xmm[4] = ordered_difference_ss(this->s.xmm[4], this->s.xmm[3]);
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[0], false);
        if (!this->flags.cf) this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[7]);
    }
    bool prepare_hi_diff(std::uint32_t cur_yaw) {
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[5], from_bits(cur_yaw));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        return !this->flags.cf;
    }
    std::uint32_t sub_hi_diff_2pi() {
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[1], this->s.xmm[7]);
        return xmm1_bits();
    }
    bool hi_diff_le_neg_pi() {
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[1], false);
        return !this->flags.cf;
    }
    std::uint32_t add_hi_diff_2pi() {
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[7]);
        return xmm1_bits();
    }
    bool prepare_lo_diff(std::uint32_t cur_yaw) {
        this->s.xmm[2] = ordered_difference_ss(from_bits(cur_yaw), this->s.xmm[6]);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[3], false);
        return !this->flags.cf;
    }
    std::uint32_t sub_lo_diff_2pi() {
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[2], this->s.xmm[7]);
        return xmm2_bits();
    }
    bool lo_diff_le_neg_pi() {
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[2], false);
        return !this->flags.cf;
    }
    std::uint32_t add_lo_diff_2pi() {
        this->s.xmm[2] = ordered_sum_ss(this->s.xmm[2], this->s.xmm[7]);
        return xmm2_bits();
    }
    bool should_reload_span(std::uint32_t two_pi) {
        this->s.xmm[4] = _mm_xor_ps(this->s.xmm[4], this->s.xmm[4]);
        this->s.xmm[3] = from_bits(two_pi);
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[0], false);
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[3]);
        return this->flags.cf || this->flags.zf;
    }
    void set_xmm0_bits(std::uint32_t v) { this->s.xmm[0] = from_bits(v); }
    void set_xmm3_bits(std::uint32_t v) { this->s.xmm[3] = from_bits(v); }
    bool is_yaw_within_arc() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[4], false);
        if (!this->flags.cf) {
            this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
            if (!this->flags.cf && !this->flags.zf) return true;
        }
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[4], false);
        if (!this->flags.cf) {
            this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
            if (!this->flags.cf && !this->flags.zf) return true;
        }
        return false;
    }
    void zero_xmm1() { this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]); }
    bool compare_abs_lo_gt_hi(std::uint32_t lo_b, std::uint32_t hi_b) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(lo_b)));
        this->s.fp.status &= ~0x200u;
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
        this->s.fp.status &= ~0x200u;
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(hi_b)));
        this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
        this->s.fp.status &= ~0x200u;
        std::swap(this->s.fp.st(0), this->s.fp.st(1));
        this->s.fp.status &= ~0x200u;
        std::swap(this->s.fp.st(0), this->s.fp.st(1));
        this->s.fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }
    void pop_ebx() { this->gp[ebx] = this->pop(0x18a51cu); }

    bool is_yaw_negative(std::uint32_t y) {
        this->flags.scalar_compare(this->s.xmm[1], from_bits(y), false);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t wrap_yaw_up(std::uint32_t y) {
        this->s.xmm[2] = from_bits(y);
        do {
            this->s.xmm[0] = ordered_sum_ss(this->s.xmm[2], this->s.xmm[3]);
            this->s.xmm[2] = this->s.xmm[0];
            this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
        } while (!this->flags.cf && !this->flags.zf);
        return xmm2_bits();
    }
    bool is_yaw_above_two_pi(std::uint32_t y) {
        this->s.xmm[0] = from_bits(y);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], false);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t wrap_yaw_down() {
        this->s.xmm[2] = this->s.xmm[0];
        do {
            this->s.xmm[0] = ordered_difference_ss(this->s.xmm[2], this->s.xmm[3]);
            this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], false);
            this->s.xmm[2] = this->s.xmm[0];
        } while (!this->flags.cf && !this->flags.zf);
        return xmm2_bits();
    }
    bool is_nonzero_u32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    std::uint32_t compute_obj_slot_2(std::uint32_t veh_h, std::uint32_t sp_max, std::uint32_t sp_auto) {
        this->s.xmm[0] = from_bits(sp_max);
        this->s.xmm[2] = from_bits(sp_auto);
        this->gp[eax] = this->flags.logic(veh_h & 0xffffu, 4);
        this->gp[edx] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[edx] * 4u;
    }
    bool check_xmm0_nonzero_against_xmm1() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], true);
        const auto ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }
    std::uint32_t set_xmm0_ret(std::uint32_t v) {
        this->s.xmm[0] = from_bits(v);
        return xmm0_bits();
    }
    bool is_gt_f32(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = from_bits(a);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(b), false);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t fp_heading_begin_cos(std::uint32_t lyaw, std::uint32_t obj_datum2, std::uint64_t elev_bits) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(lyaw)));
        this->s.fp.status &= ~0x200u;
        this->gp[ecx] = obj_datum2 + 0x7cu;
        this->s.fp.push(static_cast<long double>(std::bit_cast<double>(elev_bits)));
        this->s.fp.status &= ~0x200u;
        this->gp[edx] = this->gp[Register::esp] + 0x1cu;
        std::uint16_t st{};
        this->s.fp.st(0) = native_tu15_x87::fcos(this->s.fp.st(0), st);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (st & 0x600u));
        this->s.fp.push(this->s.fp.st(1));
        this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = native_tu15_x87::fcos(this->s.fp.st(0), st);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (st & 0x600u));
        this->s.fp.st(0) = physics_world_runtime_detail::mul(this->s.fp.st(0), this->s.fp.st(1));
        const auto res = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return res;
    }
    std::uint32_t fp_heading_sin_y() {
        std::swap(this->s.fp.st(0), this->s.fp.st(1));
        this->s.fp.status &= ~0x200u;
        std::uint16_t st{};
        this->s.fp.st(0) = native_tu15_x87::fsin(this->s.fp.st(0), st);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (st & 0x600u));
        this->s.fp.st(0) = physics_world_runtime_detail::mul(this->s.fp.st(0), this->s.fp.st(1));
        const auto res = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        return res;
    }
    std::uint32_t fp_heading_sin_z(std::uint64_t elev_bits) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<double>(elev_bits)));
        this->s.fp.status &= ~0x200u;
        std::uint16_t st{};
        this->s.fp.st(0) = native_tu15_x87::fsin(this->s.fp.st(0), st);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (st & 0x600u));
        const auto res = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return res;
    }
    void call_dot_product() {
        this->call_routed(route, 0x18a616u, 0x18a61bu, logic::kDotProduct3dTarget);
    }
    void compute_one_minus_dot(std::uint32_t one_b) {
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[0] = ordered_difference_ss(from_bits(one_b), this->s.xmm[1]);
    }
    std::uint32_t sub_xmm0_into_xmm1(std::uint32_t v) {
        this->s.xmm[1] = ordered_difference_ss(from_bits(v), this->s.xmm[0]);
        return xmm1_bits();
    }
    std::uint32_t sub_xmm0_into_xmm1_and_copy(std::uint32_t v) {
        this->s.xmm[1] = ordered_difference_ss(from_bits(v), this->s.xmm[0]);
        this->s.xmm[2] = this->s.xmm[1];
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        return xmm2_bits();
    }
    int clamp_f32_range(std::uint32_t lo, std::uint32_t val, std::uint32_t hi) {
        this->s.xmm[0] = from_bits(lo);
        this->s.xmm[4] = from_bits(val);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        this->s.xmm[3] = from_bits(hi);
        if (!this->flags.cf && !this->flags.zf) return -1;
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[3], false);
        if (!this->flags.cf && !this->flags.zf) return 1;
        return 0;
    }
    int clamp_f32_loaded(std::uint32_t val) {
        this->s.xmm[4] = from_bits(val);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        if (!this->flags.cf && !this->flags.zf) return -1;
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[3], false);
        if (!this->flags.cf && !this->flags.zf) return 1;
        return 0;
    }
    bool is_xmm2_nonzero_against_xmm1() {
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[1], true);
        const auto ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }
    bool is_nonzero_u8(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    bool fp_pitch_delta_scale(std::uint32_t lp, std::uint32_t la, std::uint32_t lp2, std::uint32_t pscale) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(lp)));
        this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = physics_world_runtime_detail::sub(this->s.fp.st(0), physics_world_runtime_detail::ext(std::bit_cast<float>(la)));
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[1], true);
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[2], from_bits(lp2));
        const auto ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
        this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = physics_world_runtime_detail::mul(this->s.fp.st(0), physics_world_runtime_detail::ext(std::bit_cast<float>(pscale)));
        return !this->flags.pf;
    }
    std::uint32_t fp_pop_single_spill() {
        const auto res = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return res;
    }
    std::uint32_t fp_speed_times_dt(std::uint32_t vz, std::uint32_t vy, std::uint32_t vx, std::uint32_t dt) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(vz))); this->s.fp.status &= ~0x200u;
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(vy))); this->s.fp.status &= ~0x200u;
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(vx))); this->s.fp.status &= ~0x200u;
        this->s.fp.push(this->s.fp.st(0)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = physics_world_runtime_detail::mul(this->s.fp.st(0), this->s.fp.st(1));
        this->s.fp.push(this->s.fp.st(2)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = physics_world_runtime_detail::mul(this->s.fp.st(0), this->s.fp.st(3));
        this->s.fp.st(1) = physics_world_runtime_detail::add(this->s.fp.st(1), this->s.fp.st(0)); this->s.fp.pop();
        this->s.fp.push(this->s.fp.st(3)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = physics_world_runtime_detail::mul(this->s.fp.st(0), this->s.fp.st(4));
        this->s.fp.st(1) = physics_world_runtime_detail::add(this->s.fp.st(1), this->s.fp.st(0)); this->s.fp.pop();
        this->s.fp.st(0) = native_tu15_x87::root(this->s.fp.st(0));
        this->s.fp.st(3) = this->s.fp.st(0); this->s.fp.status &= ~0x200u; this->s.fp.pop();
        this->s.fp.status &= ~0x200u; this->s.fp.pop();
        this->s.fp.status &= ~0x200u; this->s.fp.pop();
        this->s.fp.st(0) = physics_world_runtime_detail::mul(this->s.fp.st(0), physics_world_runtime_detail::ext(std::bit_cast<float>(dt)));
        const auto res = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return res;
    }
    void mul_three_to_xmm0(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        this->s.xmm[0] = ordered_mul_ss(ordered_mul_ss(from_bits(a), from_bits(b)), from_bits(c));
    }
    void clamp_auto_step() {
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[1], this->s.xmm[0]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[0] = this->s.xmm[1];
            return;
        }
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        if (this->flags.cf || this->flags.zf) {
            this->s.xmm[0] = this->s.xmm[2];
        }
    }
    std::uint32_t add_to_xmm0(std::uint32_t v) {
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], from_bits(v));
        return xmm0_bits();
    }
    void step_clamp_min(std::uint32_t tgt, std::uint32_t cur, std::uint32_t sneg, std::uint32_t spos) {
        this->s.xmm[1] = ordered_difference_ss(from_bits(tgt), from_bits(cur));
        this->s.xmm[0] = from_bits(sneg);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        this->s.xmm[2] = from_bits(spos);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[1] = this->s.xmm[0];
        } else {
            this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
            if (!this->flags.cf && !this->flags.zf) this->s.xmm[1] = this->s.xmm[2];
        }
    }
    std::uint32_t add_min_and_load_tgt_max(std::uint32_t cur, std::uint32_t tgt_max) {
        this->s.xmm[3] = ordered_sum_ss(from_bits(cur), this->s.xmm[1]);
        this->s.xmm[1] = from_bits(tgt_max);
        return xmm3_bits();
    }
    void step_clamp_max(std::uint32_t cur) {
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[1], from_bits(cur));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) return;
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
        this->s.xmm[0] = this->s.xmm[2];
        if (!this->flags.cf && !this->flags.zf) return;
        this->s.xmm[0] = this->s.xmm[1];
    }
    bool apply_delta_pitch_and_cmp_min(std::uint32_t p, std::uint32_t dp, std::uint32_t pmin) {
        this->s.xmm[0] = ordered_sum_ss(from_bits(p), from_bits(dp));
        this->s.xmm[1] = from_bits(pmin);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t select_xmm1_to_xmm0() {
        this->s.xmm[0] = this->s.xmm[1];
        return xmm0_bits();
    }
    bool is_above_max(std::uint32_t pmax) {
        this->flags.scalar_compare(this->s.xmm[0], from_bits(pmax), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void epilog_early() {
        this->gp[edi] = this->pop(0x18a7fdu);
        this->gp[esi] = this->pop(0x18a7feu);
        this->gp[ebp] = this->pop(0x18a7ffu);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0xa8u, 4);
        this->ret(0x18a806u, 8u);
        this->publish(0x18a806u);
    }
    void epilog_late() {
        this->gp[edi] = this->pop(0x18a81fu);
        this->gp[esi] = this->pop(0x18a820u);
        this->gp[ebp] = this->pop(0x18a821u);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0xa8u, 4);
        this->ret(0x18a828u, 8u);
        this->publish(0x18a828u);
    }

    void run() {
        Memory64<Adapter> memory{*this};
        const auto outcome = logic::vehicle_look_update_camera_angles::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x18a300u, 0x18a828u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_vehicle_look_update_camera_angles_detail

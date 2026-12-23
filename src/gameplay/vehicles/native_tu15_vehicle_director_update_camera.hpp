#pragma once
// Boundary adapter for vehicle director camera update, 247140
// (native_tu15_vehicle_director_update_camera_systems.hpp).
// ABI: stdcall (state_ptr, frame_ctx_ptr, out_ptr) -> void, RET 12.
#include "gameplay/vehicles/native_tu15_vehicle_director_update_camera_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_vehicle_director_update_camera_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_vehicle_director_update_camera;
using Access = logic::vehicle_director_update_camera::Access;
using Outcome = logic::vehicle_director_update_camera::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VEHICLE_DIRECTOR_UPDATE_CAMERA"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VEHICLE_DIRECTOR_UPDATE_CAMERA"); return v; }
enum Branch : unsigned { tracked_target, orbit_valid_target, orbit_null_object, orbit_invalid_handle, branch_count };
static_assert(unsigned(Outcome::orbit_invalid_handle) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vehicle director update camera"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x247145u, 0x247149u, 0x247152u, 0x247163u, 0x247166u, 0x247170u, 0x247175u, 0x24717au,
    0x24718cu, 0x24718fu, 0x247194u, 0x2471b5u, 0x2471bbu, 0x2471c7u, 0x2471cbu, 0x2471d2u,
    0x2471dau, 0x2471e1u, 0x2471e3u, 0x2471e6u, 0x2471e9u, 0x2471ecu, 0x2471efu, 0x247206u,
    0x247215u, 0x24721cu, 0x247221u, 0x24722du, 0x247233u, 0x247237u, 0x24723bu, 0x24723eu,
    0x24724bu, 0x24724eu, 0x247253u, 0x24725fu, 0x247265u, 0x247269u, 0x24726du, 0x247271u,
    0x247277u, 0x247280u, 0x247285u, 0x247287u, 0x24728au, 0x24728du, 0x247290u, 0x247296u,
    0x24729cu, 0x2472a8u, 0x2472aeu, 0x2472b2u, 0x2472b6u, 0x2472bau, 0x2472c4u, 0x2472ceu,
    0x2472e4u, 0x2472e8u, 0x2472f0u, 0x2472f2u, 0x2472f8u, 0x2472fdu, 0x247302u, 0x247306u,
    0x247309u, 0x24730cu, 0x247312u, 0x247317u, 0x24731cu, 0x247324u, 0x247328u, 0x247333u,
    0x247337u, 0x24733du, 0x247346u, 0x24734bu, 0x247353u, 0x247355u, 0x247359u, 0x24735cu,
    0x247360u, 0x247363u, 0x247368u, 0x247379u, 0x247381u, 0x24738eu, 0x247397u, 0x2473a6u,
    0x2473aeu, 0x2473b2u, 0x2473bbu, 0x2473c7u, 0x2473cbu, 0x2473dbu, 0x2473dfu, 0x2473e4u,
    0x2473eeu, 0x2473f1u, 0x2473f6u, 0x2473fbu, 0x247400u, 0x247402u, 0x247405u, 0x247408u,
    0x24740bu, 0x24740eu, 0x247413u, 0x247415u, 0x247418u, 0x24741bu, 0x24741eu, 0x247424u,
    0x24742au, 0x247437u, 0x247440u, 0x247442u, 0x247448u, 0x24744au, 0x24744du, 0x247450u,
    0x247453u, 0x24745bu, 0x247464u, 0x247468u, 0x24746au, 0x24746du, 0x247470u, 0x247473u,
    0x24747bu, 0x24747eu, 0x247481u, 0x24748cu, 0x247493u, 0x247495u, 0x24749cu, 0x2474a1u,
    0x2474a6u, 0x2474aeu, 0x2474b1u, 0x2474b9u, 0x2474beu, 0x2474c3u, 0x2474c5u, 0x2474c8u,
    0x2474cbu, 0x2474ceu, 0x2474d1u, 0x2474d6u, 0x2474d8u, 0x2474dbu, 0x2474deu, 0x2474e1u,
    0x2474e4u, 0x2474eau, 0x2474f3u, 0x2474f8u, 0x247500u, 0x24750au, 0x247512u, 0x247518u,
    0x247527u, 0x24752fu, 0x247534u, 0x24753cu, 0x247542u, 0x247546u, 0x24754bu, 0x247550u,
    0x247555u, 0x24755au, 0x247569u, 0x24756eu, 0x247573u, 0x247578u, 0x24757fu, 0x247585u,
    0x247593u, 0x2475a0u, 0x2475abu, 0x2475cau, 0x2475d0u, 0x2475d6u, 0x2475dcu, 0x2475e7u,
    0x2475f6u, 0x247603u, 0x247608u, 0x24760du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::time_paused_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm3_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[3])); }
    std::uint32_t xmm4_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[4])); }

    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_state_r: this->gp[esi] = v; break;
        case Access::state_target_r: case Access::engine_globals_ptr_r: case Access::obj_array_data_r:
        case Access::time_globals_1_r: case Access::time_globals_2_r: case Access::ctrl_up_x_r:
        case Access::ctrl_up_y_r: case Access::delta_x_norm_r: case Access::delta_y_norm_r:
        case Access::delta_z_norm_r: case Access::world_up_ptr_track_r: case Access::wup_track_2_z_r:
        case Access::world_up_ptr_orbit_r: case Access::wup_orbit_2_z_r: case Access::arg_frame_ctx_r:
        case Access::state_obs_player_r: case Access::time_globals_end_r: case Access::focus_z_r:
            this->gp[eax] = v; break;
        case Access::state_ticks_guard_r: case Access::state_ticks_inc_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::state_ticks_eq_r:
            this->gp[eax] = v & 0xffu; break;
        case Access::state_target_live_r: case Access::arg_out_live_r:
        case Access::arg_out_null_obj_r: case Access::arg_out_invalid_r:
            this->gp[edi] = v; break;
        case Access::obj_array_ptr_r: case Access::players_data_r:
        case Access::state_fov_orbit_r: case Access::wup_orbit_1_z_r:
        case Access::wup_orbit_2_x_r: case Access::wup_orbit_2_y_r:
        case Access::engine_globals_2_ptr_r:
            this->gp[edx] = v; break;
        case Access::time_paused_r:
            this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        case Access::obj_datum_ptr_r: case Access::obj_pos_z_r: case Access::time_globals_3_r:
        case Access::ctrl_up_z_r: case Access::state_fov_track_r: case Access::wup_track_1_z_r:
        case Access::wup_track_2_x_r: case Access::wup_track_2_y_r: case Access::fb_null_z_r:
        case Access::state_orbit_dist_r: case Access::players_ptr_r: case Access::player_ctrl_idx_r:
        case Access::input_ctrl_entry_r:
            this->gp[ecx] = v; break;
        case Access::unit_type_r: case Access::input_override_flag_r: case Access::local_reset_flag_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::state_ticks_orbit_r:
            this->gp[ecx] = v & 0xffu; break;
        case Access::obj_pos_x_r: case Access::obj_pos_y_r: case Access::spill_i1_r:
        case Access::focus_x_r: case Access::focus_y_r:
            this->gp[ebx] = v; break;
        case Access::wup_track_1_x_r: case Access::wup_track_1_y_r:
        case Access::fb_null_x_r: case Access::fb_null_y_r:
        case Access::fb_inv_x_r: case Access::fb_inv_y_r:
        case Access::wup_orbit_1_x_r: case Access::wup_orbit_1_y_r:
            this->gp[ebp] = v; break;
        case Access::fb_inv_z_r:
            this->gp[eax] = v; break;
        case Access::obj_node_offset_r:
            this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(v))); break;
        case Access::tick_rate_1_r: case Access::tick_rate_2_r:
            this->gp[ecx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(v))); break;
        case Access::tick_rate_3_r:
            this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(v))); break;
        case Access::state_user_focus_r:
            this->gp[ecx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(v))); break;
        case Access::state_user_ctrl_r:
            this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(v))); break;
        case Access::unit_flags_r:
            this->gp[ecx] = v & 0xffffu; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter() {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x1cu, 4);
        this->push(0x247143u, this->gp[ebx]);
        this->push(0x247144u, this->gp[esi]);
    }
    bool check_initial_target_and_push_edi(std::uint32_t target) {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | 0xffffffffu, 4);
        this->flags.minus(target, this->gp[ebx], 4);
        this->push(0x247151u, this->gp[edi]);
        return !this->flags.zf;
    }
    bool lookup_initial_target() {
        this->push(0x247159u, this->gp[ebx]);
        this->call_routed(route, 0x24715au, 0x24715fu, logic::kObjectTryLookupTarget);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }
    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, this->gp[ebx], 4);
        return this->flags.zf;
    }
    void call_reselect_primary(std::uint32_t site, std::uint32_t ret_addr) {
        this->call_routed(route, site, ret_addr, logic::kReselectPrimaryTarget);
    }
    bool is_mode_two(std::uint32_t m) {
        this->flags.minus(m, 2u, 4);
        return this->flags.zf;
    }
    std::uint32_t call_select_fallback() {
        this->call_routed(route, 0x247187u, 0x24718cu, logic::kSelectFallbackTarget);
        return this->gp[eax];
    }
    bool compare_live_target(std::uint32_t target) {
        this->flags.minus(target, this->gp[ebx], 4);
        return this->flags.zf;
    }
    void load_half_scale_and_push_ebp(std::uint32_t half_scale) {
        this->s.xmm[0] = from_bits(half_scale);
        this->push(0x24719cu, this->gp[ebp]);
    }
    std::uint32_t lookup_live_target(std::uint32_t target) {
        this->push(0x2471a3u, this->gp[ebx]);
        this->gp[eax] = target;
        this->call_routed(route, 0x2471a6u, 0x2471abu, logic::kObjectTryLookupTarget);
        this->gp[ebp] = this->gp[eax];
        this->flags.logic(this->gp[ebp] & this->gp[ebp], 4);
        return this->gp[ebp];
    }
    std::uint32_t set_fallback_copy_null(std::uint32_t out, std::uint32_t state) {
        this->gp[edx] = out + 4u;
        this->gp[ecx] = state;
        this->gp[eax] = this->gp[edx];
        return this->gp[edx];
    }
    std::uint32_t set_fallback_copy_invalid(std::uint32_t out, std::uint32_t state) {
        this->gp[edx] = out + 4u;
        this->gp[eax] = state;
        this->gp[ecx] = this->gp[edx];
        return this->gp[edx];
    }
    std::uint32_t compute_object_slot_offset(std::uint32_t target) {
        this->gp[edi] = this->flags.logic(target & 0xffffu, 4);
        this->gp[ecx] = this->gp[edi] + this->gp[edi] * 2u;
        return this->gp[ecx] * 4u;
    }
    std::uint32_t compute_world_pos_src(std::uint32_t datum, std::uint32_t node_off_u16) {
        const auto sx = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(node_off_u16)));
        this->gp[ecx] = 0x28u + sx + datum;
        return this->gp[ecx];
    }
    std::uint32_t set_live_pos_dst(std::uint32_t out) {
        this->gp[edx] = out + 4u;
        this->gp[eax] = this->gp[edx];
        return this->gp[edx];
    }
    bool is_biped_or_unit_bit0(std::uint8_t obj_type) {
        this->gp[eax] = 1u;
        this->gp[eax] = this->flags.shift(this->gp[eax], obj_type, 4);
        this->flags.logic(this->gp[eax] & 1u, 1);
        return !this->flags.zf;
    }
    bool test_unit_flag_bit15(std::uint16_t uflags) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[ecx] = uflags;
        this->gp[ecx] = this->flags.right(this->gp[ecx], 0xfu, 4, false);
        this->flags.logic(this->gp[ecx] & 1u, 1);
        return !this->flags.zf;
    }
    bool is_ticks_nonzero(std::uint8_t ticks) {
        this->flags.logic(ticks & ticks, 1);
        return !(this->flags.cf || this->flags.zf);
    }
    std::uint32_t scale_tick_rate(std::uint16_t tr, std::uint32_t) {
        const auto s32 = static_cast<std::int32_t>(static_cast<std::int16_t>(tr));
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], s32);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        return xmm1_bits();
    }
    std::uint32_t scale_tick_rate_3(std::uint16_t tr) {
        const auto s32 = static_cast<std::int32_t>(static_cast<std::int16_t>(tr));
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], s32);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        return xmm1_bits();
    }
    std::uint32_t fp_round_to_int(std::uint32_t fbits) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(fbits)));
        this->s.fp.status &= ~0x200u;
        const std::uint32_t res = native_tu15_x87::integer_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return res;
    }
    bool ticks_less_than(std::uint8_t ticks, std::uint32_t lim) {
        this->gp[ecx] = ticks;
        this->flags.minus(this->gp[ecx], lim, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint8_t inc_ticks(std::uint8_t ticks) {
        const auto next = this->flags.increment(ticks, 1, false);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (next & 0xffu);
        return static_cast<std::uint8_t>(next);
    }
    bool ticks_equal(std::uint8_t ticks, std::uint32_t lim) {
        this->flags.minus(ticks, lim, 4);
        return this->flags.zf;
    }
    std::uint32_t call_get_camera_focus(std::uint8_t) {
        this->call_routed(route, 0x24727bu, 0x247280u, logic::kGetCameraFocusTarget);
        return this->gp[eax];
    }
    std::uint32_t set_focus_dst(std::uint32_t state) {
        this->gp[ecx] = state + 0xcu;
        return this->gp[ecx];
    }
    void restore_ebx_neg1() {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | 0xffffffffu, 4);
    }
    bool ticks_equal_orbit(std::uint8_t ticks, std::uint32_t lim) {
        this->flags.minus(ticks, lim, 4);
        return this->flags.zf;
    }
    std::uint32_t init_ctrl_base_and_check(std::uint8_t uidx) {
        const auto sx = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(uidx)));
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->flags.minus(sx, this->gp[ebx], 4);
        return this->flags.zf ? 0u : 1u;
    }
    std::uint32_t resolve_player_ctrl(std::uint8_t uidx, std::uint16_t tbl_flag) {
        this->flags.minus(tbl_flag, this->gp[ebx] & 0xffffu, 2);
        if (this->flags.zf) return 0u;
        const auto sx = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(uidx)));
        this->gp[eax] = this->flags.product(sx, logic::kPlayerControlStride);
        this->gp[eax] = this->flags.plus(this->gp[eax], logic::kPlayerControlTableAddr, 4);
        this->gp[ecx] = this->gp[eax];
        return this->gp[ecx];
    }
    std::uint32_t sub_f32_to_xmm0(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = ordered_difference_ss(from_bits(a), from_bits(b));
        return xmm0_bits();
    }
    std::uint32_t advance_ctrl_up(std::uint32_t ctrl_base) {
        this->gp[ecx] = this->flags.plus(ctrl_base, 0x2cu, 4);
        return this->gp[ecx];
    }
    void set_eax_delta() { this->gp[eax] = this->gp[Register::esp] + 0x14u; }
    void call_normalize(std::uint32_t site, std::uint32_t ret_addr) {
        this->call_routed(route, site, ret_addr, logic::kNormalizeVectorTarget);
    }
    std::uint32_t prepare_track_forward(std::uint32_t out, std::uint32_t cupy, std::uint32_t cupx) {
        this->s.xmm[3] = from_bits(cupy);
        this->s.xmm[4] = from_bits(cupx);
        this->gp[ecx] = out + 0x2cu;
        return this->gp[ecx];
    }
    void load_xmm0_and_copy_fwd_ptr(std::uint32_t cupz, std::uint32_t fwd_ptr) {
        this->s.xmm[0] = from_bits(cupz);
        this->gp[edx] = fwd_ptr;
    }
    void cross1_x(std::uint32_t fz, std::uint32_t fy) {
        this->s.xmm[2] = from_bits(fz);
        this->s.xmm[1] = from_bits(fy);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[3]);
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[2], this->s.xmm[1]);
    }
    void cross1_y(std::uint32_t fx, std::uint32_t fz) {
        this->s.xmm[1] = from_bits(fx);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[0] = from_bits(fz);
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[4]);
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[1], this->s.xmm[0]);
    }
    void cross1_z(std::uint32_t fy, std::uint32_t fx) {
        this->s.xmm[0] = from_bits(fy);
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[4]);
        this->s.xmm[4] = from_bits(fx);
        this->s.xmm[4] = ordered_mul_ss(this->s.xmm[4], this->s.xmm[3]);
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[0], this->s.xmm[4]);
    }
    void cross2_z(std::uint32_t fy, std::uint32_t fx, std::uint32_t fz) {
        this->s.xmm[4] = this->s.xmm[2];
        this->s.xmm[4] = ordered_mul_ss(this->s.xmm[4], from_bits(fy));
        this->s.xmm[3] = this->s.xmm[1];
        this->s.xmm[3] = ordered_mul_ss(this->s.xmm[3], from_bits(fx));
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], from_bits(fz));
        this->s.xmm[3] = ordered_difference_ss(this->s.xmm[3], this->s.xmm[4]);
    }
    std::uint32_t cross2_xy_and_addr(std::uint32_t out, std::uint32_t fz, std::uint32_t fx, std::uint32_t fy) {
        this->s.xmm[4] = from_bits(fz);
        this->s.xmm[4] = ordered_mul_ss(this->s.xmm[4], this->s.xmm[2]);
        this->s.xmm[2] = this->s.xmm[0];
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], from_bits(fx));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], from_bits(fy));
        this->gp[eax] = out + 0x38u;
        this->s.xmm[4] = ordered_difference_ss(this->s.xmm[4], this->s.xmm[2]);
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[0], this->s.xmm[1]);
        return this->gp[eax];
    }
    std::uint32_t set_track_up_dst(std::uint32_t out, std::uint32_t wup_ptr) {
        this->gp[ecx] = wup_ptr;
        this->gp[edx] = out + 0x10u;
        return this->gp[edx];
    }
    std::uint32_t set_track_wup_dst(std::uint32_t out) {
        this->gp[edx] = out + 0x44u;
        return this->gp[edx];
    }
    std::uint32_t zero_xmm0() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        return xmm0_bits();
    }
    std::uint32_t fp_push_fcos_pitch_and_ptrs(std::uint32_t pitch, std::uint32_t out) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(pitch)));
        this->s.fp.status &= ~0x200u;
        std::uint16_t st{};
        this->s.fp.st(0) = native_tu15_x87::fcos(this->s.fp.st(0), st);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (st & 0x600u));
        this->gp[ecx] = out + 0x2cu;
        this->gp[edx] = out + 0x38u;
        return this->gp[ecx];
    }
    std::uint32_t fp_cos_mul_spill(std::uint32_t yaw) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(yaw)));
        this->s.fp.status &= ~0x200u;
        std::uint16_t st{};
        this->s.fp.st(0) = native_tu15_x87::fcos(this->s.fp.st(0), st);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (st & 0x600u));
        this->s.fp.st(0) = physics_world_runtime_detail::mul(this->s.fp.st(0), this->s.fp.st(1));
        const auto res = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return res;
    }
    std::uint32_t fp_sin_mul_spill_pop_cos(std::uint32_t yaw) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(yaw)));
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
    std::uint32_t fp_sin_spill_pitch(std::uint32_t pitch) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(pitch)));
        this->s.fp.status &= ~0x200u;
        std::uint16_t st{};
        this->s.fp.st(0) = native_tu15_x87::fsin(this->s.fp.st(0), st);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (st & 0x600u));
        const auto res = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return res;
    }
    void call_build_orbit_basis() {
        this->call_routed(route, 0x2474a9u, 0x2474aeu, logic::kBuildOrbitBasisTarget);
    }
    std::uint32_t set_orbit_up_dst(std::uint32_t out, std::uint32_t wup_ptr) {
        this->gp[edx] = wup_ptr;
        this->gp[ecx] = out + 0x10u;
        return this->gp[ecx];
    }
    std::uint32_t set_orbit_wup_dst(std::uint32_t out) {
        this->gp[ecx] = out + 0x44u;
        return this->gp[ecx];
    }
    bool should_load_orbit_blend(std::uint32_t trans) {
        this->flags.scalar_compare(this->s.xmm[0], from_bits(trans), false);
        this->s.xmm[1] = this->s.xmm[0];
        return this->flags.cf || this->flags.zf;
    }
    void set_xmm1_bits(std::uint32_t v) { this->s.xmm[1] = from_bits(v); }
    void set_xmm2_bits(std::uint32_t v) { this->s.xmm[2] = from_bits(v); }
    void load_xmm2_and_cl3(std::uint32_t thresh) {
        this->s.xmm[2] = from_bits(thresh);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | 3u;
    }
    bool check_zoom_threshold_and_pop_ebp(std::uint32_t trans) {
        this->s.xmm[1] = from_bits(trans);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], true);
        const auto ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        this->gp[ebp] = this->pop(0x247524u);
        return !this->flags.pf;
    }
    std::uint32_t sub_f32_to_xmm1(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[1] = ordered_difference_ss(from_bits(a), from_bits(b));
        return xmm1_bits();
    }
    bool sub_and_clamp_hold_zero(std::uint32_t h, std::uint32_t dt) {
        this->s.xmm[1] = ordered_difference_ss(from_bits(h), from_bits(dt));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (this->flags.cf || this->flags.zf) return true;
        this->s.xmm[1] = this->s.xmm[0];
        return false;
    }
    bool compare_obs_player(std::uint32_t p) {
        this->flags.minus(p, this->gp[ebx], 4);
        return !this->flags.zf;
    }
    std::uint32_t compute_player_offset(std::uint32_t obs) {
        this->gp[eax] = this->flags.logic(obs & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], logic::kPlayerSlotStride);
        return this->gp[eax];
    }
    bool has_valid_ctrl_idx(std::uint32_t p_off, std::uint32_t players_data, std::uint32_t ctrl_idx) {
        this->gp[eax] = this->flags.plus(p_off, players_data, 4);
        this->flags.minus(ctrl_idx, this->gp[ebx], 4);
        return !this->flags.zf;
    }
    std::uint32_t sign_extend_ctrl_idx(std::uint32_t ctrl_idx) {
        this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(ctrl_idx)));
        return this->gp[eax];
    }
    bool is_nonzero_u32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    std::uint32_t resolve_input_slot(std::uint8_t ov_flag, std::uint32_t sx_idx) {
        this->flags.logic(ov_flag & ov_flag, 1);
        if (!this->flags.zf) {
            this->gp[eax] = logic::kInputOverrideStateAddr;
            return this->gp[eax];
        }
        this->gp[eax] = sx_idx + sx_idx * 8u;
        this->gp[eax] = logic::kInputSlotTableAddr + this->gp[eax] * 8u;
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.zf ? 0u : this->gp[eax];
    }
    bool is_input_state_one(std::uint8_t st) {
        this->flags.minus(st, 1u, 1);
        return this->flags.zf;
    }
    bool check_override_timeout(std::uint32_t bias) {
        this->s.xmm[3] = this->s.xmm[1];
        this->s.xmm[3] = ordered_sum_ss(this->s.xmm[3], from_bits(bias));
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[3], false);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | 1u;
        return !this->flags.cf && !this->flags.zf;
    }
    void load_cl_u8(std::uint8_t v) {
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | v;
    }
    bool is_hold_expired() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], true);
        const auto ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return !this->flags.pf;
    }
    bool is_zero_u8(std::uint8_t v) {
        this->flags.minus(v, 0u, 1);
        return this->flags.zf;
    }
    bool is_zero_u8_test(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return this->flags.zf;
    }
    bool test_cl_nonzero() {
        const auto cl = this->gp[ecx] & 0xffu;
        this->flags.logic(cl & cl, 1);
        return !this->flags.zf;
    }
    void submit_and_return(std::uint32_t out) {
        this->gp[eax] = out;
        this->call_routed(route, 0x24761fu, 0x247624u, logic::kSubmitCameraTarget);
        this->gp[edi] = this->pop(0x247624u);
        this->gp[esi] = this->pop(0x247625u);
        this->gp[ebx] = this->pop(0x247626u);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x1cu, 4);
        this->ret(0x24762au, 12u);
        this->publish(0x24762au);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::vehicle_director_update_camera::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x247140u, 0x24762au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_vehicle_director_update_camera_detail

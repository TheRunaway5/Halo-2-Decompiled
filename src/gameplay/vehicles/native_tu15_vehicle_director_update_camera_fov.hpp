#pragma once
// Boundary adapter for vehicle director camera and FOV updater, 245400
// (native_tu15_vehicle_director_update_camera_fov_systems.hpp).
// ABI: [ESP+4] = fov_cache_ptr, [ESP+8] = director_ptr, [ESP+12] = camera_out_ptr -> RET 12.
// HALO2_REFERENCE_VEHICLE_DIRECTOR_UPDATE_CAMERA_FOV=1 restores the translated body.
// HALO2_VERIFY_VEHICLE_DIRECTOR_UPDATE_CAMERA_FOV=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_vehicle_director_update_camera_fov_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "audio/native_tu15_sound_x87_primitives.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_vehicle_director_update_camera_fov_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_vehicle_director_update_camera_fov;
namespace x87 = halo2::native_sound_x87_detail;
using Access = logic::vehicle_director_update_camera_fov::Access;
using Outcome = logic::vehicle_director_update_camera_fov::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VEHICLE_DIRECTOR_UPDATE_CAMERA_FOV"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VEHICLE_DIRECTOR_UPDATE_CAMERA_FOV"); return v; }
enum Branch : unsigned {
    invalid_user_fov_unchanged,
    invalid_player_fov_changed,
    clamped_min_fov,
    clamped_max_fov,
    in_range_with_adjust_changed,
    in_range_no_adjust_unchanged,
    branch_count,
};
static_assert(unsigned(Outcome::in_range_no_adjust_unchanged) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vehicle director update camera FOV"}; return v; }

inline long double x87_fcos(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fcos\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    throw std::runtime_error("Required TU1.5 FCOS backend unavailable");
#endif
}

inline long double x87_fsin(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fsin\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    throw std::runtime_error("Required TU1.5 FSIN backend unavailable");
#endif
}

inline constexpr std::uint32_t sites[]{
    0x245400u, // players_table_read
    0x24540au, // arg_director_read
    0x24540eu, // user_index_read
    0x245414u, // player_mapping_read
    0x24541du, // user_player_check_read
    0x245432u, // user_player_datum_read
    0x245436u, // players_data_first_read
    0x245444u, // player_unit_first_read
    0x245455u, // user_player_second_read
    0x245459u, // player_control_globals_read
    0x245465u, // control_pitch_cos_read
    0x24546fu, // players_data_second_read
    0x24547du, // control_yaw_cos_read
    0x245483u, // player_unit_second_read
    0x24548bu, // local_fwd_x_write
    0x24548fu, // control_yaw_sin_read
    0x245495u, // local_fwd_y_write
    0x24549bu, // control_pitch_sin_read
    0x2454a0u, // local_fwd_z_write
    0x2454b0u, // arg_camera_out_read
    0x2454c0u, // game_globals_read
    0x2454c6u, // camera_defaults_ptr_read
    0x2454ccu, // clip_near_read
    0x2454cfu, // clip_far_read
    0x2454d2u, // local_clip_near_write
    0x2454d6u, // local_clip_near_read
    0x2454dcu, // camera_clip_near_write
    0x2454e1u, // local_clip_far_write
    0x2454e5u, // local_clip_far_read
    0x2454ebu, // camera_clip_far_write
    0x2454f0u, // user_index_fov_read
    0x2454f7u, // fov_scale_read
    0x2454ffu, // min_fov_read
    0x24550au, // camera_fov_unclamped_write
    0x245511u, // max_fov_read
    0x245521u, // arg_fov_cache_read
    0x245525u, // camera_fov_clamped_write
    0x24552au, // prev_fov_read
    0x245537u, // fov_blend_time_read
    0x24553fu, // camera_fov_reread
    0x245542u, // camera_fov_blend_write
    0x24554au, // camera_fov_changed_write
    0x245551u, // fov_cache_write
};

template<class State, class Route, class UpdatePose, class QueryFov> struct Adapter : Port<State> {
    Route &route;
    UpdatePose &update_pose;
    QueryFov &query_fov;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, UpdatePose &up, QueryFov &qf)
        : Port<State>(s, c, t, {}), route(r), update_pose(up), query_fov(qf) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    static float as_f(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u(float v) { return std::bit_cast<std::uint32_t>(v); }
    std::uint32_t xmm0_bits() const { return as_u(_mm_cvtss_f32(this->s.xmm[0])); }

    void prologue_push_ebx() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x245409u, this->gp[ebx]);
    }

    bool check_user_invalid_and_push_esi(std::uint32_t user_idx) {
        this->flags.minus(user_idx, logic::invalid_datum, 4);
        this->push(0x245413u, this->gp[esi]);
        return this->flags.zf;
    }

    void push_edi() { this->push(0x24541au, this->gp[edi]); }

    bool is_valid_player_datum_check(std::uint32_t datum) {
        this->flags.minus(datum, logic::invalid_datum, 4);
        const std::uint32_t al = !this->flags.zf ? 1u : 0u;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | al;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    std::uint32_t init_eax_invalid_check_user(std::uint32_t user_idx) {
        this->gp[eax] = logic::invalid_datum;
        this->flags.minus(user_idx, this->gp[eax], 4);
        return this->gp[eax];
    }

    std::uint32_t player_offset(std::uint32_t datum) {
        this->gp[eax] = this->flags.logic(datum & logic::datum_index_mask, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], logic::player_stride);
        return this->gp[eax];
    }

    void set_edi_invalid() {
        this->gp[edi] = this->flags.logic(this->gp[edi] | logic::invalid_datum, 4);
    }

    std::uint32_t init_eax_invalid_and_check_user(std::uint32_t user_idx) {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_datum, 4);
        this->flags.minus(user_idx, logic::invalid_datum, 4);
        return this->gp[eax];
    }

    std::uint32_t mul_control_stride(std::uint32_t user_idx) {
        this->gp[ecx] = this->flags.product(user_idx, logic::player_control_stride);
        return this->gp[ecx];
    }

    std::uint32_t compute_cos_pitch_and_yaw_ptr(std::uint32_t pitch_bits, std::uint32_t ctrl_globals, std::uint32_t ctrl_off) {
        this->s.fp.push(static_cast<long double>(as_f(pitch_bits)));
        this->s.fp.status &= ~0x200u;
        std::uint16_t status;
        this->s.fp.st(0) = x87_fcos(this->s.fp.st(0), status);
        this->s.fp.status = (this->s.fp.status & ~0x600u) | (status & 0x600u);
        this->gp[ecx] = std::uint32_t(offsetof(logic::PlayerControlSlot, yaw)) + ctrl_off + ctrl_globals;
        return this->gp[ecx];
    }

    std::uint32_t add_pdata_and_cos_yaw(std::uint32_t p_off, std::uint32_t p_data, std::uint32_t yaw_bits) {
        this->s.fp.push(static_cast<long double>(as_f(yaw_bits)));
        this->s.fp.status &= ~0x200u;
        this->gp[eax] = this->flags.plus(p_off, p_data, 4);
        std::uint16_t status;
        this->s.fp.st(0) = x87_fcos(this->s.fp.st(0), status);
        this->s.fp.status = (this->s.fp.status & ~0x600u) | (status & 0x600u);
        return this->gp[eax];
    }

    bool check_unit2_valid(std::uint32_t unit) {
        this->flags.minus(unit, logic::invalid_datum, 4);
        return !this->flags.zf;
    }

    std::uint32_t mul_and_spill_fwd_x() {
        this->s.fp.st(0) = this->s.fp.st(0) * this->s.fp.st(1);
        const std::uint32_t out = x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }

    std::uint32_t sin_yaw_and_spill_fwd_y(std::uint32_t yaw_bits) {
        this->s.fp.push(static_cast<long double>(as_f(yaw_bits)));
        this->s.fp.status &= ~0x200u;
        std::uint16_t status;
        this->s.fp.st(0) = x87_fsin(this->s.fp.st(0), status);
        this->s.fp.status = (this->s.fp.status & ~0x600u) | (status & 0x600u);
        this->s.fp.st(0) = this->s.fp.st(0) * this->s.fp.st(1);
        const std::uint32_t out = x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }

    void pop_cos_pitch() {
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
    }

    std::uint32_t sin_pitch_and_spill_fwd_z(std::uint32_t pitch_bits) {
        this->s.fp.push(static_cast<long double>(as_f(pitch_bits)));
        this->s.fp.status &= ~0x200u;
        std::uint16_t status;
        this->s.fp.st(0) = x87_fsin(this->s.fp.st(0), status);
        this->s.fp.status = (this->s.fp.status & ~0x600u) | (status & 0x600u);
        const std::uint32_t out = x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }

    void call_adjust_forward(std::uint32_t target) {
        this->gp[ecx] = this->gp[esp] + 0xcu;
        this->push(0x2454aau, this->gp[ecx]);
        this->call_routed(route, 0x2454abu, 0x2454b0u, target);
    }

    void call_update_camera_pose(std::uint32_t cam_out) {
        this->push(0x2454b4u, cam_out);
        this->gp[eax] = this->gp[esp] + 0x10u;
        this->gp[ecx] = this->gp[edi];
        this->call(0x2454bbu, 0x2454c0u, 0x245060u, update_pose);
    }

    std::uint32_t load_xmm0_and_bits(std::uint32_t bits) {
        this->s.xmm[0] = _mm_set_ss(as_f(bits));
        return as_u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void call_query_fov() {
        this->call(0x2454f2u, 0x2454f7u, 0x189f20u, query_fov);
    }

    bool scale_fov_and_check_lt_min(std::uint32_t scale_bits, std::uint32_t min_bits) {
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], _mm_set_ss(as_f(scale_bits)));
        this->s.xmm[1] = _mm_set_ss(as_f(min_bits));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool check_gt_max(std::uint32_t max_bits) {
        this->s.xmm[1] = _mm_set_ss(as_f(max_bits));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void assign_xmm0_from_xmm1() { this->s.xmm[0] = this->s.xmm[1]; }

    bool check_fov_changed(std::uint32_t prev_bits) {
        this->s.xmm[1] = _mm_set_ss(as_f(prev_bits));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], true);
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }

    void finish() {
        this->gp[edi] = this->pop(0x245553u);
        this->gp[esi] = this->pop(0x245554u);
        this->gp[ebx] = this->pop(0x245555u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x245559u, logic::ret_pop_bytes);
        this->publish(0x245559u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == players_table_read || a == game_globals_read || a == clip_far_read) this->gp[edx] = value;
        else if (a == arg_director_read) this->gp[ebx] = value;
        else if (a == user_index_read || a == clip_near_read || a == arg_fov_cache_read) this->gp[ecx] = value;
        else if (a == player_mapping_read || a == player_control_globals_read || a == players_data_second_read
                 || a == arg_camera_out_read) this->gp[esi] = value;
        else if (a == players_data_first_read || a == player_unit_first_read) this->gp[edi] = value;
        else if (a == user_player_datum_read || a == user_player_second_read || a == player_unit_second_read
                 || a == camera_defaults_ptr_read || a == user_index_fov_read || a == camera_fov_reread) this->gp[eax] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::vehicle_director_update_camera_fov::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class UpdatePose, class QueryFov>
bool bridge(State &s, Reference reference, Route route, UpdatePose update_pose, QueryFov query_fov) {
    return run_owner(s, 0x245400u, 0x245559u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, UpdatePose, QueryFov>(v, c, t, route, update_pose, query_fov);
        });
}
} // namespace halo2::native_vehicle_director_update_camera_fov_detail

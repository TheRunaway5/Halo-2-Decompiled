#pragma once
// Boundary adapter for object sound spatial dispatch and plane occlusion, 18C1F0
// (native_tu15_object_sound_spatial_dispatch_systems.hpp).
// ABI: EBX = sound_pos_ptr, stack [esp+4]=obj_handle, [esp+8]=sound_tag,
// [esp+0xC]=scale_bits -> void (RET 12).
// HALO2_REFERENCE_OBJECT_SOUND_SPATIAL_DISPATCH=1 restores the translated body.
// HALO2_VERIFY_OBJECT_SOUND_SPATIAL_DISPATCH=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_object_sound_spatial_dispatch_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>
#include <cmath>
#include <xmmintrin.h>

namespace halo2::native_object_sound_spatial_dispatch_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_sound_spatial_dispatch;
using Access = logic::object_sound_spatial_dispatch::Access;
using Outcome = logic::object_sound_spatial_dispatch::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_SOUND_SPATIAL_DISPATCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_SOUND_SPATIAL_DISPATCH"); return v; }
enum Branch : unsigned {
    invalid_object_simple,
    tag_flag_simple,
    query_kept_simple,
    env_flag_zero_simple,
    spatial_env_invalid,
    spatial_env_active,
    bsp_empty,
    no_occlusion_tag,
    occlusion_middle,
    occlusion_positive,
    occlusion_negative,
    branch_count,
};
static_assert(unsigned(Outcome::occlusion_negative) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object sound spatial dispatch"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x18c1f5u, // arg_object_read
    0x18c200u, // local_env_init_write
    0x18c206u, // arg_tag_check_read
    0x18c20au, // tag_table_check_read
    0x18c218u, // tag_data_check_read
    0x18c21cu, // tag_flags_read
    0x18c21fu, // local_simple_init_write
    0x18c236u, // local_env_reload_read
    0x18c23au, // local_simple_check_read
    0x18c249u, // env_table_ptr_read
    0x18c254u, // env_active_flag_read
    0x18c264u, // simple_tag_read
    0x18c268u, // simple_scale_read
    0x18c27fu, // spatial_tag_prep_read
    0x18c283u, // spatial_param_a_read
    0x18c28au, // spatial_param_b_read
    0x18c297u, // local_params_flags_init_write
    0x18c2a1u, // bsp_globals_ptr_read
    0x18c2a6u, // bsp_block_count_read
    0x18c2b0u, // bsp_block_ptr_read
    0x18c2bau, // occlusion_tag_read
    0x18c2c6u, // occ_tag_table_read
    0x18c2d4u, // occ_tag_data_read
    0x18c2dbu, // plane_origin_y_read
    0x18c2e4u, // plane_origin_z_read
    0x18c2f7u, // normal_x_read
    0x18c2f9u, // local_nx_write
    0x18c2fdu, // normal_y_read
    0x18c300u, // normal_z_read
    0x18c303u, // local_nx_read
    0x18c309u, // local_ny_write
    0x18c30du, // local_ny_read
    0x18c317u, // local_nz_write
    0x18c31bu, // local_nz_read
    0x18c329u, // plane_origin_x_read
    0x18c336u, // sound_pos_y_read
    0x18c33fu, // sound_pos_z_read
    0x18c34cu, // sound_pos_x_read
    0x18c35cu, // local_dist_write
    0x18c362u, // local_dist_read
    0x18c368u, // plane_threshold_read
    0x18c374u, // occ_mid_a_read
    0x18c377u, // occ_mid_a_write
    0x18c37bu, // occ_mid_b_read
    0x18c37eu, // occ_mid_b_write
    0x18c384u, // plane_zero_read
    0x18c38du, // occ_pos_a_read
    0x18c38fu, // occ_pos_a_write
    0x18c393u, // occ_pos_b_read
    0x18c398u, // occ_neg_a_read
    0x18c39bu, // occ_neg_a_write
    0x18c39fu, // occ_neg_b_read
    0x18c3a2u, // occ_tail_b_write
    0x18c3a6u, // local_params_flags_read
    0x18c3a6u, // local_params_flags_write
    0x18c3abu, // emit_scale_read
    0x18c3afu, // emit_tag_read
    0x18c3b3u, // emit_object_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::emit_object_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t env_table_ptr() const { return this->gp[ebp]; }
    std::uint32_t sound_pos_ptr() const { return this->gp[ebx]; }
    void note(Outcome o) { this->reached(unsigned(o)); }

    void prologue_before_object_read() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x18c1f3u, this->gp[ebp]);
        this->push(0x18c1f4u, this->gp[esi]);
    }

    bool push_edi_and_check_invalid_object(std::uint32_t obj_handle) {
        this->push(0x18c1f9u, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] | logic::invalid_datum, 4);
        this->flags.minus(obj_handle, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_tag_offset(std::uint32_t datum) {
        std::uint32_t off = this->flags.logic(datum & logic::handle_index_mask, 4);
        off = this->flags.shift(off, 4u, 4);
        this->gp[eax] = off;
        return off;
    }

    bool test_tag_simple_flag(std::uint8_t tag_flags) {
        this->flags.logic(tag_flags & logic::tag_simple_flag_mask, 1);
        return !this->flags.zf;
    }

    void call_env_query(std::uint32_t obj_handle, std::uint32_t target) {
        this->gp[eax] = this->gp[esp] + 0x10u;
        this->push(0x18c22au, this->gp[eax]);
        this->gp[ecx] = this->gp[esp] + 0x13u;
        this->push(0x18c22fu, this->gp[ecx]);
        this->push(0x18c230u, obj_handle);
        this->call_routed(route, 0x18c231u, 0x18c236u, target);
    }

    bool is_simple_flag_one(std::uint8_t b) {
        this->flags.minus(b, 1u, 1);
        const std::uint32_t al = this->flags.zf ? 1u : 0u;
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | al;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    bool check_env_index_invalid() {
        this->flags.minus(this->gp[edi], logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_env_index_x9_edx() {
        this->gp[edx] = this->gp[edi] + this->gp[edi] * 8u;
        return this->gp[edx];
    }

    bool is_env_inactive(std::uint8_t active_flag) {
        this->flags.logic(active_flag & active_flag, 1);
        const std::uint32_t al = this->flags.zf ? 1u : 0u;
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | al;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void call_simple_dispatch(std::uint32_t tag_datum, std::uint32_t scale_bits, std::uint32_t target) {
        this->s.xmm[0] = scalar(scale_bits);
        this->push(0x18c26eu, tag_datum);
        this->gp[edx] = this->gp[ebx];
        this->call_routed(route, 0x18c271u, 0x18c276u, target);
    }

    void push_spatial_prepare_args(std::uint32_t prep_tag) {
        this->push(0x18c288u, this->gp[esi]);
        this->push(0x18c289u, prep_tag);
    }

    void setup_spatial_prepare_regs() {
        this->gp[esi] = this->gp[esp] + 0x2cu;
        this->gp[edx] = this->flags.logic(this->gp[edx] | logic::invalid_datum, 4);
    }

    void call_spatial_prepare(std::uint32_t target) {
        this->call_routed(route, 0x18c29cu, 0x18c2a1u, target);
    }

    bool is_nonzero_dword(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return 0u;
    }

    bool is_invalid_datum(std::uint32_t d) {
        this->flags.minus(d, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_env_index_x9_eax() {
        this->gp[eax] = this->gp[edi] + this->gp[edi] * 8u;
        return this->gp[eax];
    }

    void set_xmm1(std::uint32_t bits) { this->s.xmm[1] = scalar(bits); }
    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }
    void set_xmm4(std::uint32_t bits) { this->s.xmm[4] = scalar(bits); }

    std::uint32_t set_env_base_and_normal_ptr(std::uint32_t base) {
        this->gp[eax] = base;
        this->gp[edx] = base + 0x18u;
        return base;
    }

    void mul_xmm1_by_ny(std::uint32_t ny_bits) {
        this->s.xmm[2] = scalar(ny_bits);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[2]);
    }

    void mul_add_plane_z(std::uint32_t nz_bits) {
        this->s.xmm[3] = scalar(nz_bits);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[0]);
    }

    void mul_add_plane_x(std::uint32_t px_bits) {
        this->s.xmm[0] = scalar(px_bits);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[4]);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[0]);
    }

    void mul_sound_y(std::uint32_t sy_bits) {
        this->s.xmm[0] = scalar(sy_bits);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[2]);
    }

    void mul_add_sound_z(std::uint32_t sz_bits) {
        this->s.xmm[2] = scalar(sz_bits);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[3]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
    }

    std::uint32_t finish_signed_distance(std::uint32_t sx_bits) {
        this->s.xmm[2] = scalar(sx_bits);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[4]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[1]);
        return scalar_bits(this->s.xmm[0]);
    }

    void x87_push_abs(std::uint32_t dist_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(dist_bits)));
        this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
        this->s.fp.status &= ~0x200u;
    }

    bool x87_threshold_lt_abs_dist(std::uint32_t thresh_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(thresh_bits)));
        this->s.fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        return this->flags.cf;
    }

    bool dist_gt_zero(std::uint32_t zero_bits) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(zero_bits), false);
        return !this->flags.cf && !this->flags.zf;
    }

    std::uint8_t or_occlusion_flag(std::uint8_t cur) {
        return std::uint8_t(this->flags.logic(cur | logic::occlusion_applied_flag_mask, 1));
    }

    void call_spatial_emit(std::uint32_t scale, std::uint32_t tag, std::uint32_t target) {
        this->push(0x18c3b7u, 0u);
        this->push(0x18c3b9u, logic::invalid_datum);
        this->push(0x18c3bbu, scale);
        this->gp[edx] = this->gp[esp] + 0x30u;
        this->push(0x18c3c0u, this->gp[edx]);
        this->push(0x18c3c1u, 0u);
        this->push(0x18c3c3u, tag);
        this->gp[edi] = logic::spatial_ctx_const;
        this->call_routed(route, 0x18c3c9u, 0x18c3ceu, target);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_object_read || a == normal_x_read || a == normal_y_read || a == emit_object_read)
            this->gp[esi] = value;
        else if (a == arg_tag_check_read || a == simple_tag_read || a == spatial_param_a_read ||
                 a == bsp_globals_ptr_read || a == bsp_block_ptr_read || a == occlusion_tag_read ||
                 a == occ_mid_a_read || a == occ_pos_b_read || a == occ_neg_b_read || a == emit_tag_read)
            this->gp[eax] = value;
        else if (a == tag_table_check_read || a == spatial_tag_prep_read || a == spatial_param_b_read ||
                 a == bsp_block_count_read || a == occ_tag_data_read || a == occ_mid_b_read || a == emit_scale_read)
            this->gp[ecx] = value;
        else if (a == tag_data_check_read || a == occ_tag_table_read || a == normal_z_read ||
                 a == occ_pos_a_read || a == occ_neg_a_read)
            this->gp[edx] = value;
        else if (a == local_env_reload_read)
            this->gp[edi] = value;
        else if (a == env_table_ptr_read)
            this->gp[ebp] = value;
        else if (a == env_active_flag_read)
            this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (value & 0xffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish_simple() {
        this->gp[edi] = this->pop(0x18c276u);
        this->gp[esi] = this->pop(0x18c277u);
        this->gp[ebp] = this->pop(0x18c278u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x18c27cu, logic::ret_pop_bytes);
        this->publish(0x18c27cu);
    }

    void finish_spatial() {
        this->gp[edi] = this->pop(0x18c3ceu);
        this->gp[esi] = this->pop(0x18c3cfu);
        this->gp[ebp] = this->pop(0x18c3d0u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x18c3d4u, logic::ret_pop_bytes);
        this->publish(0x18c3d4u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::object_sound_spatial_dispatch::run(memory, *this);
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x18c1f0u, 0x18c3d4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_object_sound_spatial_dispatch_detail

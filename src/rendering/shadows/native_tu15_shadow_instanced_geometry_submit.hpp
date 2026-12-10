#pragma once
// Boundary adapter for shadow instanced geometry submission, 136030
// (native_tu15_shadow_instanced_geometry_submit_systems.hpp).
// Stack arg: [esp+4] shadow_ctx_ptr; RET 4.
// Calls direct children 135E00 (RET 4), 32CC0C (RET 0), and 2CBD0 (RET 84).
// HALO2_REFERENCE_SHADOW_INSTANCED_GEOMETRY_SUBMIT=1 restores the translated body.
// HALO2_VERIFY_SHADOW_INSTANCED_GEOMETRY_SUBMIT=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "rendering/shadows/native_tu15_shadow_instanced_geometry_submit_systems.hpp"
#include <iterator>

namespace halo2::native_shadow_instanced_geometry_submit_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_shadow_instanced_geometry_submit;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_SHADOW_INSTANCED_GEOMETRY_SUBMIT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_SHADOW_INSTANCED_GEOMETRY_SUBMIT");
    return value;
}

enum Branch : unsigned {
    empty_list,
    enter_loop,
    dist_neg_or_nan,
    dist_nonneg,
    clamp_min_dist,
    keep_dist,
    radius_ge_threshold,
    radius_small_scale,
    fade_below_zero,
    fade_nonneg,
    fade_gt_one,
    fade_le_one,
    high_flag_clear,
    high_flag_set,
    fade_zero_skip,
    fade_nonzero_submit,
    loop_continue,
    loop_done,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Shadow instanced geometry submit"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x136033u, 0x136038u, 0x13603cu, 0x136040u, 0x136043u,
    0x136048u, 0x13605cu, 0x136060u, 0x136063u, 0x136068u,
    0x13606bu, 0x13606fu, 0x136078u, 0x13607cu, 0x136080u,
    0x136086u, 0x136092u, 0x136097u, 0x13609fu, 0x1360a4u,
    0x1360b6u, 0x1360bau, 0x1360c6u, 0x1360dfu, 0x1360efu,
    0x1360f3u, 0x1360f6u, 0x1360fbu, 0x1360feu, 0x136106u,
    0x13610eu, 0x136116u, 0x13611au, 0x136122u, 0x136128u,
    0x13612fu, 0x136137u, 0x13613du, 0x136145u, 0x136152u,
    0x13615au, 0x136165u, 0x13616du, 0x136173u, 0x136177u,
    0x136182u, 0x136186u, 0x136189u, 0x13618cu, 0x136191u,
    0x1361a3u, 0x1361aau, 0x1361b2u, 0x1361b8u, 0x1361c7u,
    0x1361eau, 0x1361eeu, 0x1361f1u, 0x1361f4u, 0x1361f4u,
    0x1361fbu, 0x1361ffu, 0x136202u, 0x136206u, 0x13620du,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class Direct>
struct Adapter : Port<State> {
    Direct &direct_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &direct_in)
        : Port<State>(state, cursor, trace, {}), direct_child(direct_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        using enum Access;
        switch (access) {
        case bsp_ptr_init:
        case list_ptr_init:
        case list_ptr_loop:
        case flags_table_ptr_pre:
        case list_ptr_size:
        case submit_radius_load:
        case submit_extra_dword_load:
        case flags_table_ptr_skip:
        case index_next_load:
            gp[eax] = value;
            break;
        case ctx_arg_init:
        case ctx_arg_loop:
        case ctx_arg_size:
        case ctx_arg_flag:
        case list_ptr_flag:
        case submit_screen_size_load:
        case submit_geo_idx_load:
        case ctx_arg_skip:
        case ctx_arg_next:
        case list_ptr_next:
            gp[ecx] = value;
            break;
        case index_loop_load:
            gp[ebx] = sextend16(value);
            break;
        case geo_indices_ptr:
        case bsp_local_load:
        case extra_table_ptr:
        case flags_table_ptr_flag:
        case submit_fade_dword_load:
        case list_ptr_skip:
            gp[edx] = value;
            break;
        case geo_index_entry:
        case list_count_next:
            gp[edx] = sextend16(value);
            break;
        case inst_geos_ptr:
            gp[edi] = value;
            break;
        case flags_word_pre:
            set_low_word(gp[edx], value);
            break;
        case extra_entry_load:
            set_low_word(gp[eax], value);
            break;
        case center_y_load:
        case small_thresh_load:
        case fade_one_const_load:
            x[1] = _mm_set_ss(fp_math::f(value));
            break;
        case center_z_load:
        case center_x_load:
        case min_dist_load:
        case radius_size_load:
            x[0] = _mm_set_ss(fp_math::f(value));
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }
    std::uint32_t fade_byte_al() const { return this->gp[eax] & 0xffu; }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
    }

    void compare_initial_count(std::uint32_t count) {
        this->flags.minus(count & 0xffffu, 0u, 2);
    }

    bool has_entries() {
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::empty_list);
            return false;
        }
        this->reached(Branch::enter_loop);
        return true;
    }

    void save_callee_regs() {
        auto &gp = this->gp;
        this->push(0x136056u, gp[ebx]);
        this->push(0x136057u, gp[ebp]);
        this->push(0x136058u, gp[esi]);
        this->push(0x136059u, gp[edi]);
    }

    std::uint32_t sextend_loop_index(std::uint32_t) const { return this->gp[ebx]; }
    std::uint32_t load_geo_index(std::uint32_t) const { return this->gp[edx]; }

    std::uint32_t scale_geo_offset(std::uint32_t geo_idx) {
        auto &gp = this->gp;
        gp[esi] = sextend16(geo_idx);
        gp[esi] = this->flags.product(gp[esi], logic::instanced_geo_stride);
        return gp[esi];
    }

    std::uint32_t push_ctx_and_add_geo_base(std::uint32_t ctx, std::uint32_t scaled, std::uint32_t base) {
        this->push(0x13608au, ctx);
        this->gp[esi] = this->flags.plus(scaled, base, 4);
        return this->gp[esi];
    }

    void call_draw_flags() {
        this->call(0x13608du, 0x136092u, 0x135e00u, [&](State &v) { direct_child(v, 0x135e00u); });
    }

    void mul_xmm1(std::uint32_t bits) {
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], _mm_set_ss(fp_math::f(bits)));
    }

    std::uint32_t mul_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t zero_xmm2_and_add_yz(std::uint32_t center_addr) {
        auto &x = this->s.xmm;
        x[2] = _mm_xor_ps(x[2], x[2]);
        this->gp[edi] = center_addr;
        x[1] = ordered_add_ss(x[1], x[0]);
        return center_addr;
    }

    void add_plane_x_and_d(std::uint32_t d_bits) {
        auto &x = this->s.xmm;
        x[1] = ordered_add_ss(x[1], x[0]);
        x[1] = ordered_add_ss(x[1], _mm_set_ss(fp_math::f(d_bits)));
    }

    void abs_dist_and_save_flags() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[1], x[2], false);
        this->gp[ebp] = this->gp[eax];
        if (this->flags.cf) {
            this->reached(Branch::dist_neg_or_nan);
            x[0] = x[2];
            x[0] = _mm_sub_ss(x[0], x[1]);
            x[1] = x[0];
        } else {
            this->reached(Branch::dist_nonneg);
        }
    }

    void clamp_min_dist() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[1], x[0], false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::clamp_min_dist);
            x[1] = x[0];
        } else {
            this->reached(Branch::keep_dist);
        }
    }

    void div_radius_by_dist() {
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], this->s.xmm[1]);
    }

    void compare_small_radius(std::uint32_t radius_bits) {
        this->flags.scalar_compare(this->s.xmm[1], _mm_set_ss(fp_math::f(radius_bits)), false);
    }

    bool is_small_radius() {
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::radius_ge_threshold);
            return false;
        }
        this->reached(Branch::radius_small_scale);
        return true;
    }

    void sub_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(bits)));
    }

    bool fade_below_zero() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[2], x[0], false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::fade_nonneg);
            return false;
        }
        this->reached(Branch::fade_below_zero);
        return true;
    }

    void compare_fade_one() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
    }

    bool fade_le_one() {
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::fade_gt_one);
            return false;
        }
        this->reached(Branch::fade_le_one);
        return true;
    }

    void x87_push_f32(std::uint32_t bits) {
        this->s.fp.push(fp_math::ext(fp_math::f(bits)));
        this->s.fp.status &= ~0x200u;
    }

    void x87_mul_f32(std::uint32_t bits) {
        this->s.fp.st(0) = fp_math::mul(this->s.fp.st(0), fp_math::ext(fp_math::f(bits)));
    }

    void call_ftol2() {
        this->call(0x13617du, 0x136182u, 0x32cc0cu, [&](State &v) { direct_child(v, 0x32cc0cu); });
    }

    void test_high_flag(std::uint32_t high_byte) {
        this->flags.logic((high_byte & 0xffu) & logic::list_flag_high_bit, 1);
    }

    void apply_high_flag_to_draw_flags() {
        auto &gp = this->gp;
        if (!this->flags.zf) {
            this->reached(Branch::high_flag_set);
            gp[ebp] = this->flags.logic(gp[ebp] | logic::draw_flag_flagged, 4);
        } else {
            this->reached(Branch::high_flag_clear);
            gp[ebp] = this->flags.logic(gp[ebp] | logic::draw_flag_fallback, 4);
        }
    }

    bool fade_byte_nonzero() {
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::fade_zero_skip);
            return false;
        }
        this->reached(Branch::fade_nonzero_submit);
        return true;
    }

    void push_submit_prefix(std::uint32_t rad_bits, std::uint32_t center_ptr) {
        this->push(0x1361a6u, rad_bits);
        this->push(0x1361a7u, center_ptr);
        this->push(0x1361a8u, 0u);
    }

    void push_submit_zeros_1() {
        this->push(0x1361aeu, 0u);
        this->push(0x1361b0u, 0u);
    }

    void push_submit_zero_2() {
        this->push(0x1361b6u, 0u);
    }

    void push_submit_mid(std::uint32_t sz_bits) {
        this->push(0x1361bcu, 0u);
        this->push(0x1361beu, 0u);
        this->push(0x1361c0u, 0u);
        this->push(0x1361c2u, 0xffffffffu);
        this->push(0x1361c4u, 0xffffffffu);
        this->push(0x1361c6u, sz_bits);
    }

    void push_submit_tail_and_call(std::uint32_t inst_geo, std::uint32_t fade_dw, std::uint32_t extra_dw) {
        auto &gp = this->gp;
        this->push(0x1361cbu, 0xffffffffu);
        this->push(0x1361cdu, inst_geo);
        this->push(0x1361ceu, fade_dw);
        this->push(0x1361cfu, extra_dw);
        this->push(0x1361d0u, 0u);
        this->push(0x1361d2u, 0u);
        this->push(0x1361d4u, 0xffffffffu);
        this->push(0x1361d6u, 0xffffffffu);
        gp[ebp] = this->flags.logic(gp[ebp] | logic::submit_flag_bits, 4);
        this->push(0x1361deu, gp[ebp]);
        gp[edx] = this->flags.logic(0u, 4);
        gp[eax] = this->flags.logic(0u, 4);
        this->call(0x1361e3u, 0x1361e8u, 0x2cbd0u, [&](State &v) { direct_child(v, 0x2cbd0u); });
    }

    std::uint32_t set_faded_skip_bit(std::uint32_t cur) {
        return this->flags.logic((cur & 0xffu) | logic::faded_skip_bit, 1);
    }

    void set_ebx_skip_addr(std::uint32_t addr) {
        this->gp[ebx] = addr;
    }

    std::uint32_t increment_and_compare(std::uint32_t cur_i, std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(cur_i, 4, false);
        this->flags.minus(gp[eax], gp[edx], 4);
        return gp[eax];
    }

    bool loop_continues() {
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::loop_continue);
            return true;
        }
        this->reached(Branch::loop_done);
        return false;
    }

    void finish_loop() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x136217u);
        gp[esi] = this->pop(0x136218u);
        gp[ebp] = this->pop(0x136219u);
        gp[ebx] = this->pop(0x13621au);
        finish_early();
    }

    void finish_early() {
        auto &gp = this->gp;
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x13621eu, 4u);
        this->publish(0x13621eu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::submit_instanced_geometry(memory, *this);
    }
};

template<class State, class Reference, class Direct>
bool bridge(State &s, Reference reference, Direct direct_child) {
    return run_owner(s, 0x136030u, 0x13621eu, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Direct>{v, cursor, trace, direct_child};
        });
}

} // namespace halo2::native_shadow_instanced_geometry_submit_detail

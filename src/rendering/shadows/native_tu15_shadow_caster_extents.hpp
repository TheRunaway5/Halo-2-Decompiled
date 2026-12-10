#pragma once
// Boundary adapter for shadow caster hierarchy extent walk, 31F40
// (native_tu15_shadow_caster_extents_systems.hpp).
// Stack args: [esp+4] obj_handle, [esp+8] origin_ptr, [esp+12] axis_ptr,
// [esp+16] max_radius_ptr, [esp+20] max_depth_ptr; RET 20. Self-recursive.
// HALO2_REFERENCE_SHADOW_CASTER_EXTENTS=1 restores the translated body.
// HALO2_VERIFY_SHADOW_CASTER_EXTENTS=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "rendering/shadows/native_tu15_shadow_caster_extents_systems.hpp"
#include <bit>
#include <iterator>
#include <stdexcept>

namespace halo2::native_shadow_caster_extents_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_shadow_caster_extents;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_SHADOW_CASTER_EXTENTS");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_SHADOW_CASTER_EXTENTS");
    return value;
}

enum Branch : unsigned {
    null_entry_handle,
    nonnull_entry_handle,
    keep_max_radius,
    update_max_radius,
    keep_max_depth,
    update_max_depth,
    no_child,
    recurse_child,
    sibling_done,
    sibling_continue,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Shadow caster extents"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x31f40u, 0x31f51u, 0x31f56u, 0x31f5bu, 0x31f60u,
    0x31f66u, 0x31f69u, 0x31f6eu, 0x31f73u, 0x31f78u,
    0x31f85u, 0x31f89u, 0x31f8eu, 0x31f93u, 0x31f98u,
    0x31f9du, 0x31fa2u, 0x31fb2u, 0x31fbeu, 0x31fceu,
    0x31fd4u, 0x31fd8u, 0x31fe0u, 0x31fe6u, 0x31feau,
    0x31ff6u, 0x31ffeu, 0x32004u, 0x32008u, 0x3200eu,
    0x32012u, 0x32018u, 0x32021u, 0x32025u, 0x32029u,
    0x3202fu, 0x32033u, 0x32037u, 0x3203bu, 0x32041u,
    0x32045u, 0x3204du, 0x32053u, 0x32058u, 0x3205du,
    0x32061u, 0x32067u, 0x3206cu, 0x32070u, 0x32082u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t single_spill_c1(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    (void)x;
    (void)status;
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

template<class State, class Self>
struct Adapter : Port<State> {
    Self &self_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Self &self_in)
        : Port<State>(state, cursor, trace, {}), self_child(self_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        using enum Access;
        switch (access) {
        case handle_arg:
        case first_child_handle:
            gp[eax] = value;
            break;
        case origin_ptr_arg:
            gp[ebx] = value;
            break;
        case max_radius_ptr_arg:
            gp[ebp] = value;
            break;
        case axis_ptr_arg:
            gp[esi] = value;
            break;
        case headers_array_ptr:
        case max_depth_ptr_arg:
            gp[ecx] = value;
            break;
        case headers_data_ptr:
            gp[edx] = value;
            break;
        case axis_z_for_dot:
        case radius_for_perp:
        case radius_for_axial:
            x[0] = _mm_set_ss(fp_math::f(value));
            break;
        case axis_y_for_dot:
        case axis_x_for_dot:
        case axis_x_for_proj:
            x[4] = _mm_set_ss(fp_math::f(value));
            break;
        case axis_z_for_proj:
            x[6] = _mm_set_ss(fp_math::f(value));
            break;
        case axis_y_for_proj:
            x[5] = _mm_set_ss(fp_math::f(value));
            break;
        case object_ptr:
        case next_sibling_handle:
            gp[edi] = value;
            break;
        case center_y:
            x[2] = _mm_set_ss(fp_math::f(value));
            break;
        case center_z:
            x[3] = _mm_set_ss(fp_math::f(value));
            break;
        case center_x:
            x[1] = _mm_set_ss(fp_math::f(value));
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t entry_arg(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
    }

    bool is_null_entry(std::uint32_t handle) {
        this->flags.minus(handle, logic::null_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::null_entry_handle);
            return true;
        }
        this->reached(Branch::nonnull_entry_handle);
        return false;
    }

    void push_ebx() { this->push(0x31f50u, this->gp[ebx]); }
    void push_ebp() { this->push(0x31f55u, this->gp[ebp]); }
    void push_esi() { this->push(0x31f5au, this->gp[esi]); }
    void push_edi() { this->push(0x31f5fu, this->gp[edi]); }

    std::uint32_t header_slot_offset(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(handle & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax] * 4u;
    }

    void sub_xmm2(std::uint32_t rhs) {
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], _mm_set_ss(fp_math::f(rhs)));
    }
    void sub_xmm3(std::uint32_t rhs) {
        this->s.xmm[3] = _mm_sub_ss(this->s.xmm[3], _mm_set_ss(fp_math::f(rhs)));
    }
    void sub_xmm1(std::uint32_t rhs) {
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], _mm_set_ss(fp_math::f(rhs)));
    }

    void dot_yz() {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(x[4], x[2]);
        x[0] = ordered_mul_ss(x[0], x[3]);
        x[0] = ordered_add_ss(x[0], x[4]);
    }

    void dot_x() {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(x[4], x[1]);
        x[0] = ordered_add_ss(x[0], x[4]);
    }

    std::uint32_t project_yz_and_perp_z() {
        auto &x = this->s.xmm;
        x[6] = ordered_mul_ss(x[6], x[0]);
        x[5] = ordered_mul_ss(x[5], x[0]);
        x[3] = _mm_sub_ss(x[3], x[6]);
        return fp_math::u(_mm_cvtss_f32(x[3]));
    }

    std::uint32_t compute_perp_y() {
        auto &x = this->s.xmm;
        x[2] = _mm_sub_ss(x[2], x[5]);
        return fp_math::u(_mm_cvtss_f32(x[2]));
    }

    std::uint32_t compute_proj_and_perp_x() {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(x[4], x[0]);
        x[1] = _mm_sub_ss(x[1], x[4]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    void x87_push_f32(std::uint32_t bits) {
        this->s.fp.push(fp_math::ext(fp_math::f(bits)));
        this->s.fp.status &= ~0x200u;
    }

    void x87_mul_f32(std::uint32_t bits) {
        this->s.fp.st(0) = fp_math::mul(this->s.fp.st(0), fp_math::ext(fp_math::f(bits)));
    }

    void x87_addp() {
        this->s.fp.st(1) = fp_math::add(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
    }

    void x87_addp_sqrt() {
        this->s.fp.st(1) = fp_math::add(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
        this->s.fp.st(0) = physics_solver_detail::root(this->s.fp.st(0));
    }

    std::uint32_t x87_spill_pop_f32() {
        const std::uint32_t bits = single_spill_c1(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return bits;
    }

    void add_xmm0(std::uint32_t rhs) {
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(rhs)));
    }

    void compare_xmm0(std::uint32_t rhs) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(fp_math::f(rhs)), false);
    }

    bool should_update_max_radius() {
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::keep_max_radius);
            return false;
        }
        this->reached(Branch::update_max_radius);
        return true;
    }

    bool should_update_max_depth() {
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::keep_max_depth);
            return false;
        }
        this->reached(Branch::update_max_depth);
        return true;
    }

    bool has_child(std::uint32_t child) {
        this->flags.minus(child, logic::null_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_child);
            return false;
        }
        this->reached(Branch::recurse_child);
        return true;
    }

    void recurse_child(std::uint32_t child, std::uint32_t origin, std::uint32_t axis,
                       std::uint32_t max_radius, std::uint32_t max_depth) {
        this->push(0x32078u, max_depth);
        this->push(0x32079u, max_radius);
        this->push(0x3207au, axis);
        this->push(0x3207bu, origin);
        this->push(0x3207cu, child);
        this->call(0x3207du, 0x32082u, 0x31f40u, self_child);
    }

    bool has_sibling(std::uint32_t sibling) {
        this->flags.minus(sibling, logic::null_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::sibling_done);
            return false;
        }
        this->reached(Branch::sibling_continue);
        return true;
    }

    std::uint32_t advance_sibling(std::uint32_t sibling) {
        this->gp[eax] = sibling;
        return sibling;
    }

    void finish_full() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x32091u);
        gp[esi] = this->pop(0x32092u);
        gp[ebp] = this->pop(0x32093u);
        gp[ebx] = this->pop(0x32094u);
        finish_early();
    }

    void finish_early() {
        auto &gp = this->gp;
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x32098u, 20u);
        this->publish(0x32098u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::accumulate_shadow_extents(memory, *this);
    }
};

template<class State, class Reference, class Self>
bool bridge(State &s, Reference reference, Self self_child) {
    return run_owner(s, 0x31f40u, 0x32098u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Self>{v, cursor, trace, self_child};
        });
}

} // namespace halo2::native_shadow_caster_extents_detail

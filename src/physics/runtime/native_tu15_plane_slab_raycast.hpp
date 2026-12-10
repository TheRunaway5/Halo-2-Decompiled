#pragma once
// Boundary adapter for convex plane-slab raycast, 307B50
// (native_tu15_plane_slab_raycast_systems.hpp).
// ECX names the shape; stack arguments are [EBP+8] hit_out (returned in EAX),
// [EBP+C] ray, [EBP+10] result (RET 12).
// HALO2_REFERENCE_PLANE_SLAB_RAYCAST=1 restores the translated body.
// HALO2_VERIFY_PLANE_SLAB_RAYCAST=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include "physics/runtime/native_tu15_plane_slab_raycast_systems.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <iterator>
#include <stdexcept>

namespace halo2::native_plane_slab_raycast_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_plane_slab_raycast;
namespace fp_math = halo2::physics_step_detail;
namespace sse = halo2::native_packed_sse;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_PLANE_SLAB_RAYCAST");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_PLANE_SLAB_RAYCAST");
    return value;
}

enum Branch : unsigned {
    empty_planes,
    both_outside,
    enter_update,
    enter_keep,
    both_inside,
    exit_update,
    exit_keep,
    slab_empty,
    miss_nonpos,
    hit,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Plane slab raycast"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x307b59u, 0x307b62u, 0x307b65u, 0x307b68u, 0x307b70u,
    0x307b7au, 0x307b7du, 0x307b80u, 0x307b84u, 0x307b8au,
    0x307b96u, 0x307bccu, 0x307bd0u, 0x307bd4u, 0x307bf4u,
    0x307bf8u, 0x307bfeu, 0x307c10u, 0x307c14u, 0x307c18u,
    0x307c1cu, 0x307c29u, 0x307c37u, 0x307c3bu, 0x307c3fu,
    0x307c43u, 0x307c50u, 0x307c58u, 0x307c5cu, 0x307c73u,
    0x307c77u, 0x307c84u, 0x307c87u, 0x307c92u, 0x307c96u,
    0x307c99u, 0x307c9cu, 0x307c9fu, 0x307ca7u,
};
static_assert(std::size(sites) == unsigned(Access::count));

template<class State>
struct Adapter : Port<State> {
    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace)
        : Port<State>(state, cursor, trace, {}) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case plane_count: gp[edx] = value; break;
        case result_arg: gp[edi] = value; break;
        case initial_fraction:
        case ray_arg:
        case planes_ptr:
        case miss_hit_out_arg:
        case hit_out_arg: gp[eax] = value; break;
        case hit_t_min_load: gp[ecx] = value; break;
        default: break;
        }
    }
    void loaded_vector(Access, std::uint32_t, __m128) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t arg(std::uint32_t offset) const { return this->gp[ebp] + offset; }
    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame() {
        auto &gp = this->gp;
        this->push(0x307b50u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = this->flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = this->flags.minus(gp[esp], 0x28u, 4);
    }

    std::uint32_t decrement_count(std::uint32_t count) {
        return this->gp[edx] = this->flags.increment(count, 4, true);
    }

    void save_callees() {
        this->push(0x307b60u, this->gp[esi]);
        this->push(0x307b61u, this->gp[edi]);
    }

    bool no_planes() {
        if (this->flags.sf) {
            this->reached(empty_planes);
            return true;
        }
        return false;
    }

    void set_ray_from(__m128 v) { this->s.xmm[3] = v; }
    void set_ray_to(__m128 v) { this->s.xmm[4] = v; }
    void set_normal(__m128 v) { this->s.xmm[5] = v; }
    __m128 hit_normal() const { return this->s.xmm[5]; }

    std::uint32_t initial_plane_cursor(std::uint32_t planes, std::uint32_t last_index) {
        auto &gp = this->gp;
        gp[esi] = last_index;
        gp[esi] = this->flags.shift(gp[esi], 4u, 4);
        return gp[esi] = this->flags.plus(gp[esi], planes, 4);
    }

    std::uint32_t eval_d_from(__m128 plane) {
        auto &x = this->s.xmm;
        x[1] = plane;
        x[0] = x[1];
        x[0] = sse::multiply(x[0], x[3]);
        x[7] = x[0];
        x[7] = _mm_shuffle_ps(x[7], x[0], 85);
        x[6] = x[0];
        x[6] = _mm_shuffle_ps(x[6], x[0], 170);
        x[7] = ordered_add_ss(x[7], x[0]);
        x[2] = x[1];
        x[2] = _mm_shuffle_ps(x[2], x[1], 255);
        x[6] = ordered_add_ss(x[6], x[2]);
        x[7] = sse::add(x[7], x[6]);
        x[0] = x[1];
        x[0] = sse::multiply(x[0], x[4]);
        return fp_math::u(_mm_cvtss_f32(x[7]));
    }

    std::uint32_t publish_d_from_slot() {
        auto &x = this->s.xmm;
        this->gp[ecx] = this->gp[esp] + logic::local::d_from;
        x[6] = x[0];
        return this->gp[ecx];
    }

    std::uint32_t eval_d_to() {
        auto &x = this->s.xmm;
        x[6] = _mm_shuffle_ps(x[6], x[0], 170);
        x[6] = ordered_add_ss(x[6], x[2]);
        x[2] = x[0];
        x[2] = _mm_shuffle_ps(x[2], x[0], 85);
        this->gp[eax] = this->gp[esp] + logic::local::d_to;
        x[2] = ordered_add_ss(x[2], x[0]);
        x[2] = sse::add(x[2], x[6]);
        return fp_math::u(_mm_cvtss_f32(x[2]));
    }

    std::uint32_t publish_d_to_slot() const { return this->gp[eax]; }

    void push_x87(std::uint32_t bits) { this->s.fp.push(fp_math::ext(fp_math::f(bits))); }
    void pop_x87() { this->s.fp.pop(); }

    void sub_x87(std::uint32_t bits) {
        auto &top = this->s.fp.st(0);
        top = fp_math::sub(top, fp_math::ext(fp_math::f(bits)));
    }

    void rdiv_x87(std::uint32_t bits) {
        auto &top = this->s.fp.st(0);
        top = physics_solver_detail::divide(fp_math::ext(fp_math::f(bits)), top);
    }

    std::uint32_t spill_x87() const { return fp_math::u(fp_math::spill(this->s.fp.st(0))); }

    void compare_x87_pop(std::uint32_t bits) {
        this->s.fp.comparison(fp_math::ext(fp_math::f(bits)), 1);
    }

    void capture_x87_status() {
        auto &a = this->gp[eax];
        a = (a & 0xffff0000u) | this->s.fp.word();
    }

    bool from_nonnegative_and_capture_to() {
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 1u, 1);
        capture_x87_status();
        return this->flags.zf;
    }

    bool to_also_nonnegative() {
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 1u, 1);
        if (this->flags.zf) {
            this->reached(both_outside);
            return true;
        }
        return false;
    }

    bool to_also_negative() {
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 1u, 1);
        if (!this->flags.zf) {
            this->reached(both_inside);
            return true;
        }
        return false;
    }

    bool should_update_enter() {
        this->s.fp.comparison(this->s.fp.st(1), 1);
        capture_x87_status();
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
        const bool update = !this->flags.pf;
        this->reached(update ? enter_update : enter_keep);
        return update;
    }

    void capture_hit_normal() { this->s.xmm[5] = this->s.xmm[1]; }

    bool should_update_exit() {
        this->s.fp.comparison(this->s.fp.st(1), 1);
        capture_x87_status();
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 0x05u, 1);
        const bool update = this->flags.pf;
        this->reached(update ? exit_update : exit_keep);
        return update;
    }

    bool slab_is_empty() {
        capture_x87_status();
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 0x05u, 1);
        if (!this->flags.pf) {
            this->reached(slab_empty);
            return true;
        }
        return false;
    }

    bool step_plane(std::uint32_t &index, std::uint32_t &cursor) {
        auto &gp = this->gp;
        index = gp[edx] = this->flags.increment(index, 4, true);
        cursor = gp[esi] = this->flags.minus(cursor, 0x10u, 4);
        this->flags.logic(index & index, 4);
        return this->flags.sf == this->flags.of;
    }

    bool has_hit() {
        capture_x87_status();
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 0x05u, 1);
        const bool ok = this->flags.pf;
        this->reached(ok ? hit : miss_nonpos);
        return ok;
    }

    void restore_result_register() { this->gp[edi] = this->pop(0x307ca6u); }

    void finish_miss() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x307c8au);
        gp[esi] = this->pop(0x307c8bu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x307c8eu);
        this->ret(0x307c8fu, 12u);
        this->publish(0x307c8fu);
    }

    void finish_hit() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x307caau);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x307cadu);
        this->ret(0x307caeu, 12u);
        this->publish(0x307caeu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::raycast(memory, *this, this->gp[ecx]);
    }
};

template<class State, class Reference>
bool bridge(State &state, Reference reference) {
    using halo2::physics_contact_runtime_detail::source_load_x87_exception_flags;
    using halo2::physics_contact_runtime_detail::source_x87_exception_flags;
    const auto verify = verify_mode();
    const auto entry_exceptions = verify ? source_x87_exception_flags() : std::uint16_t{0};
    const auto replay = [&](State &original) {
        const auto live_exceptions = source_x87_exception_flags();
        source_load_x87_exception_flags(entry_exceptions);
        try {
            reference(original);
        } catch (...) {
            source_load_x87_exception_flags(live_exceptions);
            throw;
        }
        const auto expected_exceptions = source_x87_exception_flags();
        source_load_x87_exception_flags(live_exceptions);
        if (live_exceptions != expected_exceptions)
            throw std::runtime_error("Native plane slab raycast x87 exceptions differ");
    };
    return run_owner(state, 0x307b50u, 0x307caeu, reference_mode(), verify, coverage(), summary(), replay,
        [](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State>{v, cursor, trace};
        });
}

} // namespace halo2::native_plane_slab_raycast_detail

#pragma once
// Boundary adapter for unit airborne falling scream trigger, E6B30
// (native_tu15_unit_airborne_scream_systems.hpp).
// ESI names the unit object handle (RET 0). Calls direct children BC200 (RET 4)
// and E72E0 (RET 12).
// HALO2_REFERENCE_UNIT_AIRBORNE_SCREAM=1 restores the translated body.
// HALO2_VERIFY_UNIT_AIRBORNE_SCREAM=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity.hpp"
#include "gameplay/units/native_tu15_unit_airborne_scream_systems.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <iterator>

namespace halo2::native_unit_airborne_scream_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_unit_airborne_scream;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_UNIT_AIRBORNE_SCREAM");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_UNIT_AIRBORNE_SCREAM");
    return value;
}

enum Branch : unsigned {
    short_airborne,
    long_airborne,
    slow_fall,
    fast_fall,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Unit airborne scream"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xe6b30u, 0xe6b36u, 0xe6b43u, 0xe6b47u, 0xe6b4eu,
    0xe6b58u, 0xe6b60u, 0xe6b76u, 0xe6b83u, 0xe6b90u,
    0xe6ba4u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend8(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int8_t(raw & 0xffu)));
}

template<class State, class Direct>
struct Adapter : Port<State> {
    Direct &direct_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &direct_in)
        : Port<State>(state, cursor, trace, {}), direct_child(direct_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case object_headers_ptr:
            gp[ecx] = value;
            break;
        case object_data_ptr:
        case game_time_ptr:
            gp[edx] = value;
            break;
        case unit_ptr:
            gp[eax] = value;
            break;
        case airborne_ticks:
            gp[ecx] = sextend8(value);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    std::uint32_t unit_slot_index() {
        auto &gp = this->gp;
        gp[eax] = gp[esi];
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }

    void convert_ticks_to_float(std::uint32_t) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(this->gp[ecx]));
    }

    void scale_airborne_time(std::uint32_t dt_bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(dt_bits)));
    }

    void open_velocity_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], 0x0cu, 4);
    }

    bool airborne_exceeds(std::uint32_t min_bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(fp_math::f(min_bits)), false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::short_airborne);
            return false;
        }
        this->reached(Branch::long_airborne);
        return true;
    }

    void call_direct(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->call(pc, next, target, [&](State &v) { direct_child(v, target); });
    }

    void query_velocity() {
        auto &gp = this->gp;
        this->push(0xe6b69u, 0u);
        gp[ecx] = gp[esp] + 0x04u;
        gp[eax] = gp[esi];
        if (!native_frame_object_velocity::transfer_port(*this, 0xe6b71u, 0xe6b76u))
            call_direct(0xe6b71u, 0xe6b76u, 0xbc200u);
    }

    void square_z(std::uint32_t bits) {
        auto &x = this->s.xmm;
        x[0] = _mm_set_ss(fp_math::f(bits));
        x[1] = x[0];
        x[1] = ordered_mul_ss(x[1], x[0]);
    }

    void square_y(std::uint32_t bits) {
        auto &x = this->s.xmm;
        x[0] = _mm_set_ss(fp_math::f(bits));
        x[2] = x[0];
        x[2] = ordered_mul_ss(x[2], x[0]);
    }

    void accumulate_xy_and_square_x(std::uint32_t bits) {
        auto &x = this->s.xmm;
        x[0] = _mm_set_ss(fp_math::f(bits));
        x[1] = ordered_add_ss(x[1], x[2]);
        x[2] = x[0];
        x[2] = ordered_mul_ss(x[2], x[0]);
        x[1] = ordered_add_ss(x[1], x[2]);
    }

    bool speed_sq_exceeds(std::uint32_t min_bits) {
        this->flags.scalar_compare(this->s.xmm[1], _mm_set_ss(fp_math::f(min_bits)), false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::slow_fall);
            return false;
        }
        this->reached(Branch::fast_fall);
        return true;
    }

    void trigger_scream_event() {
        auto &gp = this->gp;
        this->push(0xe6badu, logic::event_scale_one);
        this->push(0xe6bb2u, logic::event_kind);
        this->push(0xe6bb4u, gp[esi]);
        gp[edx] = logic::event_channel;
        call_direct(0xe6bbau, 0xe6bbfu, 0xe72e0u);
    }

    void finish() {
        this->gp[esp] = this->flags.plus(this->gp[esp], 0x0cu, 4);
        this->ret(0xe6bc2u, 0u);
        this->publish(0xe6bc2u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::run(memory, *this);
    }
};

template<class State, class Reference, class Direct>
bool bridge(State &s, Reference reference, Direct direct_child) {
    return run_owner(s, 0xe6b30u, 0xe6bc2u, reference_mode(), verify_mode(), coverage(), summary(),
                     reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Direct>{v, cursor, trace, direct_child};
                     });
}

} // namespace halo2::native_unit_airborne_scream_detail

#pragma once
// Boundary adapter for 3D vector normalization, 4EFA0
// (native_tu15_vector3_normalize_systems.hpp).
// ECX names the float[3] vector (returned in EAX, RET 0). The spilled squared
// length overwrites the pushed ECX slot and is popped back into ECX on exit.
// HALO2_REFERENCE_VECTOR3_NORMALIZE=1 restores the translated body.
// HALO2_VERIFY_VECTOR3_NORMALIZE=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/effects/native_tu15_particle_birth_observer.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "rendering/effects/native_tu15_vector3_normalize_systems.hpp"
#include <iterator>

namespace halo2::native_vector3_normalize_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_vector3_normalize;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_VECTOR3_NORMALIZE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_VECTOR3_NORMALIZE");
    return value;
}

enum Branch : unsigned { zero_length, scaled, branch_count };

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Vector3 normalize"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x4efa1u, 0x4efa6u, 0x4efabu, 0x4efc9u, 0x4efd4u,
    0x4efddu, 0x4efe2u, 0x4efeau, 0x4efecu, 0x4eff0u,
    0x4eff3u, 0x4eff6u, 0x4eff9u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }
inline std::uint32_t word(__m128 value) { return fp_math::u(_mm_cvtss_f32(value)); }

template<class State, class Spill>
struct Adapter : Port<State> {
    Spill &spill;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Spill &spill_word)
        : Port<State>(state, cursor, trace, {}), spill(spill_word) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t bits) {
        switch (access) {
        case Access::load_y: this->s.xmm[2] = scalar(bits); break;
        case Access::load_z: this->s.xmm[1] = scalar(bits); break;
        case Access::load_x: this->s.xmm[0] = scalar(bits); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void open_frame() { this->push(0x4efa0u, this->gp[ecx]); }
    std::uint32_t scratch_slot() const { return this->gp[esp]; }

    std::uint32_t squared_length(std::uint32_t, std::uint32_t, std::uint32_t) {
        auto &x = this->s.xmm;
        x[3] = x[2];
        x[3] = ordered_mul_ss(x[3], x[2]);
        x[0] = ordered_mul_ss(x[0], x[0]);
        x[2] = x[1];
        x[0] = ordered_add_ss(x[0], x[3]);
        x[2] = ordered_mul_ss(x[2], x[1]);
        x[0] = ordered_add_ss(x[0], x[2]);
        return word(x[0]);
    }

    void test_squared_length(std::uint32_t zero_bits) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(zero_bits), true);
        const auto ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & 0xffff00ffu) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
    }

    void publish_return(std::uint32_t vector) { this->gp[eax] = vector; }

    bool needs_scale() {
        const bool scale = this->flags.pf;
        this->reached(scale ? scaled : zero_length);
        return scale;
    }

    void load_length_root(std::uint32_t squared_bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(squared_bits)));
        fp.st(0) = physics_solver_detail::root(fp.st(0));
    }

    void invert_length(std::uint32_t one_bits) {
        auto &fp = this->s.fp;
        fp.st(0) = physics_solver_detail::divide(fp_math::ext(fp_math::f(one_bits)), fp.st(0));
    }

    void duplicate_scale_x() {
        this->at(0x4efe8u);
        auto &fp = this->s.fp;
        fp.push(fp.st(0));
    }

    void duplicate_scale_y() {
        this->at(0x4efeeu);
        auto &fp = this->s.fp;
        fp.push(fp.st(0));
    }

    std::uint32_t scale_component(std::uint32_t component_bits) {
        auto &fp = this->s.fp;
        fp.st(0) = fp_math::mul(fp.st(0), fp_math::ext(fp_math::f(component_bits)));
        return spill(fp.st(0), fp.status);
    }

    void pop_component() { this->s.fp.pop(); }

    void finish() {
        this->gp[ecx] = this->pop(0x4effcu);
        this->ret(0x4effdu, 0u);
        this->publish(0x4effdu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        try {
            logic::normalize(memory, *this, this->gp[ecx]);
        } catch (...) {
            // A borrowed birth observer can still run into a bad vector
            // page or a full x87 stack. Retain the partial Xbox frame.
            this->s.gp = this->gp;
            this->s.flags = this->flags;
            throw;
        }
    }
};

template<class State, class Reference, class Spill>
bool bridge(State &state, Reference reference, Spill spill) {
    return run_owner(state, 0x4efa0u, 0x4effdu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Spill>{v, cursor, trace, spill};
        }, native_particle_birth_observer_detail::active(state));
}

} // namespace halo2::native_vector3_normalize_detail

#pragma once
// Boundary adapter for Havok body linear impulse accumulator, 324E60
// (native_tu15_body_linear_impulse_systems.hpp).
// ABI: ECX = motion_ptr, [ESP+4] = impulse_vec4_ptr (RET 4).
// HALO2_REFERENCE_BODY_LINEAR_IMPULSE=1 restores the translated body.
// HALO2_VERIFY_BODY_LINEAR_IMPULSE=1 records the native run and replays the
// unmodified translated body against it.
#include "physics/native_tu15_body_linear_impulse_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_body_linear_impulse_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_body_linear_impulse;
using Access = logic::body_linear_impulse::Access;
using Outcome = logic::body_linear_impulse::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BODY_LINEAR_IMPULSE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BODY_LINEAR_IMPULSE"); return v; }
enum Branch : unsigned { accumulated, branch_count };
static_assert(unsigned(Outcome::accumulated) == Branch::accumulated);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Body linear impulse"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x324e63u, 0x324e66u, 0x324e69u, 0x324e73u, 0x324e7du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::accumulator_w_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void open_frame() {
        this->push(0x324e60u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
    }

    std::uint32_t impulse_arg_addr() const { return this->gp[ebp] + 0x8u; }

    void publish_accum(__m128 v) { this->s.xmm[1] = v; }

    void align_stack() {
        this->gp[esp] = this->flags.logic(this->gp[esp] & logic::stack_align_mask, 4);
    }

    void close_frame() {
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x324e89u);
        this->ret(0x324e8au, 4u);
        this->publish(0x324e8au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::impulse_ptr_arg) this->gp[eax] = v;
    }

    void loaded_vector(Access a, std::uint32_t, __m128 v) {
        if (a == Access::impulse_vector_read) this->s.xmm[0] = v;
        else if (a == Access::accumulator_read) this->s.xmm[1] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::body_linear_impulse::apply(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x324e60u, 0x324e8au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_body_linear_impulse_detail

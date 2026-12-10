#pragma once
// Boundary adapter for unit cinematic scale initializer, 380DF0
// (native_tu15_unit_cinematic_scale_init_systems.hpp).
// ABI: void(void) (RET 0); loads scalar float into XMM0.
// HALO2_REFERENCE_UNIT_CINEMATIC_SCALE_INIT=1 restores the translated body.
// HALO2_VERIFY_UNIT_CINEMATIC_SCALE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_unit_cinematic_scale_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_unit_cinematic_scale_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_cinematic_scale_init;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::unit_cinematic_scale_init::Access;
using Outcome = logic::unit_cinematic_scale_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_CINEMATIC_SCALE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_CINEMATIC_SCALE_INIT"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit cinematic scale init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x380df0u, 0x380df8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::target_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void finish() {
        this->ret(0x380e00u, 0u);
        this->publish(0x380e00u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::constant_read) this->s.xmm[0] = _mm_set_ss(fp_math::f(v));
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_cinematic_scale_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x380df0u, 0x380e00u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_unit_cinematic_scale_init_detail

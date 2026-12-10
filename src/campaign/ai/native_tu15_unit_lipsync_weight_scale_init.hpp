#pragma once
// Boundary adapter for unit lipsync weight scale static initializer, 380DD0
// (native_tu15_unit_lipsync_weight_scale_init_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_UNIT_LIPSYNC_WEIGHT_SCALE_INIT=1 restores the translated body.
// HALO2_VERIFY_UNIT_LIPSYNC_WEIGHT_SCALE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_unit_lipsync_weight_scale_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_unit_lipsync_weight_scale_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_lipsync_weight_scale_init;
using Access = logic::unit_lipsync_weight_scale_init::Access;
using Outcome = logic::unit_lipsync_weight_scale_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_LIPSYNC_WEIGHT_SCALE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_LIPSYNC_WEIGHT_SCALE_INIT"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit lipsync weight scale init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x380dd0u, // constant_read
    0x380dd8u, // target_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::target_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t load_scalar_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void finish() {
        this->ret(0x380de0u, 0u);
        this->publish(0x380de0u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_lipsync_weight_scale_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x380dd0u, 0x380de0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_unit_lipsync_weight_scale_init_detail

#pragma once
// Boundary adapter for campaign environment unit-scale global init, 3811B0.
#include "campaign/native_tu15_campaign_environment_init_one_constant_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_environment_init_one_constant_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_environment_init_one_constant;
using Access = logic::campaign_environment_init_one_constant::Access;
using Outcome = logic::campaign_environment_init_one_constant::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_INIT_ONE_CONSTANT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_INIT_ONE_CONSTANT"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment init one constant"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x3811b0u, 0x3811b8u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::scale_global_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::one_const_r) this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void finish() {
        this->ret(0x3811c0u, 0u);
        this->publish(0x3811c0u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_init_one_constant::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x3811b0u, 0x3811c0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_environment_init_one_constant_detail

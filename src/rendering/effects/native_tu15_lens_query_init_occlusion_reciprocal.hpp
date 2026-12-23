#pragma once
// Boundary adapter for lens query occlusion reciprocal initializer, 3803B0.
#include "rendering/effects/native_tu15_lens_query_init_occlusion_reciprocal_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_lens_query_init_occlusion_reciprocal_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_lens_query_init_occlusion_reciprocal;
using Access = logic::lens_query_init_occlusion_reciprocal::Access;
using Outcome = logic::lens_query_init_occlusion_reciprocal::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_INIT_OCCLUSION_RECIPROCAL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_INIT_OCCLUSION_RECIPROCAL"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query init occlusion reciprocal"}; return v; }

inline constexpr std::uint32_t sites[]{0x3803b0u, 0x3803b8u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::global_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t load_to_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    void finish() {
        this->ret(0x3803c0u, 0u);
        this->publish(0x3803c0u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_init_occlusion_reciprocal::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x3803b0u, 0x3803c0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_lens_query_init_occlusion_reciprocal_detail

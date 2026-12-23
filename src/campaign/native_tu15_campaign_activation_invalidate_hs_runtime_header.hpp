#pragma once
// Boundary adapter for campaign activation HS runtime header invalidation (D7360).
// ABI: void -> eax = [0x4ECBF4], writes word [eax] = 0xFFFF, RET 0.
#include "campaign/native_tu15_campaign_activation_invalidate_hs_runtime_header_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_campaign_activation_invalidate_hs_runtime_header_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_invalidate_hs_runtime_header;
using Outcome = logic::campaign_activation_invalidate_hs_runtime_header::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_INVALIDATE_HS_RUNTIME_HEADER");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_INVALIDATE_HS_RUNTIME_HEADER");
    return v;
}
enum Branch : unsigned {
    invalidated,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation invalidate hs runtime header"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    Outcome invalidate_hs_runtime_header() {
        auto &gp = this->gp;
        gp[eax] = this->read(0xd7360u, logic::globals::kHsRuntimeHeaderPtr, 4);
        this->store(0xd7365u, gp[eax], 2, logic::values::kInvalidSentinel);
        this->ret(0xd736au, 0u);
        this->publish(0xd736au);
        return Outcome::invalidated;
    }

    void run() {
        this->reached(unsigned(invalidate_hs_runtime_header()));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0xd7360u, 0xd736au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_activation_invalidate_hs_runtime_header_detail

#pragma once
// Boundary adapter for campaign activation Havok world handle reset (22C9C0).
// ABI: void -> eax = [0x52D688], [eax] = 0xFFFFFFFF, [0x47C904] = 0, RET 0.
#include "campaign/native_tu15_campaign_activation_reset_havok_world_handle_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_campaign_activation_reset_havok_world_handle_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_reset_havok_world_handle;
using Outcome = logic::campaign_activation_reset_havok_world_handle::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_RESET_HAVOK_WORLD_HANDLE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_RESET_HAVOK_WORLD_HANDLE");
    return v;
}
enum Branch : unsigned {
    reset_complete,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation reset havok world handle"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    Outcome reset_havok_world_handle() {
        auto &gp = this->gp;
        gp[eax] = this->read(0x22c9c0u, logic::globals::kHavokWorldHandlePtr, 4);
        this->store(0x22c9c5u, gp[eax], 4, logic::values::kInvalidHandle);
        this->store(0x22c9cbu, logic::globals::kHavokWorldActiveFlag, 4, logic::values::kCleared);
        this->ret(0x22c9d5u, 0u);
        this->publish(0x22c9d5u);
        return Outcome::reset_complete;
    }

    void run() {
        this->reached(unsigned(reset_havok_world_handle()));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x22c9c0u, 0x22c9d5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_activation_reset_havok_world_handle_detail

#pragma once
// Boundary adapter for campaign activation AI campaign difficulty sync (126830).
// ABI: void -> eax = [0x4F2964], cx = [0x474C24], [eax + 0x1248] = cx, RET 0.
#include "campaign/native_tu15_campaign_activation_sync_ai_campaign_difficulty_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_campaign_activation_sync_ai_campaign_difficulty_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_sync_ai_campaign_difficulty;
using Outcome = logic::campaign_activation_sync_ai_campaign_difficulty::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_SYNC_AI_CAMPAIGN_DIFFICULTY");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_SYNC_AI_CAMPAIGN_DIFFICULTY");
    return v;
}
enum Branch : unsigned {
    synced,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation sync ai campaign difficulty"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    Outcome sync_ai_campaign_difficulty() {
        auto &gp = this->gp;
        gp[eax] = this->read(0x126830u, logic::globals::kAiGlobalsPtr, 4);
        const std::uint32_t diff = this->read(0x126835u, logic::globals::kCampaignDifficultyWord, 2) & 0xffffu;
        gp[ecx] = (gp[ecx] & 0xffff0000u) | diff;
        this->store(0x12683cu, gp[eax] + logic::layout::kAiDifficultyOffset, 2, gp[ecx] & 0xffffu);
        this->ret(0x126843u, 0u);
        this->publish(0x126843u);
        return Outcome::synced;
    }

    void run() {
        this->reached(unsigned(sync_ai_campaign_difficulty()));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x126830u, 0x126843u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_activation_sync_ai_campaign_difficulty_detail

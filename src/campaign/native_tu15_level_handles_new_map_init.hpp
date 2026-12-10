#pragma once
// Boundary adapter for level-handles new-map initialization driver, 1A59D0
// (native_tu15_level_handles_new_map_init_systems.hpp).
// ABI: void -> void, direct children 16E600, 1A5960, 1A5F10, 1A6020, RET 0.
// HALO2_REFERENCE_LEVEL_HANDLES_NEW_MAP_INIT=1 restores the translated body.
// HALO2_VERIFY_LEVEL_HANDLES_NEW_MAP_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_level_handles_new_map_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_level_handles_new_map_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_level_handles_new_map_init;
using Access = logic::level_handles_new_map_init::Access;
using Outcome = logic::level_handles_new_map_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LEVEL_HANDLES_NEW_MAP_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LEVEL_HANDLES_NEW_MAP_INIT"); return v; }
enum Branch : unsigned {
    initialized,
    branch_count,
};
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Level handles new map init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1a59d1u, 0x1a59d7u, 0x1a59e0u, 0x1a59e6u, 0x1a59f4u, 0x1a5a01u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::campaign_table_pop_read) + 1u);

template<class State, class ResetChild, class ScanChild, class PopFilteredChild, class PopCampaignChild>
struct Adapter : Port<State> {
    ResetChild &reset_child;
    ScanChild &scan_child;
    PopFilteredChild &pop_filtered_child;
    PopCampaignChild &pop_campaign_child;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            ResetChild &rc, ScanChild &sc, PopFilteredChild &pfc, PopCampaignChild &pcc)
        : Port<State>(s, c, t, {}), reset_child(rc), scan_child(sc),
          pop_filtered_child(pfc), pop_campaign_child(pcc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_esi() { this->push(0x1a59d0u, this->gp[esi]); }
    void call_reset_scenario_table(std::uint32_t target) {
        this->call(0x1a59dbu, 0x1a59e0u, target, reset_child);
    }
    void call_reset_campaign_table(std::uint32_t target) {
        this->call(0x1a59eau, 0x1a59efu, target, reset_child);
    }
    void call_scan_coop_flags(std::uint32_t target) {
        this->call(0x1a59efu, 0x1a59f4u, target, scan_child);
    }
    void call_populate_filtered(std::uint32_t tbl, std::uint32_t kind, std::uint32_t target) {
        this->push(0x1a59f9u, kind);
        this->push(0x1a59fbu, tbl);
        this->call(0x1a59fcu, 0x1a5a01u, target, pop_filtered_child);
    }
    void call_populate_campaign(std::uint32_t tbl, std::uint32_t target) {
        this->push(0x1a5a07u, tbl);
        this->call(0x1a5a08u, 0x1a5a0du, target, pop_campaign_child);
    }
    void finish() {
        this->gp[esi] = this->pop(0x1a5a0du);
        this->ret(0x1a5a0eu, 0u);
        this->publish(0x1a5a0eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case scenario_table_reset_read:
        case campaign_table_reset_read: this->gp[esi] = v; break;
        case scenario_table_pop_read: this->gp[eax] = v; break;
        case campaign_table_pop_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::level_handles_new_map_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ResetChild, class ScanChild, class PopFilteredChild, class PopCampaignChild>
bool bridge(State &s, Reference reference,
            ResetChild reset_child, ScanChild scan_child, PopFilteredChild pop_filtered_child, PopCampaignChild pop_campaign_child) {
    return run_owner(s, 0x1a59d0u, 0x1a5a0eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ResetChild, ScanChild, PopFilteredChild, PopCampaignChild>(
                v, c, t, reset_child, scan_child, pop_filtered_child, pop_campaign_child);
        });
}
} // namespace halo2::native_level_handles_new_map_init_detail

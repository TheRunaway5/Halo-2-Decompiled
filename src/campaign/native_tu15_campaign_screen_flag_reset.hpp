#pragma once
// Boundary adapter for campaign screen active-flag reset, 1FCE0
// (native_tu15_campaign_screen_flag_reset_systems.hpp).
// ABI: void (RET 0).
// HALO2_REFERENCE_CAMPAIGN_SCREEN_FLAG_RESET=1 restores the translated body.
// HALO2_VERIFY_CAMPAIGN_SCREEN_FLAG_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_campaign_screen_flag_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_campaign_screen_flag_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_screen_flag_reset;
using Access = logic::campaign_screen_flag_reset::Access;
using Outcome = logic::campaign_screen_flag_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_SCREEN_FLAG_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_SCREEN_FLAG_RESET"); return v; }
enum Branch : unsigned { null_screen_state, flag_cleared, branch_count };
static_assert(unsigned(Outcome::flag_cleared) == Branch::flag_cleared);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign screen flag reset"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1fce0u, 0x1fce9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::active_flag_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool test_nonnull(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void finish() {
        this->ret(0x1fcf0u, 0u);
        this->publish(0x1fcf0u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::screen_state_ptr_read) this->gp[eax] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_screen_flag_reset::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1fce0u, 0x1fcf0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_screen_flag_reset_detail

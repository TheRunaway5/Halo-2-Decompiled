#pragma once
// Boundary adapter for campaign completion next-map commit handler, 191580
// (native_tu15_campaign_completion_commit_next_map_systems.hpp).
// ABI: eax=options_ptr -> void, optional tail dispatch 5A080, RET 0.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_COMMIT_NEXT_MAP=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_COMMIT_NEXT_MAP=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_commit_next_map_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_campaign_completion_commit_next_map_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_commit_next_map;
using Access = logic::campaign_completion_commit_next_map::Access;
using Outcome = logic::campaign_completion_commit_next_map::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_COMMIT_NEXT_MAP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_COMMIT_NEXT_MAP"); return v; }
enum Branch : unsigned { committed_no_sync, tail_dispatched_null_options, tail_dispatched_non_ui_or_dest, branch_count };
static_assert(unsigned(Outcome::tail_dispatched_non_ui_or_dest) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion commit next map"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x191595u, 0x191595u, 0x19159cu, 0x1915a1u, 0x1915adu,
    0x1915b2u, 0x1915bbu, 0x1915ceu, 0x1915d5u, 0x1915dau,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ui_destination_read) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::session_active_read:
        case Access::suppressed_flag_read:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
            break;
        case Access::session_mode_read: this->gp[eax] = v; break;
        case Access::ui_destination_read: this->gp[ebx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_and_options() {
        this->push(0x191580u, this->gp[ebx]);
        this->gp[ebx] = this->gp[eax];
        return this->gp[ebx];
    }
    bool test_options(std::uint32_t options) {
        this->flags.logic(options & options, 4);
        return !this->flags.zf;
    }
    void begin_options_copy(std::uint32_t options, std::uint32_t &src, std::uint32_t &dst) {
        this->push(0x191587u, this->gp[esi]);
        this->push(0x191588u, this->gp[edi]);
        this->gp[ecx] = 0x446u;
        this->gp[esi] = options;
        this->gp[edi] = logic::kPendingMapDest;
        src = this->gp[esi];
        dst = this->gp[edi];
    }
    void step_movsd(std::uint32_t &src, std::uint32_t &dst, std::uint32_t step4) {
        this->gp[esi] = src + step4;
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        src = this->gp[esi];
        dst = this->gp[edi];
    }
    void end_options_copy() {
        this->gp[edi] = this->pop(0x191597u);
        this->gp[esi] = this->pop(0x191598u);
    }
    std::uint8_t set_is_null_al() {
        const std::uint8_t al = this->flags.zf ? 1u : 0u;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | al;
        return al;
    }
    std::uint32_t call_timestamp() {
        this->push(0x1915a8u, 0x1915adu);
        this->enter(logic::kTimestampTarget, [&](State &v) { route(v, logic::kTimestampTarget, 0x1915a8u, false); });
        return this->gp[eax];
    }
    bool check_session_active(std::uint8_t a) { this->flags.logic(a & a, 1); return !this->flags.zf; }
    bool check_session_mode(std::uint32_t mode) {
        this->flags.minus(mode, 3u, 4);
        if (this->flags.zf) return true;
        this->flags.minus(mode, 8u, 4);
        return this->flags.zf;
    }
    bool test_options_again(std::uint32_t options) {
        this->flags.logic(options & options, 4);
        return !this->flags.zf;
    }
    bool check_not_suppressed(std::uint8_t supp) { this->flags.logic(supp & supp, 1); return this->flags.zf; }
    bool is_ui_game_type(std::uint32_t gtype) { this->flags.minus(gtype, 3u, 4); return this->flags.zf; }
    bool ui_dest_requires_sync(std::uint32_t uidest) {
        this->flags.minus(uidest, 2u, 4);
        if (this->flags.sf != this->flags.of) return true;
        this->flags.minus(uidest, 6u, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void tail_dispatch_sync() {
        this->gp[ebx] = this->pop(0x1915eau);
        this->at(0x1915ebu);
        this->enter(logic::kSessionSyncTailTarget, [&](State &v) { route(v, logic::kSessionSyncTailTarget, 0x1915ebu, true); });
        this->publish(0x1915ebu);
    }
    void finish_ret() {
        this->gp[ebx] = this->pop(0x1915f0u);
        this->ret(0x1915f1u, 0u);
        this->publish(0x1915f1u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_commit_next_map::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x191580u, 0x1915f1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_campaign_completion_commit_next_map_detail

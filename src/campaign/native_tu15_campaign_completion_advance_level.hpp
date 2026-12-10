#pragma once
// Boundary adapter for campaign completion next-level advancer, 191750
// (native_tu15_campaign_completion_advance_level_systems.hpp).
// ABI: void -> void, direct children 154F80, 155190, 64FD0, 191580, 191FB0, RET 0.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_ADVANCE_LEVEL=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_ADVANCE_LEVEL=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_advance_level_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_campaign_completion_advance_level_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_advance_level;
using Access = logic::campaign_completion_advance_level::Access;
using Outcome = logic::campaign_completion_advance_level::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_ADVANCE_LEVEL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_ADVANCE_LEVEL"); return v; }
enum Branch : unsigned { fallback_to_ui, session_blocked_advance, committed_next_level, branch_count };
static_assert(unsigned(Outcome::committed_next_level) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion advance level"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x191760u, 0x191768u, 0x191781u, 0x191781u,
    0x1917b2u, 0x1917c2u, 0x191805u, 0x191812u, 0x191819u, 0x191841u, 0x19185au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::campaign_id_reload_read) + 1u);

template<class State, class Route, class PackChild, class SnapChild, class CheckChild, class CommitChild, class UiChild>
struct Adapter : Port<State> {
    Route &route;
    PackChild &pack_child;
    SnapChild &snap_child;
    CheckChild &check_child;
    CommitChild &commit_child;
    UiChild &ui_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r,
            PackChild &pc, SnapChild &sc, CheckChild &kc, CommitChild &cc, UiChild &uc)
        : Port<State>(s, c, t, {}), route(r), pack_child(pc), snap_child(sc),
          check_child(kc), commit_child(cc), ui_child(uc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::demo_flag_read: this->gp[eax] = v; break;
        case Access::game_globals_read: this->gp[esi] = v; break;
        case Access::campaign_id_read: this->gp[edi] = v; break;
        case Access::map_id_read: this->gp[edx] = v; break;
        case Access::campaign_id_reload_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog_alloca() {
        this->push(0x191750u, this->gp[ebp]);
        this->gp[ebp] = this->gp[Register::esp];
        this->gp[Register::esp] = this->flags.logic(this->gp[Register::esp] & 0xfffffff8u, 4);
        this->gp[eax] = 0x1458u;
        this->call_routed(route, 0x19175bu, 0x191760u, 0x32a660u);
    }
    void save_rbx_rbp_rsi() {
        this->push(0x191765u, this->gp[ebx]);
        this->push(0x191766u, this->gp[ebp]);
        this->push(0x191767u, this->gp[esi]);
    }
    bool prepare_options_copy(std::uint32_t globals, std::uint32_t demo_flag, std::uint32_t &src, std::uint32_t &dst) {
        this->push(0x19176eu, this->gp[edi]);
        this->gp[esi] = this->flags.plus(globals, 8u, 4);
        this->flags.minus(demo_flag, 0xffffffffu, 4);
        this->gp[ecx] = 0x446u;
        this->gp[edi] = this->gp[Register::esp] + 0x350u;
        src = this->gp[esi];
        dst = this->gp[edi];
        return !this->flags.zf;
    }
    void step_movsd(std::uint32_t &src, std::uint32_t &dst, std::uint32_t step4) {
        this->gp[esi] = src + step4;
        this->gp[edi] = dst + step4;
        --this->gp[ecx];
        src = this->gp[esi];
        dst = this->gp[edi];
    }
    void maybe_run_demo_hooks() {
        this->call_routed(route, 0x191785u, 0x19178au, 0x55640u);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        if (!this->flags.zf) return;
        this->gp[eax] = this->gp[Register::esp] + 0x10u;
        this->push(0x191791u, this->gp[eax]);
        this->gp[edx] = this->gp[Register::esp] + 0x354u;
        this->call_routed(route, 0x191799u, 0x19179eu, 0x1acde0u);
        this->push(0x19179eu, 0x45d108u);
        this->push(0x1917a3u, 0x33bu);
        this->gp[ecx] = this->gp[Register::esp] + 0x18u;
        this->push(0x1917acu, this->gp[ecx]);
        this->call_routed(route, 0x1917adu, 0x1917b2u, 0x9b820u);
    }
    bool check_valid_id(std::uint32_t id) {
        this->flags.minus(id, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    std::uint32_t call_find_next_map(std::uint32_t camp_id, std::uint32_t map_id) {
        this->push(0x1917c9u, map_id);
        this->push(0x1917cau, camp_id);
        this->call_routed(route, 0x1917cbu, 0x1917d0u, 0x1a5c80u);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    std::uint32_t call_get_level_info(std::uint32_t camp_id, std::uint32_t next_map) {
        this->push(0x1917dbu, next_map);
        this->push(0x1917dcu, camp_id);
        this->call_routed(route, 0x1917ddu, 0x1917e2u, 0x1a5ab0u);
        return this->gp[eax];
    }
    bool check_level_info(std::uint32_t info) {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->flags.minus(info, this->gp[ebx], 4);
        if (this->flags.zf) return false;
        this->gp[edi] = info + 8u;
        this->flags.minus(this->gp[edi], this->gp[ebx], 4);
        return !this->flags.zf;
    }
    void push_path_copy_args(std::uint32_t) {
        this->push(0x1917f7u, 0x104u);
        this->gp[eax] = this->gp[Register::esp] + 0x370u;
        this->push(0x191803u, this->gp[edi]);
        this->push(0x191804u, this->gp[eax]);
    }
    void call_strncpy() {
        this->call_routed(route, 0x19180cu, 0x191811u, 0x32a4e0u);
    }
    void push_time_arg() { this->push(0x191811u, this->gp[ebx]); }
    std::uint32_t compute_seed() {
        this->call_routed(route, 0x191820u, 0x191825u, 0x32bbaeu);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x10u, 4);
        this->gp[ebx] = this->gp[eax];
        this->call_routed(route, 0x19182au, 0x19182fu, 0x32c075u);
        this->gp[ebp] = this->gp[eax];
        this->call_routed(route, 0x191831u, 0x191836u, 0x33b590u);
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[eax], 4);
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebx], 4);
        this->gp[eax] = this->gp[Register::esp] + 0x350u;
        return this->gp[ebp];
    }
    void call_pack_and_snapshot() {
        this->call(0x191848u, 0x19184du, 0x154f80u, pack_child);
        this->gp[ecx] = this->gp[Register::esp] + 0x350u;
        this->push(0x191854u, this->gp[ecx]);
        this->call(0x191855u, 0x19185au, 0x155190u, snap_child);
    }
    bool call_check_session_allows(std::uint32_t camp_id2, std::uint32_t next_map, std::uint32_t path_ptr) {
        this->push(0x191861u, path_ptr);
        this->push(0x191862u, next_map);
        this->push(0x191863u, camp_id2);
        this->call(0x191864u, 0x191869u, 0x64fd0u, check_child);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return this->flags.zf;
    }
    void call_commit_next_map() {
        this->gp[eax] = this->gp[Register::esp] + 0x350u;
        this->call(0x191874u, 0x191879u, 0x191580u, commit_child);
    }
    void call_return_to_ui() {
        this->push(0x191881u, 7u);
        this->call(0x191883u, 0x191888u, 0x191fb0u, ui_child);
    }
    void epilog_committed() {
        this->gp[edi] = this->pop(0x191879u);
        this->gp[esi] = this->pop(0x19187au);
        this->gp[ebp] = this->pop(0x19187bu);
        this->gp[ebx] = this->pop(0x19187cu);
        this->gp[Register::esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x19187fu);
        this->ret(0x191880u, 0u);
        this->publish(0x191880u);
    }
    void epilog_blocked() { epilog(); }
    void epilog() {
        this->gp[edi] = this->pop(0x191888u);
        this->gp[esi] = this->pop(0x191889u);
        this->gp[ebp] = this->pop(0x19188au);
        this->gp[ebx] = this->pop(0x19188bu);
        this->gp[Register::esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x19188eu);
        this->ret(0x19188fu, 0u);
        this->publish(0x19188fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_advance_level::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class PackChild, class SnapChild, class CheckChild, class CommitChild, class UiChild>
bool bridge(State &s, Reference reference, Route route, PackChild pack_child, SnapChild snap_child,
            CheckChild check_child, CommitChild commit_child, UiChild ui_child) {
    return run_owner(s, 0x191750u, 0x19188fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, PackChild, SnapChild, CheckChild, CommitChild, UiChild>(
                v, c, t, route, pack_child, snap_child, check_child, commit_child, ui_child);
        });
}
} // namespace halo2::native_campaign_completion_advance_level_detail

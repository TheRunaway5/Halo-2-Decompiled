#pragma once
// Boundary adapter for campaign completion return-to-UI handler, 191FB0
// (native_tu15_campaign_completion_return_to_ui_systems.hpp).
// ABI: stdcall(ui_destination) -> void, direct child 191580, RET 4.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_RETURN_TO_UI=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_RETURN_TO_UI=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_return_to_ui_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_campaign_completion_return_to_ui_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_return_to_ui;
using Access = logic::campaign_completion_return_to_ui::Access;
using Outcome = logic::campaign_completion_return_to_ui::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_RETURN_TO_UI"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_RETURN_TO_UI"); return v; }
enum Branch : unsigned { already_in_ui_dispatched, committed_ui_transition, branch_count };
static_assert(unsigned(Outcome::committed_ui_transition) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion return to ui"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x191fbau, 0x191fc3u, 0x191fcdu, 0x191fd3u, 0x192002u, 0x19200fu, 0x19201eu, 0x192026u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ui_dest_write) + 1u);

template<class State, class Route, class CommitChild>
struct Adapter : Port<State> {
    Route &route;
    CommitChild &commit_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, CommitChild &cc)
        : Port<State>(s, c, t, {}), route(r), commit_child(cc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::game_globals_read: this->gp[eax] = v; break;
        case Access::is_active_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::ui_arg_fast_read: this->gp[eax] = v; break;
        case Access::ui_arg_build_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog_alloca() {
        this->gp[eax] = 0x1118u;
        this->call_routed(route, 0x191fb5u, 0x191fbau, 0x32a660u);
    }
    bool check_globals(std::uint32_t g) { this->flags.logic(g & g, 4); return !this->flags.zf; }
    bool check_active(std::uint8_t a) { this->flags.logic(a & a, 1); return !this->flags.zf; }
    bool check_mode_ui(std::uint32_t m) { this->flags.minus(m, 3u, 4); return this->flags.zf; }
    void dispatch_in_ui(std::uint32_t ui_arg) {
        this->push(0x191fdau, ui_arg);
        this->call_routed(route, 0x191fdbu, 0x191fe0u, 0x14af00u);
    }
    void begin_ui_options() {
        this->push(0x191fe9u, this->gp[esi]);
        this->gp[esi] = this->gp[Register::esp] + 4u;
        this->call_routed(route, 0x191feeu, 0x191ff3u, 0x13abf0u);
        this->push(0x191ff3u, 0x104u);
        this->gp[ecx] = this->gp[Register::esp] + 0x24u;
        this->push(0x191ffcu, logic::kMainMenuMapPath);
        this->push(0x192001u, this->gp[ecx]);
    }
    void call_strncpy() {
        this->call_routed(route, 0x19200au, 0x19200fu, 0x32a4e0u);
    }
    void prepare_ui_finalize() {
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0xcu, 4);
        this->gp[eax] = this->gp[esi];
        this->push(0x19201bu, this->gp[eax]);
        this->push(0x19201cu, 1u);
    }
    void call_finalize_and_commit() {
        this->call_routed(route, 0x19202du, 0x192032u, 0x13b120u);
        this->gp[eax] = this->gp[esi];
        this->call(0x192034u, 0x192039u, 0x191580u, commit_child);
        this->gp[esi] = this->pop(0x192039u);
    }
    void leave_frame_fast() {
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x1118u, 4);
        this->ret(0x191fe6u, 4u);
        this->publish(0x191fe6u);
    }
    void leave_frame() {
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x1118u, 4);
        this->ret(0x192040u, 4u);
        this->publish(0x192040u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_return_to_ui::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class CommitChild>
bool bridge(State &s, Reference reference, Route route, CommitChild commit_child) {
    return run_owner(s, 0x191fb0u, 0x192040u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, CommitChild>(v, c, t, route, commit_child);
        });
}
} // namespace halo2::native_campaign_completion_return_to_ui_detail

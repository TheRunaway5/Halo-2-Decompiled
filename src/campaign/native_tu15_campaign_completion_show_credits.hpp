#pragma once
// Boundary adapter for campaign completion credits trigger, 12E490
// (native_tu15_campaign_completion_show_credits_systems.hpp).
// ABI: void -> void, RET 0.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_SHOW_CREDITS=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_SHOW_CREDITS=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_show_credits_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_campaign_completion_show_credits_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_show_credits;
using Access = logic::campaign_completion_show_credits::Access;
using Outcome = logic::campaign_completion_show_credits::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_SHOW_CREDITS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_SHOW_CREDITS"); return v; }
enum Branch : unsigned { already_shown, not_active_campaign, shown_without_string, shown_with_string, branch_count };
static_assert(unsigned(Outcome::shown_with_string) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion show credits"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x12e490u, 0x12e4a3u, 0x12e4afu, 0x12e4b7u, 0x12e4c1u,
    0x12e4ccu, 0x12e4e0u, 0x12e4f2u, 0x12e4f9u, 0x12e502u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ui_tag_read) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::shown_flag_read: this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::game_globals_read: this->gp[eax] = v; break;
        case Access::game_active_read: this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        case Access::local_players_read: this->gp[ecx] = v; break;
        case Access::ui_globals_read: this->gp[eax] = v; break;
        case Access::ui_tag_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_frame() {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x200u, 4);
    }
    bool check_not_shown(std::uint8_t shown) {
        this->flags.logic(shown & shown, 1);
        return this->flags.zf;
    }
    bool mark_shown_prep(std::uint32_t globals) {
        this->flags.logic(globals & globals, 4);
        this->gp[ecx] = 1u;
        return !this->flags.zf;
    }
    bool check_active(std::uint8_t active) {
        this->flags.logic(active & active, 1);
        return !this->flags.zf;
    }
    bool check_campaign_mode(std::uint32_t mode) {
        this->flags.minus(mode, this->gp[ecx], 4);
        return this->flags.zf;
    }
    void call_begin_credits() {
        this->push(0x12e4c6u, this->gp[esi]);
        this->call_routed(route, 0x12e4c7u, 0x12e4ccu, 0x25acb2u);
    }
    std::uint32_t init_slot_scan(std::uint32_t players) {
        this->gp[esi] = this->flags.logic(this->gp[esi] | 0xffffffffu, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->flags.plus(players, 0xcu, 4);
        return this->gp[ecx];
    }
    bool check_slot_handle(std::uint32_t handle, std::uint32_t i) {
        this->flags.minus(handle, 0xffffffffu, 4);
        if (!this->flags.zf) {
            this->gp[esi] = i;
            return true;
        }
        return false;
    }
    std::uint32_t advance_slot(std::uint32_t) {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], 4u, 4);
        this->flags.minus(this->gp[eax], 4u, 4);
        return this->gp[ecx];
    }
    bool test_ui_globals(std::uint32_t ui_globals) {
        this->flags.logic(ui_globals & ui_globals, 4);
        return !this->flags.zf;
    }
    bool check_ui_tag(std::uint32_t tag) {
        this->flags.minus(tag, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    void call_format_string() {
        this->push(0x12e50du, this->gp[edi]);
        this->gp[ecx] = this->gp[Register::esp] + 8u;
        this->push(0x12e512u, this->gp[ecx]);
        this->gp[edi] = logic::kCreditsStringId;
        this->call_routed(route, 0x12e518u, 0x12e51du, 0x1a9d90u);
        this->gp[edi] = this->pop(0x12e51du);
    }
    void call_present_credits() {
        this->gp[edx] = this->gp[Register::esp] + 4u;
        this->push(0x12e522u, this->gp[edx]);
        this->gp[eax] = this->gp[esi];
        this->call_routed(route, 0x12e525u, 0x12e52au, 0x25aaf1u);
        this->gp[esi] = this->pop(0x12e52au);
    }
    void leave_frame() {
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x200u, 4);
        this->ret(0x12e531u, 0u);
        this->publish(0x12e531u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_show_credits::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x12e490u, 0x12e531u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_campaign_completion_show_credits_detail

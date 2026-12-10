#pragma once
// Boundary adapter for campaign completion session level check, 64FD0
// (native_tu15_campaign_completion_check_session_level_systems.hpp).
// ABI: stdcall(3 args on stack) -> al bool, RET 12.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_CHECK_SESSION_LEVEL=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_CHECK_SESSION_LEVEL=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_check_session_level_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_campaign_completion_check_session_level_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_check_session_level;
using Access = logic::campaign_completion_check_session_level::Access;
using Outcome = logic::campaign_completion_check_session_level::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_CHECK_SESSION_LEVEL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_CHECK_SESSION_LEVEL"); return v; }
enum Branch : unsigned { session_inactive, mode_rejected, level_mismatch_allowed, dispatched_session_check, branch_count };
static_assert(unsigned(Outcome::dispatched_session_check) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion check session level"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x64fd0u, 0x64fddu, 0x64fe3u, 0x65001u, 0x65007u, 0x65011u, 0x65015u, 0x6501bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg3_read) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::session_active_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::session_ptr_read: this->gp[esi] = v; break;
        case Access::session_mode_read: this->gp[ecx] = v; break;
        case Access::target_level_read: this->gp[eax] = v; break;
        case Access::current_level_read: break;
        case Access::arg2_read: this->gp[ecx] = v; break;
        case Access::arg1_read: this->gp[edx] = v; break;
        case Access::arg3_read: this->gp[edx] = v; break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool check_active(std::uint8_t active) {
        const std::uint32_t al = this->flags.logic((this->gp[eax] & 0xffu) ^ (this->gp[eax] & 0xffu), 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (al & 0xffu);
        this->flags.logic(active & active, 1);
        return !this->flags.zf;
    }
    void save_esi() { this->push(0x64fdcu, this->gp[esi]); }
    bool mode_in_range(std::uint32_t mode) {
        this->flags.logic(mode & mode, 4);
        if (this->flags.zf) return false;
        this->flags.minus(mode, 2u, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) return false;
        this->flags.minus(mode, 8u, 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) return false;
        this->flags.minus(mode, 2u, 4);
        this->flags.minus(mode, 8u, 4);
        return true;
    }
    bool levels_match(std::uint32_t target_level, std::uint32_t current_level) {
        this->flags.minus(target_level, current_level, 4);
        const std::uint32_t al = this->flags.zf ? 1u : 0u;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | al;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void push_dispatch_args(std::uint32_t arg2, std::uint32_t arg1) {
        this->push(0x65019u, arg2);
        this->push(0x6501au, arg1);
    }
    void dispatch_check(std::uint32_t) {
        this->call_routed(route, 0x6501fu, 0x65024u, logic::kDispatchTarget);
    }
    void finish_inactive() {
        this->ret(0x6502bu, 12u);
        this->publish(0x6502bu);
    }
    void finish_rejected() {
        this->gp[esi] = this->pop(0x6502au);
        this->ret(0x6502bu, 12u);
        this->publish(0x6502bu);
    }
    void finish_allowed() {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->gp[esi] = this->pop(0x6502au);
        this->ret(0x6502bu, 12u);
        this->publish(0x6502bu);
    }
    void finish_dispatched() {
        this->gp[esi] = this->pop(0x65024u);
        this->ret(0x65025u, 12u);
        this->publish(0x65025u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_check_session_level::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x64fd0u, 0x6502bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_campaign_completion_check_session_level_detail

#pragma once
// Boundary adapter for player departure/join notification and sync thunk, 14EAD0
// (native_tu15_player_departure_notify_and_sync_systems.hpp).
// ABI: EAX = info_ptr, ESI = player_handle -> calls 14EBE0, increments count,
// optionally calls 6A8E0, tail-calls 15A950 with EAX = player_handle.
// HALO2_REFERENCE_PLAYER_DEPARTURE_NOTIFY_AND_SYNC=1 restores the translated body.
// HALO2_VERIFY_PLAYER_DEPARTURE_NOTIFY_AND_SYNC=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_player_departure_notify_and_sync_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_player_departure_notify_and_sync_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_player_departure_notify_and_sync;
using Access = logic::player_departure_notify_and_sync::Access;
using Outcome = logic::player_departure_notify_and_sync::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PLAYER_DEPARTURE_NOTIFY_AND_SYNC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PLAYER_DEPARTURE_NOTIFY_AND_SYNC"); return v; }
enum Branch : unsigned {
    tail_dispatched_no_net,
    tail_dispatched_net_suppressed,
    tail_dispatched_net_notified,
    branch_count,
};
static_assert(unsigned(Outcome::tail_dispatched_net_notified) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Player departure notify and sync"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x14ead9u, 0x14eae0u, 0x14eae9u, 0x14eaf2u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::net_context_read) + 1u);

template<class State, class Route, class JoinTailChild> struct Adapter : Port<State> {
    Route &route;
    JoinTailChild &join_tail_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, JoinTailChild &jt)
        : Port<State>(s, c, t, {}), route(r), join_tail_child(jt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void dispatch_player_update(std::uint32_t target) {
        this->push(0x14ead0u, this->gp[eax]);
        this->push(0x14ead1u, 0u);
        this->push(0x14ead3u, this->gp[esi]);
        this->call_routed(route, 0x14ead4u, 0x14ead9u, target);
    }
    void increment_active_count_rmw(std::uint32_t addr) {
        this->at(0x14eadeu);
        const std::uint32_t oldv = this->read(0x14eadeu, addr, 4);
        const std::uint32_t newv = this->flags.increment(oldv, 4, false);
        this->store(0x14eadeu, addr, 4, newv);
    }
    bool is_nonzero8(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    void notify_network_session(std::uint32_t ctx, std::uint32_t target) {
        this->push(0x14eaf8u, this->gp[esi]);
        this->push(0x14eaf9u, ctx);
        this->call_routed(route, 0x14eafau, 0x14eaffu, target);
    }
    void tail_game_engine_join(std::uint32_t target, Outcome out) {
        this->gp[eax] = this->gp[esi];
        this->reached(unsigned(out));
        this->at(0x14eb01u);
        this->enter(target, join_tail_child);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case player_mapping_ptr_read: this->gp[eax] = v; break;
        case net_active_read:
        case net_suppressed_read: this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case net_context_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        (void)logic::player_departure_notify_and_sync::run(memory, *this);
    }
};

template<class State, class Reference, class Route, class JoinTailChild>
bool bridge(State &s, Reference reference, Route route, JoinTailChild join_tail_child) {
    return run_owner(s, 0x14ead0u, 0x14eb01u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, JoinTailChild>(v, c, t, route, join_tail_child);
        });
}
} // namespace halo2::native_player_departure_notify_and_sync_detail

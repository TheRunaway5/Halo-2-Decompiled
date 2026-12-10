#pragma once
// Boundary adapter for session peer transport release, 6C190
// (native_tu15_session_peer_transport_release_systems.hpp).
// ABI: void (EDI = session) -> RET 0.
// HALO2_REFERENCE_SESSION_PEER_TRANSPORT_RELEASE=1 restores the translated body.
// HALO2_VERIFY_SESSION_PEER_TRANSPORT_RELEASE=1 records the native run and replays
// the unmodified translated body against it.
#include "platform/native_tu15_session_peer_transport_release_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_session_peer_transport_release_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_session_peer_transport_release;
using Access = logic::session_peer_transport_release::Access;
using Outcome = logic::session_peer_transport_release::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SESSION_PEER_TRANSPORT_RELEASE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SESSION_PEER_TRANSPORT_RELEASE"); return v; }
enum Branch : unsigned { released, branch_count };
static_assert(unsigned(Outcome::released) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Session peer transport release"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x6c191u, // transport_ptr_read
    0x6c19cu, // transport_ptr_clear
    0x6c1a6u, // transport_peer_index_reset
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void save_esi() { this->push(0x6c190u, this->gp[esi]); }
    std::uint32_t session_ptr() const { return this->gp[edi]; }

    void call_transport_teardown(std::uint32_t target) {
        this->call_routed(route, 0x6c197u, 0x6c19cu, target);
    }

    void finish() {
        this->gp[esi] = this->pop(0x6c1b0u);
        this->ret(0x6c1b1u, 0u);
        this->publish(0x6c1b1u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::transport_ptr_read) this->gp[esi] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::session_peer_transport_release::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x6c190u, 0x6c1b1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_session_peer_transport_release_detail

#pragma once
// Boundary adapter for DirectSound DPC global lock release, 383DCE
// (native_tu15_sound_frontend_dpc_leave_lock_systems.hpp).
// ABI: void -> void (checks fs:[0x58], decrements 0x390C14, calls [0x41B760]), RET 0.
#include "audio/native_tu15_sound_frontend_dpc_leave_lock_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_leave_lock_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_leave_lock;
using Access = logic::sound_frontend_dpc_leave_lock::Access;
using Outcome = logic::sound_frontend_dpc_leave_lock::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_LEAVE_LOCK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_LEAVE_LOCK"); return v; }
enum Branch : unsigned { no_thread_lock, still_locked, released_lock, branch_count };
static_assert(unsigned(Outcome::released_lock) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC leave lock"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x383dceu, 0x383dd8u, 0x383dd8u, 0x383de5u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::release_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t fs_base() const { return this->s.fs_base; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::thread_flag_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool test_zero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    std::uint32_t decrement_depth(std::uint32_t v) {
        return this->flags.increment(v, 4, true);
    }
    bool last_zero() const { return this->flags.zf; }
    void push_mutex_arg(std::uint32_t addr) {
        this->push(0x383de0u, addr);
    }
    void call_release(std::uint32_t target) {
        this->call_routed(route, 0x383de5u, 0x383debu, target);
    }
    void finish() {
        this->ret(0x383debu, 0u);
        this->publish(0x383debu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_leave_lock::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x383dceu, 0x383debu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_leave_lock_detail

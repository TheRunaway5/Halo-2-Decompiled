#pragma once
// Boundary adapter for DirectSound DPC global lock acquisition, 383DA9
// (native_tu15_sound_frontend_dpc_enter_lock_systems.hpp).
// ABI: void -> void (checks fs:[0x58], increments 0x390C14, calls [0x41B75C]), RET 0.
#include "audio/native_tu15_sound_frontend_dpc_enter_lock_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_enter_lock_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_enter_lock;
using Access = logic::sound_frontend_dpc_enter_lock::Access;
using Outcome = logic::sound_frontend_dpc_enter_lock::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_ENTER_LOCK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_ENTER_LOCK"); return v; }
enum Branch : unsigned { no_thread_lock, nested_lock, acquired_lock, branch_count };
static_assert(unsigned(Outcome::acquired_lock) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC enter lock"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x383da9u, 0x383db3u, 0x383db8u, 0x383db8u, 0x383dc7u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::acquire_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t fs_base() const { return this->s.fs_base; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::thread_flag_r || a == Access::lock_count_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool test_zero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    std::uint32_t increment_depth(std::uint32_t v) {
        return this->flags.increment(v, 4, false);
    }
    void push_mutex_arg(std::uint32_t addr) {
        this->push(0x383dc2u, addr);
    }
    void call_acquire(std::uint32_t target) {
        this->call_routed(route, 0x383dc7u, 0x383dcdu, target);
    }
    void finish() {
        this->ret(0x383dcdu, 0u);
        this->publish(0x383dcdu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_enter_lock::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x383da9u, 0x383dcdu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_enter_lock_detail

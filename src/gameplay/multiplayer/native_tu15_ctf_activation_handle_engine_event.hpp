#pragma once
// Boundary adapter for CTF game-engine event dispatcher, 15F5E0
// (native_tu15_ctf_activation_handle_engine_event_systems.hpp).
// ABI: eax=event_code -> tail-dispatch 15C840 / vtable+0xC or RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_HANDLE_ENGINE_EVENT=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_HANDLE_ENGINE_EVENT=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_handle_engine_event_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_handle_engine_event_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_handle_engine_event;
using Access = logic::ctf_activation_handle_engine_event::Access;
using Outcome = logic::ctf_activation_handle_engine_event::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_HANDLE_ENGINE_EVENT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_HANDLE_ENGINE_EVENT"); return v; }
enum Branch : unsigned { ignored_event, event3_tail, event1_return, event1_tail, branch_count };
static_assert(unsigned(Outcome::event1_tail) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation handle engine event"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x15f5edu, 0x15f5f2u, 0x15f5f6u, 0x15f5fcu, 0x15f604u,
    0x15f60au, 0x15f616u, 0x15f61bu, 0x15f624u, 0x15f626u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::tail_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::game_time_r || a == Access::game_globals_r) this->gp[eax] = v;
        else if (a == Access::current_tick_r || a == Access::engine_ptr_r) this->gp[ecx] = v;
        else if (a == Access::engine_globals_r) this->gp[esi] = v;
        else if (a == Access::engine_type_r || a == Access::vtable_r) this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t dec_event(std::uint32_t code) {
        this->gp[eax] = this->flags.increment(code, 4, true);
        return this->gp[eax];
    }
    void sub_event_two(std::uint32_t v) {
        this->gp[eax] = this->flags.minus(v, 2u, 4);
    }
    bool is_zero() const { return this->flags.zf; }
    void tail_notify_round_change() {
        this->at(0x15f5e8u);
        this->enter(logic::kNotifyRoundChangeTarget, [&](State &v) {
            route(v, logic::kNotifyRoundChangeTarget, 0x15f5e8u, true);
        });
    }
    void push_esi() { this->push(0x15f5f5u, this->gp[esi]); }
    void call_reset_player_round_flags() {
        this->push(0x15f5ffu, 0x15f604u);
        this->enter(logic::kResetPlayerRoundFlagsTarget, [&](State &v) {
            route(v, logic::kResetPlayerRoundFlagsTarget, 0x15f5ffu, false);
        });
    }
    bool test_engine_and_pop_esi(std::uint32_t engine) {
        this->flags.logic(engine & engine, 4);
        this->gp[esi] = this->pop(0x15f613u);
        return !this->flags.zf;
    }
    bool is_mode_four_dword(std::uint32_t mode) {
        this->flags.minus(mode, 4u, 4);
        return this->flags.zf;
    }
    void tail_vtable_reset(std::uint32_t fn) {
        this->at(0x15f626u);
        this->enter(fn, [&](State &v) { route(v, fn, 0x15f626u, true); });
    }
    void finish() {
        this->ret(0x15f629u, 0u);
        this->publish(0x15f629u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_handle_engine_event::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x15f5e0u, 0x15f629u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_handle_engine_event_detail

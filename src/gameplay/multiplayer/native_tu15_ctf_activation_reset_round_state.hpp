#pragma once
// Boundary adapter for CTF round state reset orchestrator, 15A560
// (native_tu15_ctf_activation_reset_round_state_systems.hpp).
// ABI: void -> tail-dispatches engine vtable +0xC, RET 0 on early exit.
// HALO2_REFERENCE_CTF_ACTIVATION_RESET_ROUND_STATE=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_RESET_ROUND_STATE=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_reset_round_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_reset_round_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_reset_round_state;
using Access = logic::ctf_activation_reset_round_state::Access;
using Outcome = logic::ctf_activation_reset_round_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_RESET_ROUND_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_RESET_ROUND_STATE"); return v; }
enum Branch : unsigned { no_active_engine, mode4_tail, full_reset_tail, branch_count };
static_assert(unsigned(Outcome::full_reset_tail) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation reset round state"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x15a561u, 0x15a567u, 0x15a56du, 0x15a587u, 0x15a589u, 0x15a58du,
    0x15a593u, 0x15a59au, 0x15a5a8u, 0x15a5aeu, 0x15a5b3u, 0x15a5c9u,
    0x15a5cfu, 0x15a5d5u, 0x15a5f0u, 0x15a5f0u, 0x15a5f3u, 0x15a5f9u,
    0x15a600u, 0x15a609u, 0x15a615u, 0x15a61bu, 0x15a622u, 0x15a625u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::tail_target_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::globals_r0:
        case Access::globals_r1:
        case Access::globals_r2:
            this->gp[esi] = v;
            break;
        case Access::etype_r0:
        case Access::game_globals_r1:
        case Access::engine_r2:
        case Access::etype_r3:
            this->gp[eax] = v;
            break;
        case Access::engine_r0:
        case Access::game_globals_r0:
        case Access::etype_r2:
        case Access::engine_r3:
            this->gp[ecx] = v;
            break;
        case Access::default_timer_r:
            this->gp[edx] = (this->gp[edx] & 0xffff0000u) | (v & 0xffffu);
            break;
        case Access::game_globals_r2:
        case Access::vtable_r:
            this->gp[edx] = v;
            break;
        case Access::active_flag_r:
            this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (v & 0xffu);
            break;
        default:
            break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_esi() { this->push(0x15a560u, this->gp[esi]); }
    bool test_nonnull(std::uint32_t val) {
        this->flags.logic(val & val, 4);
        return !this->flags.zf;
    }
    void finish_early() {
        this->gp[esi] = this->pop(0x15a628u);
        this->ret(0x15a629u, 0u);
        this->publish(0x15a629u);
    }
    void prepare_clear_block(std::uint32_t dst) {
        this->push(0x15a57cu, this->gp[edi]);
        this->gp[eax] = this->flags.logic(0u, 4);
        this->gp[ecx] = logic::kClearSlotCount;
        this->gp[edi] = dst;
    }
    std::uint32_t direction_delta() const {
        return (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
    }
    void step_clear(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }
    void compare_round_zero(std::uint16_t cur_round) {
        this->flags.minus(cur_round, this->gp[eax] & 0xffffu, 2);
    }
    bool round_gt_zero() const {
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    void call_notify_round_change() {
        this->push(0x15a5a3u, 0x15a5a8u);
        this->enter(logic::kNotifyRoundChangeTarget, [&](State &v) {
            route(v, logic::kNotifyRoundChangeTarget, 0x15a5a3u, false);
        });
    }
    bool is_mode_four(std::uint8_t mode) {
        this->flags.minus(mode, 4u, 1);
        return this->flags.zf;
    }
    void call_reset_player_objectives() {
        this->push(0x15a5b9u, 0x15a5beu);
        this->enter(logic::kResetPlayerObjectivesTarget, [&](State &v) {
            route(v, logic::kResetPlayerObjectivesTarget, 0x15a5b9u, false);
        });
    }
    void call_clear_objective_markers(std::uint32_t markers_ptr) {
        this->gp[edi] = markers_ptr;
        this->push(0x15a5c4u, 0x15a5c9u);
        this->enter(logic::kClearObjectiveMarkersTarget, [&](State &v) {
            route(v, logic::kClearObjectiveMarkersTarget, 0x15a5c4u, false);
        });
    }
    std::uint32_t compute_stats_ptr(std::uint32_t p) {
        this->gp[eax] = p;
        return p;
    }
    void call_flush_round_stats(std::uint32_t stats_ptr) {
        this->push(0x15a5eau, stats_ptr);
        this->push(0x15a5ebu, 0x15a5f0u);
        this->enter(logic::kFlushRoundStatsTarget, [&](State &v) {
            route(v, logic::kFlushRoundStatsTarget, 0x15a5ebu, false);
        });
    }
    std::uint32_t or_flag20(std::uint32_t f) {
        return this->flags.logic(f | logic::kEngineRoundResetBit, 4);
    }
    bool is_mode_four_and_pop_edi(std::uint8_t mode) {
        this->flags.minus(mode, 4u, 1);
        this->gp[edi] = this->pop(0x15a5fdu);
        return this->flags.zf;
    }
    bool test_byte_nonzero(std::uint8_t val) {
        this->flags.logic(val & val, 1);
        return !this->flags.zf;
    }
    void call_reset_player_round_flags() {
        this->push(0x15a610u, 0x15a615u);
        this->enter(logic::kResetPlayerRoundFlagsTarget, [&](State &v) {
            route(v, logic::kResetPlayerRoundFlagsTarget, 0x15a610u, false);
        });
    }
    void pop_esi() { this->gp[esi] = this->pop(0x15a624u); }
    void tail_dispatch(std::uint32_t target) {
        this->at(0x15a625u);
        this->enter(target, [&](State &v) { route(v, target, 0x15a625u, true); });
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_reset_round_state::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x15a560u, 0x15a629u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_reset_round_state_detail

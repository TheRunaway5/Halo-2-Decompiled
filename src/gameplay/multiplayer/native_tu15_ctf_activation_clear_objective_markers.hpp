#pragma once
// Boundary adapter for CTF objective marker table reset, 15D750
// (native_tu15_ctf_activation_clear_objective_markers_systems.hpp).
// ABI: edi=markers_base -> void, dispatches BA570(datum), RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_CLEAR_OBJECTIVE_MARKERS=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_CLEAR_OBJECTIVE_MARKERS=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_clear_objective_markers_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_clear_objective_markers_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_clear_objective_markers;
using Access = logic::ctf_activation_clear_objective_markers::Access;
using Outcome = logic::ctf_activation_clear_objective_markers::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_CLEAR_OBJECTIVE_MARKERS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_CLEAR_OBJECTIVE_MARKERS"); return v; }
enum Branch : unsigned { mode4_early, nonzero_round_skip, zero_markers, cleared_markers, branch_count };
static_assert(unsigned(Outcome::cleared_markers) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation clear objective markers"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x15d750u, 0x15d755u, 0x15d75bu, 0x15d767u, 0x15d76fu, 0x15d775u,
    0x15d77cu, 0x15d790u, 0x15d79eu, 0x15d7a6u, 0x15d7adu, 0x15d7b4u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::count_loop_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::scenario_r) this->gp[ebx] = v;
        else if (a == Access::engine_globals_r) this->gp[ecx] = v;
        else if (a == Access::game_globals_r || a == Access::variant_flags_r ||
                 a == Access::count_init_r || a == Access::slot_datum_r || a == Access::count_loop_r) {
            this->gp[eax] = v;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool is_mode_four(std::uint8_t m) {
        this->flags.minus(m, 4u, 1);
        return this->flags.zf;
    }
    bool test_variant_bit3_and_push_ebx(std::uint32_t vflags) {
        this->gp[eax] = this->flags.right(vflags, 3u, 4, false);
        this->flags.logic(this->gp[eax] & 1u, 1);
        this->push(0x15d766u, this->gp[ebx]);
        return !this->flags.zf;
    }
    bool is_round_zero(std::uint16_t cur_round) {
        this->flags.minus(cur_round, 0u, 2);
        return this->flags.zf;
    }
    bool enter_marker_loop(std::uint32_t count) {
        this->push(0x15d782u, this->gp[ebp]);
        this->gp[ebp] = this->flags.logic(0u, 4);
        this->flags.logic(count & count, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) return false;
        this->push(0x15d789u, this->gp[esi]);
        this->gp[esi] = this->flags.logic(0u, 4);
        return true;
    }
    bool is_invalid(std::uint32_t d) {
        this->flags.minus(d, logic::kInvalidDatum, 4);
        return this->flags.zf;
    }
    void call_delete_object(std::uint32_t datum) {
        this->push(0x15d798u, datum);
        this->call_routed(route, 0x15d799u, 0x15d79eu, logic::kDeleteObjectTarget);
    }
    std::uint32_t inc_ebp(std::uint32_t v) {
        this->gp[ebp] = this->flags.increment(v, 4, false);
        return this->gp[ebp];
    }
    std::uint32_t sext_bp_to_esi(std::uint32_t v) {
        const std::uint32_t se = std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
        this->gp[esi] = se;
        return se;
    }
    bool lt_count(std::uint32_t idx, std::uint32_t count) {
        this->flags.minus(idx, count, 4);
        return this->flags.sf != this->flags.of;
    }
    void finish_no_pop() {
        this->ret(0x15d7c4u, 0u);
        this->publish(0x15d7c4u);
    }
    void finish_pop_ebx() {
        this->gp[ebx] = this->pop(0x15d7c3u);
        finish_no_pop();
    }
    void finish_pop_ebp_ebx() {
        this->gp[ebp] = this->pop(0x15d7c2u);
        finish_pop_ebx();
    }
    void finish_pop_all() {
        this->gp[esi] = this->pop(0x15d7c1u);
        finish_pop_ebp_ebx();
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_clear_objective_markers::run(memory, *this, this->gp[edi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x15d750u, 0x15d7c4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_clear_objective_markers_detail

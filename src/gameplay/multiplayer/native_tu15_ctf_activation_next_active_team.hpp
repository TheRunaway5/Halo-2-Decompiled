#pragma once
// Boundary adapter for CTF next active team cyclic search, 164930
// (native_tu15_ctf_activation_next_active_team_systems.hpp).
// ABI: ecx=start_team -> eax=next active team or -1, leaf, RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_NEXT_ACTIVE_TEAM=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_NEXT_ACTIVE_TEAM=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_next_active_team_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_next_active_team_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_next_active_team;
using Access = logic::ctf_activation_next_active_team::Access;
using Outcome = logic::ctf_activation_next_active_team::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_NEXT_ACTIVE_TEAM"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_NEXT_ACTIVE_TEAM"); return v; }
enum Branch : unsigned { not_found, found_team, branch_count };
static_assert(unsigned(Outcome::found_team) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation next active team"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x164931u, 0x164937u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::team_mask_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::globals_r) this->gp[esi] = v;
        else this->gp[esi] = v & 0xffffu;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_esi() { this->push(0x164930u, this->gp[esi]); }
    void init_search() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->push(0x16493eu, this->gp[edi]);
        this->gp[edx] = this->flags.logic(0u, 4);
    }
    std::uint32_t advance_team(std::uint32_t cur) {
        cur = this->flags.increment(cur, 4, false);
        this->flags.minus(cur, logic::kTeamCount, 4);
        if (this->flags.zf) {
            cur = this->flags.logic(0u, 4);
        }
        this->gp[ecx] = cur;
        return cur;
    }
    bool test_team_bit(std::uint16_t mask, std::uint32_t team) {
        this->gp[edi] = this->flags.shift(1u, std::uint8_t(team & 0xffu), 4);
        this->flags.logic(std::uint32_t(mask) & this->gp[edi], 4);
        return !this->flags.zf;
    }
    bool step_counter(std::uint32_t &step) {
        step = this->flags.increment(step, 4, false);
        this->gp[edx] = step;
        this->flags.minus(step, logic::kMaxSteps, 4);
        return this->flags.sf != this->flags.of;
    }
    void finish_not_found() {
        this->gp[edi] = this->pop(0x16495au);
        this->gp[esi] = this->pop(0x16495bu);
        this->ret(0x16495cu, 0u);
        this->publish(0x16495cu);
    }
    void finish_found(std::uint32_t team) {
        this->gp[edi] = this->pop(0x16495du);
        this->gp[eax] = team;
        this->gp[esi] = this->pop(0x164960u);
        this->ret(0x164961u, 0u);
        this->publish(0x164961u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_next_active_team::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x164930u, 0x164961u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ctf_activation_next_active_team_detail

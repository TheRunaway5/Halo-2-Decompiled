#pragma once
// Boundary adapter for dialogue team hostility check, 217310
// (native_tu15_dialogue_team_hostile_systems.hpp).
// ABI: AX = int16 team_id (RET 0); returns 0 (allied) or 1 (hostile) in EAX.
// HALO2_REFERENCE_DIALOGUE_TEAM_HOSTILE=1 restores the translated body.
// HALO2_VERIFY_DIALOGUE_TEAM_HOSTILE=1 records the native run and replays the
// unmodified translated body against it.
#include "campaign/ai/native_tu15_dialogue_team_hostile_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_dialogue_team_hostile_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_dialogue_team_hostile;
using Access = logic::dialogue_team_hostile::Access;
using Outcome = logic::dialogue_team_hostile::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_DIALOGUE_TEAM_HOSTILE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_DIALOGUE_TEAM_HOSTILE"); return v; }
enum Branch : unsigned {
    team_is_player,
    team_none,
    campaign_team_negative,
    campaign_team_oob,
    campaign_allied,
    campaign_hostile,
    mp_allied,
    mp_hostile,
    other_game_mode,
    branch_count
};
static_assert(unsigned(Outcome::other_game_mode) == Branch::other_game_mode);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Dialogue team hostile"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21731cu, 0x217322u, 0x217338u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ai_globals_ptr) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    bool is_player_team(std::uint32_t raw_eax) {
        this->flags.minus(raw_eax & 0xffffu, logic::player_team_id, 2);
        return this->flags.zf != 0;
    }

    bool is_invalid_team(std::uint32_t raw_eax) {
        this->flags.minus(raw_eax & 0xffffu, logic::invalid_team_id, 2);
        return this->flags.zf != 0;
    }

    bool is_campaign_mode(std::uint32_t mode) {
        this->flags.minus(mode, logic::campaign_mode, 4);
        return this->flags.zf != 0;
    }

    bool is_mp_mode(std::uint32_t mode) {
        this->flags.minus(mode, logic::multiplayer_mode, 4);
        return this->flags.zf != 0;
    }

    bool is_team_negative(std::uint32_t raw_eax) {
        const std::uint32_t ax = raw_eax & 0xffffu;
        this->flags.logic(ax & ax, 2);
        return this->flags.sf != this->flags.of;
    }

    bool is_team_ge_limit(std::uint32_t raw_eax) {
        this->flags.minus(raw_eax & 0xffffu, logic::max_campaign_teams, 2);
        return this->flags.sf == this->flags.of;
    }

    void widen_team_to_edx(std::uint32_t raw_eax) {
        this->gp[edx] = logic::widen16(raw_eax);
    }

    bool call_campaign_allegiance(std::uint32_t ai_globals) {
        auto &gp = this->gp;
        gp[edx] = this->flags.shift(gp[edx], 4u, 4);
        gp[eax] = this->flags.plus(ai_globals, logic::ai_allegiance_table_offset, 4);
        gp[edx] = this->flags.increment(gp[edx], 4, false);
        this->push(0x217346u, gp[eax]);
        auto child = [&](State &v) { dispatch(v, logic::campaign_allegiance_target, 0x217347u, false); };
        this->call(0x217347u, 0x21734cu, logic::campaign_allegiance_target, child);
        const std::uint32_t al = gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    bool call_mp_allegiance(std::uint32_t raw_eax) {
        auto &gp = this->gp;
        this->push(0x217353u, 1u);
        this->push(0x217355u, raw_eax);
        auto child = [&](State &v) { dispatch(v, logic::mp_allegiance_target, 0x217356u, false); };
        this->call(0x217356u, 0x21735bu, logic::mp_allegiance_target, child);
        std::uint32_t al = this->flags.minus(0u, gp[eax] & 0xffu, 1);
        set_low_byte(gp[eax], al);
        al = this->flags.borrow(gp[eax] & 0xffu, gp[eax] & 0xffu, 1);
        set_low_byte(gp[eax], al);
        al = this->flags.increment(gp[eax] & 0xffu, 1, false);
        set_low_byte(gp[eax], al);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void return_one() {
        this->gp[eax] = 1u;
        this->ret(0x21736au, 0u);
        this->publish(0x21736au);
    }

    void return_zero() {
        this->gp[eax] = this->flags.logic(0u, 4);
        this->ret(0x21736du, 0u);
        this->publish(0x21736du);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case game_options_ptr:
        case game_mode_read:
            this->gp[ecx] = v;
            break;
        case ai_globals_ptr:
            this->gp[eax] = v;
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::dialogue_team_hostile::check(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x217310u, 0x21736du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_dialogue_team_hostile_detail

#pragma once
// Boundary adapter for AI squad vocalization dialogue gate, 203B60
// (native_tu15_ai_squad_dialogue_gate_systems.hpp).
// ABI: EAX = squad_handle, DI = vocalization_index -> AL = admitted (RET 0).
// HALO2_REFERENCE_AI_SQUAD_DIALOGUE_GATE=1 restores the translated body.
// HALO2_VERIFY_AI_SQUAD_DIALOGUE_GATE=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_squad_dialogue_gate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_ai_squad_dialogue_gate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_squad_dialogue_gate;
using Access = logic::ai_squad_dialogue_gate::Access;
using Outcome = logic::ai_squad_dialogue_gate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_SQUAD_DIALOGUE_GATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_SQUAD_DIALOGUE_GATE"); return v; }
enum Branch : unsigned {
    ungated_dispatched,
    invalid_team_suppressed,
    campaign_team_oob_suppressed,
    campaign_gate_suppressed,
    campaign_gate_dispatched,
    mp_gate_suppressed,
    mp_gate_dispatched,
    other_mode_suppressed,
    other_mode_dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::other_mode_dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI squad dialogue gate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x203b60u, // squads_table_read
    0x203b66u, // squads_data_read
    0x203b8bu, // squad_team_read
    0x203b96u, // game_globals_read
    0x203b9cu, // game_mode_read
    0x203bb2u, // ai_dialogue_globals_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ai_dialogue_globals_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint16_t vocalization_index() const { return std::uint16_t(this->gp[edi] & 0xffffu); }

    std::uint32_t push_and_resolve_squad(std::uint32_t squads_data) {
        this->push(0x203b69u, this->gp[ebx]);
        this->push(0x203b6au, this->gp[esi]);
        const std::uint32_t slot = this->flags.logic(this->gp[eax] & logic::datum_index_mask, 4);
        this->gp[esi] = slot;
        const std::uint32_t off = this->flags.product(slot, logic::squad_stride);
        const std::uint32_t bl = this->gp[ebx] & 0xffu;
        const std::uint32_t zero_bl = this->flags.logic(bl ^ bl, 1);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (zero_bl & 0xffu);
        this->gp[eax] = this->flags.plus(off, squads_data, 4);
        return this->gp[eax];
    }

    bool is_gated_vocalization(std::uint16_t voc) {
        this->flags.minus(voc, logic::gated_vocalization_a, 2);
        if (this->flags.zf) return true;
        this->flags.minus(voc, logic::gated_vocalization_b, 2);
        return this->flags.zf;
    }

    std::uint16_t sext_team(std::uint8_t raw_team) const {
        return std::uint16_t(std::int16_t(std::bit_cast<std::int8_t>(raw_team)));
    }

    bool is_invalid_team(std::uint16_t team16) {
        this->flags.minus(team16, logic::invalid_team, 2);
        return this->flags.zf;
    }

    bool is_campaign_mode(std::uint32_t mode) {
        this->flags.minus(mode, logic::game_mode_campaign, 4);
        return this->flags.zf;
    }

    bool is_campaign_team_oob(std::uint16_t team16) {
        this->flags.logic(team16 & team16, 2);
        if (this->flags.sf != this->flags.of) return true;
        this->flags.minus(team16, logic::max_campaign_teams, 2);
        if (this->flags.sf == this->flags.of) return true;
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(team16)));
        return false;
    }

    void call_campaign_gate(std::uint16_t, std::uint32_t dlg_globals, std::uint32_t target) {
        this->gp[edx] = this->flags.shift(this->gp[edx], 4u, 4);
        this->gp[eax] = this->flags.plus(dlg_globals, logic::campaign_gate_offset, 4);
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->push(0x203bc0u, this->gp[eax]);
        this->call_routed(route, 0x203bc1u, 0x203bc6u, target);
        std::uint32_t al = this->gp[eax] & 0xffu;
        al = this->flags.minus(0u, al, 1);
        al = this->flags.borrow(al, al, 1);
        al = this->flags.increment(al, 1, false);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (al & 0xffu);
    }

    bool is_mp_mode(std::uint32_t mode) {
        this->flags.minus(mode, logic::game_mode_multiplayer, 4);
        return this->flags.zf;
    }

    void call_mp_gate(std::uint32_t target) {
        this->push(0x203bd3u, 1u);
        this->push(0x203bd5u, this->gp[eax]);
        this->call_routed(route, 0x203bd6u, 0x203bdbu, target);
    }

    void eval_other_mode_suppression(std::uint16_t team16) {
        this->flags.minus(team16, 1u, 2);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->flags.zf ? 0u : 1u);
    }

    bool is_suppressed_result() {
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void dispatch_vocalization(std::uint32_t target) {
        this->push(0x203be8u, 0u);
        this->push(0x203beau, 0xffffffffu);
        this->push(0x203becu, this->gp[esi]);
        this->push(0x203bedu, 0xffffffffu);
        this->push(0x203befu, 0xffffffffu);
        this->push(0x203bf1u, this->gp[edi]);
        this->call_routed(route, 0x203bf2u, 0x203bf7u, target);
        this->gp[esi] = this->pop(0x203bf7u);
        this->gp[ebx] = this->pop(0x203bf8u);
        this->ret(0x203bf9u, 0u);
        this->publish(0x203bf9u);
    }

    void finish_suppressed() {
        this->gp[esi] = this->pop(0x203bfau);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x203bfdu);
        this->ret(0x203bfeu, 0u);
        this->publish(0x203bfeu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == squads_table_read || a == game_mode_read) this->gp[ecx] = value;
        else if (a == squads_data_read || a == game_globals_read) this->gp[edx] = value;
        else if (a == squad_team_read) {
            const std::uint16_t sext = std::uint16_t(std::int16_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
            this->gp[eax] = (this->gp[eax] & ~0xffffu) | sext;
        } else if (a == ai_dialogue_globals_read) this->gp[eax] = value;
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_squad_dialogue_gate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x203b60u, 0x203bfeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_ai_squad_dialogue_gate_detail

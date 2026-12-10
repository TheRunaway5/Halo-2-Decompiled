#pragma once
// Boundary adapter for AI team friendliness check, 1E7880
// (native_tu15_ai_teams_friendly_check_systems.hpp).
// Register args: CX = team_a, SI = team_b; returns AL (bool); RET 0.
// Direct child: C1E90 (push bitset_ptr, EDX = bit_index).
// Dispatched child: 160A60 (push ESI, push ECX).
// HALO2_REFERENCE_AI_TEAMS_FRIENDLY_CHECK=1 restores the translated body.
// HALO2_VERIFY_AI_TEAMS_FRIENDLY_CHECK=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_teams_friendly_check_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_teams_friendly_check_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_teams_friendly_check;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_TEAMS_FRIENDLY_CHECK");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_TEAMS_FRIENDLY_CHECK");
    return value;
}

enum Branch : unsigned {
    team_a_invalid,
    team_b_invalid,
    campaign_team_a_neg,
    campaign_team_a_ge16,
    campaign_team_b_neg,
    campaign_team_b_ge16,
    campaign_alliance_query,
    multiplayer_team_query,
    other_mode_equality,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI teams friendly check"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x1e788eu, 0x1e7894u, 0x1e78b5u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class BitTest, class Route>
struct Adapter : Port<State> {
    BitTest &bit_test;
    Route &route_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, BitTest &bit_in, Route &route_in)
        : Port<State>(state, cursor, trace, {}), bit_test(bit_in), route_child(route_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case game_globals_load:
        case game_mode_load:
            gp[edx] = value;
            break;
        case team_relations_load:
            gp[ecx] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool init_and_validate_teams() {
        auto &gp = this->gp;
        gp[eax] = (gp[eax] & 0xffffff00u) | this->flags.logic(0u, 1);
        this->flags.minus(gp[ecx] & 0xffffu, logic::invalid_team, 2);
        if (this->flags.zf) {
            this->reached(Branch::team_a_invalid);
            return false;
        }
        this->flags.minus(gp[esi] & 0xffffu, logic::invalid_team, 2);
        if (this->flags.zf) {
            this->reached(Branch::team_b_invalid);
            return false;
        }
        return true;
    }

    bool is_campaign_mode(std::uint32_t mode) {
        this->flags.minus(mode, logic::mode_campaign, 4);
        return this->flags.zf;
    }

    bool teams_in_campaign_bounds() {
        auto &gp = this->gp;
        this->flags.logic(gp[ecx] & 0xffffu, 2);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::campaign_team_a_neg);
            return false;
        }
        this->flags.minus(gp[ecx] & 0xffffu, logic::max_campaign_teams, 2);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::campaign_team_a_ge16);
            return false;
        }
        this->flags.logic(gp[esi] & 0xffffu, 2);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::campaign_team_b_neg);
            return false;
        }
        this->flags.minus(gp[esi] & 0xffffu, logic::max_campaign_teams, 2);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::campaign_team_b_ge16);
            return false;
        }
        this->reached(Branch::campaign_alliance_query);
        return true;
    }

    void sextend_team_a() {
        this->gp[edx] = sextend16(this->gp[ecx]);
    }

    void call_campaign_alliance_query(std::uint32_t relations) {
        auto &gp = this->gp;
        gp[eax] = sextend16(gp[esi]);
        gp[edx] = this->flags.shift(gp[edx], 4u, 4);
        gp[ecx] = this->flags.plus(relations, logic::alliance_bitset_offset, 4);
        gp[edx] = this->flags.plus(gp[edx], gp[eax], 4);
        this->push(0x1e78c9u, gp[ecx]);
        this->call(0x1e78cau, 0x1e78cfu, 0xc1e90u, bit_test);
        this->ret(0x1e78cfu, 0u);
        this->publish(0x1e78cfu);
    }

    bool is_multiplayer_mode(std::uint32_t mode) {
        this->flags.minus(mode, logic::mode_multiplayer, 4);
        return this->flags.zf;
    }

    void call_mp_team_query() {
        auto &gp = this->gp;
        this->reached(Branch::multiplayer_team_query);
        this->push(0x1e78d5u, gp[esi]);
        this->push(0x1e78d6u, gp[ecx]);
        this->call_routed(route_child, 0x1e78d7u, 0x1e78dcu, 0x160a60u);
        std::uint32_t al = this->flags.minus(0u, gp[eax] & 0xffu, 1);
        al = this->flags.borrow(al, al, 1);
        al = this->flags.increment(al, 1, false);
        gp[eax] = (gp[eax] & 0xffffff00u) | (al & 0xffu);
        this->ret(0x1e78e2u, 0u);
        this->publish(0x1e78e2u);
    }

    void finish_direct_equality() {
        auto &gp = this->gp;
        this->reached(Branch::other_mode_equality);
        this->flags.minus(gp[ecx] & 0xffffu, gp[esi] & 0xffffu, 2);
        gp[eax] = (gp[eax] & 0xffffff00u) | (this->flags.zf ? 1u : 0u);
        this->ret(0x1e78e9u, 0u);
        this->publish(0x1e78e9u);
    }

    void finish_invalid() {
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | this->flags.logic(0u, 1);
        finish_oob();
    }

    void finish_oob() {
        this->ret(0x1e78ecu, 0u);
        this->publish(0x1e78ecu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::check_teams_friendly(memory, *this);
    }
};

template<class State, class Reference, class BitTest, class Route>
bool bridge(State &s, Reference reference, BitTest bit_test, Route route_child) {
    return run_owner(s, 0x1e7880u, 0x1e78ecu, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, BitTest, Route>{v, cursor, trace, bit_test, route_child};
        });
}

} // namespace halo2::native_ai_teams_friendly_check_detail

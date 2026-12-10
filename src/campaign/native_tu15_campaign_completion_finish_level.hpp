#pragma once
// Boundary adapter for campaign/MP level completion dispatcher, 13B3C0
// (native_tu15_campaign_completion_finish_level_systems.hpp).
// ABI: void -> void, direct children 193257, 12E490; direct tail calls 191750, 13B4A0.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_FINISH_LEVEL=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_FINISH_LEVEL=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_finish_level_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_campaign_completion_finish_level_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_finish_level;
using Access = logic::campaign_completion_finish_level::Access;
using Outcome = logic::campaign_completion_finish_level::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_FINISH_LEVEL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_FINISH_LEVEL"); return v; }
enum Branch : unsigned { inactive_or_other_mode, campaign_no_difficulty, campaign_recorded_all_players, multiplayer_end_tail, branch_count };
static_assert(unsigned(Outcome::multiplayer_end_tail) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion finish level"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13b3c0u, 0x13b3c9u, 0x13b3d3u, 0x13b3dfu, 0x13b3f6u, 0x13b3f9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::loop_difficulty_read) + 1u);

template<class State, class RecordChild, class CreditsChild, class AdvanceChild, class MpEndChild>
struct Adapter : Port<State> {
    RecordChild &record_child;
    CreditsChild &credits_child;
    AdvanceChild &advance_child;
    MpEndChild &mp_end_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            RecordChild &rc, CreditsChild &cc, AdvanceChild &ac, MpEndChild &mc)
        : Port<State>(s, c, t, {}), record_child(rc), credits_child(cc), advance_child(ac), mp_end_child(mc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::game_globals_read: this->gp[eax] = v; break;
        case Access::is_active_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::game_mode_read: this->gp[ecx] = v; break;
        case Access::difficulty_read: this->gp[ecx] = v; break;
        case Access::level_index_read:
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
            break;
        case Access::loop_difficulty_read: this->gp[esi] = v; break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool check_globals(std::uint32_t g) { this->flags.logic(g & g, 4); return !this->flags.zf; }
    bool check_active(std::uint8_t a) { this->flags.logic(a & a, 1); return !this->flags.zf; }
    bool is_campaign(std::uint32_t mode) { this->flags.minus(mode, 1u, 4); return this->flags.zf; }
    void check_self_eq(std::uint32_t mode) { this->flags.minus(mode, mode, 4); }
    bool begin_campaign(std::uint32_t globals, std::uint32_t diff) {
        this->flags.minus(diff, 0xffffffffu, 4);
        this->push(0x13b3e5u, this->gp[ebp]);
        this->gp[ebp] = globals + 0x20u;
        return !this->flags.zf;
    }
    void end_campaign_no_diff() {
        this->gp[ebp] = this->pop(0x13b421u);
        this->at(0x13b422u);
        this->enter(0x191750u, advance_child);
        this->publish(0x13b422u);
    }
    std::uint32_t begin_player_loop(std::uint32_t level_addr) {
        this->push(0x13b3ebu, this->gp[ebx]);
        this->push(0x13b3ecu, this->gp[esi]);
        this->push(0x13b3edu, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->gp[ebx] = level_addr;
        return 0u;
    }
    void call_record_player(std::uint16_t, std::uint32_t, std::uint32_t player) {
        this->push(0x13b3fcu, this->gp[eax]);
        this->push(0x13b3fdu, player);
        this->call(0x13b3feu, 0x13b403u, 0x193257u, record_child);
    }
    bool step_player_loop(std::uint32_t &player) {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->flags.logic(this->gp[edi] & this->gp[edi], 4);
        if (this->flags.sf == this->flags.of) {
            this->flags.minus(this->gp[edi], 3u, 4);
            if (this->flags.sf != this->flags.of) {
                this->gp[eax] = this->gp[edi] + 1u;
            }
        }
        this->flags.minus(this->gp[eax], 0xffffffffu, 4);
        this->gp[edi] = this->gp[eax];
        player = this->gp[edi];
        return !this->flags.zf;
    }
    void finish_campaign_recorded() {
        this->call(0x13b419u, 0x13b41eu, 0x12e490u, credits_child);
        this->gp[edi] = this->pop(0x13b41eu);
        this->gp[esi] = this->pop(0x13b41fu);
        this->gp[ebx] = this->pop(0x13b420u);
        this->gp[ebp] = this->pop(0x13b421u);
        this->at(0x13b422u);
        this->enter(0x191750u, advance_child);
        this->publish(0x13b422u);
    }
    bool is_multiplayer(std::uint32_t mode) { this->flags.minus(mode, 2u, 4); return this->flags.zf; }
    void tail_begin_mp_end() {
        this->at(0x13b42cu);
        this->enter(0x13b4a0u, mp_end_child);
        this->publish(0x13b42cu);
    }
    void finish_ret() {
        this->ret(0x13b431u, 0u);
        this->publish(0x13b431u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_finish_level::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class RecordChild, class CreditsChild, class AdvanceChild, class MpEndChild>
bool bridge(State &s, Reference reference, RecordChild record_child, CreditsChild credits_child,
            AdvanceChild advance_child, MpEndChild mp_end_child) {
    return run_owner(s, 0x13b3c0u, 0x13b431u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, RecordChild, CreditsChild, AdvanceChild, MpEndChild>(
                v, c, t, record_child, credits_child, advance_child, mp_end_child);
        });
}
} // namespace halo2::native_campaign_completion_finish_level_detail

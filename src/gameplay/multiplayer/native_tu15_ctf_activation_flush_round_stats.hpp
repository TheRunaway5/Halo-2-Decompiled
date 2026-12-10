#pragma once
// Boundary adapter for CTF round-to-game stats table flush, 1F1A60
// (native_tu15_ctf_activation_flush_round_stats_systems.hpp).
// ABI: stdcall(stats_table_ptr) -> void, leaf, RET 4.
// HALO2_REFERENCE_CTF_ACTIVATION_FLUSH_ROUND_STATS=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_FLUSH_ROUND_STATS=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_flush_round_stats_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_flush_round_stats_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_flush_round_stats;
using Access = logic::ctf_activation_flush_round_stats::Access;
using Outcome = logic::ctf_activation_flush_round_stats::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_FLUSH_ROUND_STATS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_FLUSH_ROUND_STATS"); return v; }
enum Branch : unsigned { flushed_clean, flushed_with_sim_dirty, branch_count };
static_assert(unsigned(Outcome::flushed_with_sim_dirty) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation flush round stats"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1f1a61u, 0x1f1a69u, 0x1f1a75u, 0x1f1a7cu, 0x1f1a80u, 0x1f1a82u,
    0x1f1a88u, 0x1f1a88u, 0x1f1a8cu, 0x1f1a91u, 0x1f1a9bu, 0x1f1a9fu,
    0x1f1aa5u, 0x1f1ab7u, 0x1f1abfu, 0x1f1ac5u, 0x1f1adcu, 0x1f1adfu,
    0x1f1af0u, 0x1f1afeu, 0x1f1afeu, 0x1f1b10u, 0x1f1b20u, 0x1f1b28u,
    0x1f1b28u, 0x1f1b2cu, 0x1f1b31u, 0x1f1b3bu, 0x1f1b4au, 0x1f1b50u,
    0x1f1b5bu, 0x1f1b63u, 0x1f1b69u, 0x1f1b80u, 0x1f1b83u, 0x1f1b94u,
    0x1f1ba2u, 0x1f1ba2u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::t_sim_dirty_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::globals_r: this->gp[ebx] = v; break;
        case Access::arg_table_r0:
        case Access::t_sim_state_r:
        case Access::t_sim_entities_r:
            this->gp[esi] = v; break;
        case Access::p_round_score_r:
        case Access::t_round_score_r:
            this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (v & 0xffffu); break;
        case Access::p_game_globals_r:
        case Access::p_engine_r:
        case Access::p_sim_role_r:
        case Access::p_sim_world_r:
        case Access::t_game_globals_r:
        case Access::t_engine_r:
        case Access::t_sim_role_r:
        case Access::t_sim_world_r:
            this->gp[eax] = v; break;
        case Access::p_keep_round_r:
            this->gp[edx] = (this->gp[edx] & 0xffffff00u) | (v & 0xffu); break;
        case Access::p_etype_r:
        case Access::p_global_sim_r:
            this->gp[edx] = v; break;
        case Access::p_sim_state_r:
        case Access::p_sim_entities_r:
            this->gp[ebp] = v; break;
        case Access::arg_table_r1:
            this->gp[edi] = v; break;
        case Access::t_keep_round_r:
            this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (v & 0xffu); break;
        case Access::t_etype_r:
        case Access::t_global_sim_r:
            this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_ebx() { this->push(0x1f1a60u, this->gp[ebx]); }
    void push_ebp_esi() {
        this->push(0x1f1a67u, this->gp[ebp]);
        this->push(0x1f1a68u, this->gp[esi]);
    }
    std::uint32_t init_player_loop(std::uint32_t table) {
        this->gp[ebp] = this->flags.logic(0u, 4);
        this->gp[ecx] = this->flags.logic(0u, 4);
        this->push(0x1f1a71u, this->gp[edi]);
        this->gp[esi] = this->flags.plus(table, logic::kPlayerRowStride, 4);
        return this->gp[esi];
    }
    bool cmp_round_nonzero_p(std::uint16_t rscore) {
        this->flags.minus(rscore, this->gp[ebp] & 0xffffu, 2);
        return !this->flags.zf;
    }
    std::uint16_t add_u16(std::uint16_t a, std::uint16_t b) {
        return std::uint16_t(this->flags.plus(a, b, 2));
    }
    bool test_byte_nonzero(std::uint8_t b) {
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }
    std::uint32_t shift_one_edi_and_test_engine(std::uint32_t idx, std::uint32_t engine) {
        this->gp[edi] = this->flags.shift(1u, std::uint8_t(idx & 0xffu), 4);
        this->flags.minus(engine, this->gp[ebp], 4);
        return this->flags.zf ? 0u : this->gp[edi];
    }
    bool is_invalid(std::uint32_t d) {
        this->flags.minus(d, logic::kInvalidDatum, 4);
        return this->flags.zf;
    }
    bool is_sim_authority(std::uint32_t role) {
        this->flags.minus(role, 4u, 4);
        if (!this->flags.zf) {
            this->flags.minus(role, 5u, 4);
            if (!this->flags.zf) return false;
        }
        this->flags.minus(role, 3u, 4);
        if (this->flags.zf) return false;
        this->flags.minus(role, 5u, 4);
        return !this->flags.zf;
    }
    std::uint32_t add_eax_2098(std::uint32_t sw) {
        this->gp[eax] = this->flags.plus(sw, 0x2098u, 4);
        return this->gp[eax];
    }
    std::uint32_t mask_sim_edx(std::uint32_t d) {
        this->gp[edx] = this->flags.logic(d & 0x3ffu, 4);
        return this->gp[edx];
    }
    std::uint32_t mask_sim_ecx(std::uint32_t d) {
        this->gp[ecx] = this->flags.logic(d & 0x3ffu, 4);
        return this->gp[ecx];
    }
    bool test_bit4(std::uint8_t b) {
        this->flags.logic(b & 4u, 1);
        return !this->flags.zf;
    }
    std::uint32_t compute_dirty_entry_p(std::uint32_t sim_tbl, std::uint32_t eidx) {
        const std::uint32_t e9 = eidx + eidx * 8u;
        this->gp[edx] = e9;
        this->gp[eax] = 0x14u + sim_tbl + e9 * 4u;
        return this->gp[eax];
    }
    std::uint32_t compute_dirty_entry_t(std::uint32_t sim_tbl, std::uint32_t eidx) {
        const std::uint32_t e9 = eidx + eidx * 8u;
        this->gp[ecx] = e9;
        this->gp[eax] = 0x14u + sim_tbl + e9 * 4u;
        return this->gp[eax];
    }
    std::uint32_t or_mask(std::uint32_t cur, std::uint32_t bit) {
        return this->flags.logic(cur | bit, 4);
    }
    void zero_ebp() {
        this->gp[ebp] = this->flags.logic(0u, 4);
    }
    bool step_player_loop(std::uint32_t &idx, std::uint32_t &cursor) {
        idx = this->flags.increment(idx, 4, false);
        cursor = this->flags.plus(cursor, logic::kPlayerRowStride, 4);
        this->gp[ecx] = idx;
        this->gp[esi] = cursor;
        this->flags.minus(idx, logic::kPlayerRowCount, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t init_team_loop(std::uint32_t table) {
        this->gp[edi] = this->flags.plus(table, logic::kTeamRowsOffset, 4);
        return this->gp[edi];
    }
    bool test_u16_nonzero(std::uint16_t v) {
        this->flags.logic(v & v, 2);
        return !this->flags.zf;
    }
    std::uint32_t shift_team_bit(std::uint32_t t_idx) {
        this->gp[ecx] = 0x10u + t_idx;
        this->gp[edx] = this->flags.shift(1u, std::uint8_t(this->gp[ecx] & 0xffu), 4);
        return this->gp[edx];
    }
    bool test_nonnull(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool step_team_loop(std::uint32_t &idx, std::uint32_t &cursor) {
        idx = this->flags.increment(idx, 4, false);
        cursor = this->flags.plus(cursor, logic::kTeamRowStride, 4);
        this->gp[ebp] = idx;
        this->gp[edi] = cursor;
        this->flags.minus(idx, logic::kTeamRowCount, 4);
        return this->flags.sf != this->flags.of;
    }
    void finish() {
        this->gp[edi] = this->pop(0x1f1bb2u);
        this->gp[esi] = this->pop(0x1f1bb3u);
        this->gp[ebp] = this->pop(0x1f1bb4u);
        this->gp[ebx] = this->pop(0x1f1bb5u);
        this->ret(0x1f1bb6u, 4u);
        this->publish(0x1f1bb6u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_flush_round_stats::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1f1a60u, 0x1f1bb6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ctf_activation_flush_round_stats_detail

#pragma once
// Boundary adapter for multiplayer team result ranking comparator, 19DA60
// (native_tu15_team_result_compare_systems.hpp).
// ABI: [ESP+4] = lhs_idx, [ESP+8] = rhs_idx (RET 12); returns bool in AL.
// HALO2_REFERENCE_TEAM_RESULT_COMPARE=1 restores the translated body.
// HALO2_VERIFY_TEAM_RESULT_COMPARE=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/multiplayer/native_tu15_team_result_compare_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_team_result_compare_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_team_result_compare;
using Access = logic::team_result_compare::Access;
using Outcome = logic::team_result_compare::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEAM_RESULT_COMPARE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEAM_RESULT_COMPARE"); return v; }
enum Branch : unsigned { decided_by_rank, tie_broken_by_score, branch_count };
static_assert(unsigned(Outcome::tie_broken_by_score) == Branch::tie_broken_by_score);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Team result compare"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x19da60u, 0x19da67u, 0x19da71u, 0x19da7cu, 0x19da88u, 0x19da8fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::lhs_score_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    std::uint32_t lhs_arg_addr() const { return this->gp[esp] + 4u; }
    std::uint32_t rhs_arg_addr() const { return this->gp[esp] + 8u; }

    void scale_lhs_3(std::uint32_t idx) { this->gp[ecx] = idx + idx * 2u; }
    void scale_rhs_3(std::uint32_t idx) { this->gp[edx] = idx + idx * 2u; }

    std::uint32_t shift_lhs_offset() {
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 3u, 4);
        return this->gp[ecx];
    }

    std::uint32_t shift_rhs_offset_and_save_esi() {
        this->gp[edx] = this->flags.shift(this->gp[edx], 3u, 4);
        this->push(0x19da7bu, this->gp[esi]);
        return this->gp[edx];
    }

    std::uint32_t sub_ranks_and_restore_esi(std::uint32_t lhs_rank, std::uint32_t rhs_rank) {
        this->gp[eax] = this->flags.minus(lhs_rank, rhs_rank, 4);
        this->gp[esi] = this->pop(0x19da85u);
        return this->gp[eax];
    }

    std::uint32_t sub_scores(std::uint32_t rhs_score, std::uint32_t lhs_score) {
        this->gp[eax] = this->flags.minus(rhs_score, lhs_score, 4);
        return this->gp[eax];
    }

    void finish_gt_bool(std::uint32_t diff) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(0u, 4);
        this->flags.logic(diff & diff, 4);
        const std::uint32_t gt = (!this->flags.zf && (this->flags.sf == this->flags.of)) ? 1u : 0u;
        set_low_byte(gp[edx], gt);
        set_low_byte(gp[eax], gt);
        this->ret(0x19daa1u, logic::stack_cleanup_bytes);
        this->publish(0x19daa1u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case lhs_index_arg:
        case rhs_index_arg:
            gp[eax] = v;
            break;
        case lhs_rank_read:
            gp[eax] = logic::widen8(v);
            break;
        case rhs_rank_read:
            gp[esi] = logic::widen8(v);
            break;
        case rhs_score_read:
            gp[eax] = logic::widen16(v);
            break;
        case lhs_score_read:
            gp[ecx] = logic::widen16(v);
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::team_result_compare::compare(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x19da60u, 0x19daa1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_team_result_compare_detail

#pragma once
// Native TU1.5 multiplayer team result ranking comparator (19DA60).
// Compares two team entries in the team results table at 0x51ED75 (stride 24 =
// (idx * 3) << 3): primary key is signed int8 rank at +0x00, tie-breaker is
// signed int16 score at +0x01 (0x51ED76, reversed order: rhs - lhs); returns
// AL = (diff > 0) (RET 12).
#include <cstddef>
#include <cstdint>

namespace halo2::native_team_result_compare {

inline constexpr std::uint32_t team_results_base = 0x51ed75u;
inline constexpr std::uint32_t team_entry_stride = 24u;
inline constexpr std::uint32_t stack_cleanup_bytes = 12u;

struct TeamResultEntryLayout {
    std::int8_t primary_rank; // +0x00 (0x51ed75)
    std::byte tie_score[2];   // +0x01 (0x51ed76, unaligned int16)
};
static_assert(offsetof(TeamResultEntryLayout, primary_rank) == 0x0u);
static_assert(offsetof(TeamResultEntryLayout, tie_score) == 0x1u);

inline std::uint32_t widen8(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(raw & 0xffu)));
}

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct team_result_compare {
    enum class Access : unsigned {
        lhs_index_arg,
        rhs_index_arg,
        lhs_rank_read,
        rhs_rank_read,
        rhs_score_read,
        lhs_score_read,
    };

    enum class Outcome : unsigned {
        decided_by_rank,
        tie_broken_by_score,
    };

    template<class Memory, class Frame>
    static Outcome compare(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t lhs_idx = memory.load32(lhs_index_arg, frame.lhs_arg_addr());
        frame.scale_lhs_3(lhs_idx);
        const std::uint32_t rhs_idx = memory.load32(rhs_index_arg, frame.rhs_arg_addr());
        frame.scale_rhs_3(rhs_idx);

        const std::uint32_t lhs_off = frame.shift_lhs_offset();
        const std::uint32_t lhs_rank = widen8(memory.load8(lhs_rank_read,
            at(team_results_base + lhs_off, offsetof(TeamResultEntryLayout, primary_rank))));
        const std::uint32_t rhs_off = frame.shift_rhs_offset_and_save_esi();
        const std::uint32_t rhs_rank = widen8(memory.load8(rhs_rank_read,
            at(team_results_base + rhs_off, offsetof(TeamResultEntryLayout, primary_rank))));

        Outcome outcome = Outcome::decided_by_rank;
        std::uint32_t diff = frame.sub_ranks_and_restore_esi(lhs_rank, rhs_rank);
        if (diff == 0u) {
            outcome = Outcome::tie_broken_by_score;
            const std::uint32_t rhs_score = widen16(memory.load16(rhs_score_read,
                at(team_results_base + rhs_off, offsetof(TeamResultEntryLayout, tie_score))));
            const std::uint32_t lhs_score = widen16(memory.load16(lhs_score_read,
                at(team_results_base + lhs_off, offsetof(TeamResultEntryLayout, tie_score))));
            diff = frame.sub_scores(rhs_score, lhs_score);
        }
        frame.finish_gt_bool(diff);
        return outcome;
    }
};

} // namespace halo2::native_team_result_compare

#pragma once
// Native TU1.5 multiplayer player result ranking comparator (19DA10).
// Compares two player entries in the results table at 0x51E3D4 (stride 0xA4):
// primary key is signed int8 place/status at +0x00, tie-breaker is signed int16
// score at +0x02 (reversed order: b - a); returns AL = (diff > 0) (RET 12).
#include <cstddef>
#include <cstdint>

namespace halo2::native_player_result_compare {

inline constexpr std::uint32_t results_table_base = 0x51e3d4u;
inline constexpr std::uint32_t result_entry_stride = 0xa4u;
inline constexpr std::uint32_t stack_cleanup_bytes = 12u;

struct PlayerResultEntryLayout {
    std::int8_t primary_rank; // +0x00 (0x51e3d4)
    std::byte pad_01;
    std::int16_t tie_score;   // +0x02 (0x51e3d6)
};
static_assert(offsetof(PlayerResultEntryLayout, primary_rank) == 0x0u);
static_assert(offsetof(PlayerResultEntryLayout, tie_score) == 0x2u);

inline std::uint32_t widen8(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(raw & 0xffu)));
}

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct player_result_compare {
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
        const std::uint32_t rhs_idx = memory.load32(rhs_index_arg, frame.rhs_arg_addr());
        const std::uint32_t lhs_off = frame.mul_lhs_stride(lhs_idx);
        const std::uint32_t lhs_rank = widen8(memory.load8(lhs_rank_read,
            at(results_table_base + lhs_off, offsetof(PlayerResultEntryLayout, primary_rank))));
        const std::uint32_t rhs_off = frame.mul_rhs_stride_and_save_esi(rhs_idx);
        const std::uint32_t rhs_rank = widen8(memory.load8(rhs_rank_read,
            at(results_table_base + rhs_off, offsetof(PlayerResultEntryLayout, primary_rank))));

        Outcome outcome = Outcome::decided_by_rank;
        std::uint32_t diff = frame.sub_ranks_and_restore_esi(lhs_rank, rhs_rank);
        if (diff == 0u) {
            outcome = Outcome::tie_broken_by_score;
            const std::uint32_t rhs_score = widen16(memory.load16(rhs_score_read,
                at(results_table_base + rhs_off, offsetof(PlayerResultEntryLayout, tie_score))));
            const std::uint32_t lhs_score = widen16(memory.load16(lhs_score_read,
                at(results_table_base + lhs_off, offsetof(PlayerResultEntryLayout, tie_score))));
            diff = frame.sub_scores(rhs_score, lhs_score);
        }
        frame.finish_gt_bool(diff);
        return outcome;
    }
};

} // namespace halo2::native_player_result_compare

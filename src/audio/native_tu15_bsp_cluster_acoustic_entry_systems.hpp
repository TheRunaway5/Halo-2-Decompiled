#pragma once
// Native TU1.5 structure BSP cluster acoustic matrix entry lookup (2531E0).
// Given cluster indices (AX, CX) and structure BSP pointer EDI, returns 0 if
// AX == CX; otherwise orders (lo, hi) = (min, max) as signed int16 and indexes
// the upper-triangular acoustic byte table at [EDI+0xE8] using cluster_count
// [EDI+0x9C]: idx = (cluster_count - 1) * lo - lo * (lo + 1) / 2 + hi - 1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_bsp_cluster_acoustic_entry {

struct StructureBspAcousticLayout {
    std::byte pad_00[0x9cu];
    std::uint32_t cluster_count; // +0x9C
    std::byte pad_a0[0x48u];
    std::uint32_t table_data;    // +0xE8
};
static_assert(offsetof(StructureBspAcousticLayout, cluster_count) == 0x9cu);
static_assert(offsetof(StructureBspAcousticLayout, table_data) == 0xe8u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct bsp_cluster_acoustic_entry {
    enum class Access : unsigned {
        cluster_count_read,
        table_data_read,
        matrix_byte_read,
    };

    enum class Outcome : unsigned {
        same_cluster_zero,
        ordered_pair_lookup,
        swapped_pair_lookup,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t bsp_ptr) {
        using enum Access;

        frame.prologue();
        int order = frame.compare_and_order_clusters();
        if (order == 0) {
            frame.finish_same_cluster();
            return Outcome::same_cluster_zero;
        }

        const std::uint32_t lo_tri = frame.compute_lo_triangle_pre();
        const std::uint32_t cluster_cnt = memory.load32(
            cluster_count_read, at(bsp_ptr, offsetof(StructureBspAcousticLayout, cluster_count)));
        const std::uint32_t row_off = frame.compute_row_offset(cluster_cnt, lo_tri);
        const std::uint32_t table_ptr = memory.load32(
            table_data_read, at(bsp_ptr, offsetof(StructureBspAcousticLayout, table_data)));
        const std::uint32_t entry_addr = frame.compute_entry_addr(row_off, table_ptr);
        (void)memory.load8(matrix_byte_read, entry_addr);
        frame.finish_lookup();
        return (order < 0) ? Outcome::ordered_pair_lookup : Outcome::swapped_pair_lookup;
    }
};

} // namespace halo2::native_bsp_cluster_acoustic_entry

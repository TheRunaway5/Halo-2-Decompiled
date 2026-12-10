#pragma once
// Native TU1.5 structure BSP cluster acoustic distance query (253070).
// Computes the float acoustic distance in XMM0 between cluster EAX and cluster
// ECX in structure BSP EDX. Returns 0.0 if EAX == ECX; when the packed acoustic
// distance table ([EDX+0x224] > 0) is present, reads the upper-triangular byte
// from [table+0x28]: 0 -> 0.0, 0xFF -> [0x46A26C], otherwise linear interpolation
// between [table+4] and [table+8] using (byte - 1) * [0x46A2D8]. When absent,
// falls back to 2531E0, clears bit 7, and scales by [0x46A2D4].
#include <cstddef>
#include <cstdint>

namespace halo2::native_bsp_cluster_acoustic_distance {

inline constexpr std::uint32_t default_distance_global = 0x46a148u;
inline constexpr std::uint32_t max_distance_global = 0x46a26cu;
inline constexpr std::uint32_t packed_step_scale_global = 0x46a2d8u;
inline constexpr std::uint32_t fallback_step_scale_global = 0x46a2d4u;
inline constexpr std::uint32_t acoustic_entry_target = 0x2531e0u;
inline constexpr std::uint32_t fallback_byte_mask = 0xffffff7fu;
inline constexpr std::uint8_t packed_sentinel_max = 0xffu;

struct StructureBspAcousticDistLayout {
    std::byte pad_00[0x9cu];
    std::uint32_t cluster_count;    // +0x9C
    std::byte pad_a0[0x184u];
    std::int32_t packed_table_count;// +0x224
    std::uint32_t packed_table_ptr; // +0x228
};
static_assert(offsetof(StructureBspAcousticDistLayout, cluster_count) == 0x9cu);
static_assert(offsetof(StructureBspAcousticDistLayout, packed_table_count) == 0x224u);
static_assert(offsetof(StructureBspAcousticDistLayout, packed_table_ptr) == 0x228u);

struct PackedAcousticTableLayout {
    std::uint32_t pad_00;
    float min_distance;      // +0x04
    float max_distance;      // +0x08
    std::byte pad_0c[0x1cu];
    std::uint32_t data_ptr;  // +0x28
};
static_assert(offsetof(PackedAcousticTableLayout, min_distance) == 0x04u);
static_assert(offsetof(PackedAcousticTableLayout, max_distance) == 0x08u);
static_assert(offsetof(PackedAcousticTableLayout, data_ptr) == 0x28u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct bsp_cluster_acoustic_distance {
    enum class Access : unsigned {
        default_dist_read,
        packed_count_read,
        packed_table_ptr_read,
        cluster_count_read,
        packed_data_ptr_read,
        packed_byte_read,
        max_distance_read,
        min_dist_field_read,
        max_dist_field_read,
        packed_scale_read,
        fallback_scale_read,
    };

    enum class Outcome : unsigned {
        same_cluster_zero,
        packed_table_zero,
        packed_table_max,
        packed_table_interpolated,
        fallback_byte_table,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t cluster_a, std::uint32_t cluster_b, std::uint32_t bsp_ptr) {
        using enum Access;

        const bool same = frame.compare_clusters_and_zero_xmm1(cluster_a, cluster_b);
        (void)memory.load32(default_dist_read, default_distance_global);
        frame.push_edi_set_bsp(bsp_ptr);
        if (same) {
            frame.finish_same_cluster();
            return Outcome::same_cluster_zero;
        }

        const std::uint32_t packed_cnt = memory.load32(
            packed_count_read, at(bsp_ptr, offsetof(StructureBspAcousticDistLayout, packed_table_count)));
        if (!frame.test_positive(packed_cnt)) {
            const std::uint32_t raw_byte = frame.call_acoustic_entry_and_mask();
            const std::uint32_t fb_scale = memory.load32(fallback_scale_read, fallback_step_scale_global);
            frame.finish_fallback(raw_byte, fb_scale);
            return Outcome::fallback_byte_table;
        }

        const std::uint32_t hi = frame.order_clusters_push_ebx_esi(cluster_a, cluster_b);
        const std::uint32_t tbl_ptr = memory.load32(
            packed_table_ptr_read, at(bsp_ptr, offsetof(StructureBspAcousticDistLayout, packed_table_ptr)));
        const std::uint32_t lo_tri_pre = frame.compute_lo_tri_pre();
        const std::uint32_t cluster_cnt = memory.load32(
            cluster_count_read, at(bsp_ptr, offsetof(StructureBspAcousticDistLayout, cluster_count)));
        const std::uint32_t row_off = frame.compute_row_base(cluster_cnt, lo_tri_pre);
        const std::uint32_t data_ptr = memory.load32(
            packed_data_ptr_read, at(tbl_ptr, offsetof(PackedAcousticTableLayout, data_ptr)));
        const std::uint32_t entry_addr = frame.compute_entry_addr(row_off, data_ptr, hi);
        const std::uint32_t entry_byte = memory.load8(packed_byte_read, entry_addr);

        if (frame.test_byte_zero(entry_byte)) {
            frame.finish_packed_zero();
            return Outcome::packed_table_zero;
        }

        if (frame.is_sentinel_max(entry_byte)) {
            (void)memory.load32(max_distance_read, max_distance_global);
            frame.finish_packed_max();
            return Outcome::packed_table_max;
        }

        const std::uint32_t min_d = memory.load32(
            min_dist_field_read, at(tbl_ptr, offsetof(PackedAcousticTableLayout, min_distance)));
        const std::uint32_t max_d = memory.load32(
            max_dist_field_read, at(tbl_ptr, offsetof(PackedAcousticTableLayout, max_distance)));
        frame.prepare_lerp_index(entry_byte);
        const std::uint32_t p_scale = memory.load32(packed_scale_read, packed_step_scale_global);
        frame.finish_lerp(min_d, max_d, p_scale);
        return Outcome::packed_table_interpolated;
    }
};

} // namespace halo2::native_bsp_cluster_acoustic_distance

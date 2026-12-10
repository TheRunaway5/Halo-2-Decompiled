#pragma once
// Native TU1.5 iterative 4-byte element quicksort (140910).
// Sorts count (EAX) dwords starting at base (ECX) using an indirect stdcall
// comparator cmp(a, b, ctx) -> AL != 0, delegating partitions of <= 8 elements
// to selection sort (140BC0) and maintaining a 30-entry explicit partition
// stack on the frame.
#include <cstddef>
#include <cstdint>

namespace halo2::native_level_handles_quicksort4 {

inline constexpr std::uint32_t kStackFrameSize = 0xf4u;
inline constexpr std::uint32_t kSmallPartitionThreshold = 0x8u;
inline constexpr std::uint32_t kElementStride = 4u;
inline constexpr std::uint32_t kStackPopBytes = 12u;

inline constexpr std::uint32_t kDepthInitOff = 0xcu;   // before push edi
inline constexpr std::uint32_t kDepthOff = 0x10u;      // after push edi
inline constexpr std::uint32_t kLoStackOff = 0x14u;
inline constexpr std::uint32_t kHiStackOff = 0x8cu;
inline constexpr std::uint32_t kArgCmpOff = 0x10cu;
inline constexpr std::uint32_t kArgCtxOff = 0x110u;
inline constexpr std::uint32_t kArgCmpPushedOff = 0x118u;

inline constexpr std::uint32_t kSelectionSortTarget = 0x140bc0u;

struct PartitionStackFrame {
    std::uint32_t saved_edi;
    std::uint32_t saved_ebx;
    std::uint32_t saved_ebp;
    std::uint32_t saved_esi;
    std::uint32_t depth;
    std::uint32_t lo_stack[30];
    std::uint32_t hi_stack[30];
};
static_assert(offsetof(PartitionStackFrame, depth) == kDepthOff);
static_assert(offsetof(PartitionStackFrame, lo_stack) == kLoStackOff);
static_assert(offsetof(PartitionStackFrame, hi_stack) == kHiStackOff);

struct level_handles_quicksort4 {
    enum class Access : unsigned {
        depth_init_write,
        short_ctx_read,
        short_cmp_read,
        pop_depth_read,
        pop_depth_write,
        pop_lo_read,
        pop_hi_read,
        pivot_lo_read,
        pivot_mid_read,
        pivot_mid_write,
        pivot_lo_write,
        left_ctx_read,
        left_pivot_read,
        left_cur_read,
        left_cmp_read,
        right_ctx_read,
        right_cur_read,
        right_pivot_read,
        right_cmp_read,
        swap_hi_read,
        swap_lo_read,
        swap_lo_write,
        swap_hi_write,
        final_pivot_read,
        final_hi_read,
        final_pivot_write,
        final_hi_write,
        push_left_depth_read,
        push_left_lo_write,
        push_left_hi_write,
        push_left_depth_write,
        push_right_depth_read,
        push_right_lo_write,
        push_right_hi_write,
        push_right_depth_write,
    };

    enum class Outcome : unsigned {
        fewer_than_two,
        small_sort_only,
        quicksort_partitioned,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        if (!abi.prologue_and_check_min_count(kStackFrameSize, 2u)) {
            abi.finish_early(kStackFrameSize, kStackPopBytes);
            return Outcome::fewer_than_two;
        }
        abi.push_ebp_ebx();
        memory.store32(Access::depth_init_write, abi.esp_val() + kDepthInitOff, 0u);
        auto range = abi.init_range_and_push_edi();
        bool did_partition = false;

        for (;;) {
            if (abi.is_small_partition(range.lo, range.hi, kSmallPartitionThreshold)) {
                const std::uint32_t ctx = memory.load32(Access::short_ctx_read, abi.esp_val() + kArgCtxOff);
                const std::uint32_t cmp = memory.load32(Access::short_cmp_read, abi.esp_val() + kArgCmpOff);
                abi.call_selection_sort(ctx, cmp, range.lo, range.hi, kSelectionSortTarget);
            } else {
                did_partition = true;
                const std::uint32_t lo_val = memory.load32(Access::pivot_lo_read, range.lo);
                const std::uint32_t mid_addr = abi.compute_mid_addr(range.lo);
                const std::uint32_t mid_val = memory.load32(Access::pivot_mid_read, mid_addr);
                abi.set_eax(mid_addr);
                memory.store32(Access::pivot_mid_write, mid_addr, lo_val);
                memory.store32(Access::pivot_lo_write, range.lo, mid_val);

                auto cursors = abi.init_partition_cursors(range.lo, range.hi);
                for (;;) {
                    for (;;) {
                        if (!abi.advance_left_cursor(cursors.left, range.hi)) break;
                        const std::uint32_t ctx = memory.load32(Access::left_ctx_read, abi.esp_val() + kArgCtxOff);
                        const std::uint32_t piv = memory.load32(Access::left_pivot_read, range.lo);
                        const std::uint32_t cur = memory.load32(Access::left_cur_read, cursors.left);
                        abi.push_left_cmp_args(ctx, piv, cur);
                        const std::uint32_t cmp = memory.load32(Access::left_cmp_read, abi.esp_val() + kArgCmpPushedOff);
                        if (abi.call_left_cmp(cmp)) break;
                    }
                    for (;;) {
                        if (!abi.retreat_right_cursor(cursors.right, range.lo)) break;
                        const std::uint32_t ctx = memory.load32(Access::right_ctx_read, abi.esp_val() + kArgCtxOff);
                        const std::uint32_t cur = memory.load32(Access::right_cur_read, cursors.right);
                        const std::uint32_t piv = memory.load32(Access::right_pivot_read, range.lo);
                        abi.push_right_cmp_args(ctx, cur, piv);
                        const std::uint32_t cmp = memory.load32(Access::right_cmp_read, abi.esp_val() + kArgCmpPushedOff);
                        if (abi.call_right_cmp(cmp)) break;
                    }
                    if (abi.cursors_crossed(cursors.right, cursors.left)) break;
                    const std::uint32_t rv = memory.load32(Access::swap_hi_read, cursors.right);
                    const std::uint32_t lv = memory.load32(Access::swap_lo_read, cursors.left);
                    memory.store32(Access::swap_lo_write, cursors.left, rv);
                    memory.store32(Access::swap_hi_write, cursors.right, lv);
                }

                const std::uint32_t p_lo = memory.load32(Access::final_pivot_read, range.lo);
                const std::uint32_t p_hi = memory.load32(Access::final_hi_read, cursors.right);
                memory.store32(Access::final_pivot_write, range.lo, p_hi);
                memory.store32(Access::final_hi_write, cursors.right, p_lo);

                if (abi.left_partition_not_smaller(range.lo, cursors.right, cursors.left, range.hi)) {
                    if (abi.has_left_subrange(range.lo, cursors.right)) {
                        const std::uint32_t sp = memory.load32(Access::push_left_depth_read, abi.esp_val() + kDepthOff);
                        const std::uint32_t new_hi = abi.sub4_edi();
                        memory.store32(Access::push_left_lo_write, abi.esp_val() + kLoStackOff + sp * 4u, range.lo);
                        memory.store32(Access::push_left_hi_write, abi.esp_val() + kHiStackOff + sp * 4u, new_hi);
                        const std::uint32_t next_sp = abi.inc_eax(sp);
                        memory.store32(Access::push_left_depth_write, abi.esp_val() + kDepthOff, next_sp);
                    }
                    if (abi.has_right_subrange_recurse(cursors.left, range.hi, range.lo)) continue;
                } else {
                    if (abi.has_right_subrange_push(cursors.left, range.hi)) {
                        const std::uint32_t sp = memory.load32(Access::push_right_depth_read, abi.esp_val() + kDepthOff);
                        memory.store32(Access::push_right_lo_write, abi.esp_val() + kLoStackOff + sp * 4u, cursors.left);
                        memory.store32(Access::push_right_hi_write, abi.esp_val() + kHiStackOff + sp * 4u, range.hi);
                        const std::uint32_t next_sp = abi.inc_eax(sp);
                        memory.store32(Access::push_right_depth_write, abi.esp_val() + kDepthOff, next_sp);
                    }
                    if (abi.has_left_subrange_recurse(range.lo, cursors.right, range.hi)) continue;
                }
            }

            const std::uint32_t cur_depth = memory.load32(Access::pop_depth_read, abi.esp_val() + kDepthOff);
            const std::uint32_t next_depth = abi.dec_depth(cur_depth);
            memory.store32(Access::pop_depth_write, abi.esp_val() + kDepthOff, next_depth);
            if (abi.depth_underflowed()) break;
            range.lo = memory.load32(Access::pop_lo_read, abi.esp_val() + kLoStackOff + next_depth * 4u);
            range.hi = memory.load32(Access::pop_hi_read, abi.esp_val() + kHiStackOff + next_depth * 4u);
        }

        abi.finish_full(kStackFrameSize, kStackPopBytes);
        return did_partition ? Outcome::quicksort_partitioned : Outcome::small_sort_only;
    }
};

} // namespace halo2::native_level_handles_quicksort4

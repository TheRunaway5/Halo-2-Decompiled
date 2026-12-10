#pragma once
// Native TU1.5 AC97 scratch pool allocator: best-fit block allocation (38A687).
// Acquires pool lock (383D70), aligns requested size to 8 bytes with 0x10-byte
// header, searches circular free list at +0x10 for smallest free block >= size,
// splits via 38A313 if remainder > 0x50, tags block 'slop', recomputes largest
// free pointer at +0x18 if needed, updates global allocated counter, invokes
// allocator AddRef via vtable+4, releases lock (383D92), and returns block+0x10
// or 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_alloc_scratch_block {

struct ScratchPoolLayout {
    std::uint32_t vtable;
    std::uint32_t pad04[3];
    std::uint32_t list_head;
    std::uint32_t list_tail;
    std::uint32_t largest_free_block;
};
static_assert(offsetof(ScratchPoolLayout, vtable) == 0x0u);
static_assert(offsetof(ScratchPoolLayout, list_head) == 0x10u);
static_assert(offsetof(ScratchPoolLayout, largest_free_block) == 0x18u);

struct ScratchBlockHeader {
    std::uint32_t flink;
    std::uint32_t blink;
    std::uint32_t size;
    std::uint32_t tag;
};
static_assert(offsetof(ScratchBlockHeader, flink) == 0x0u);
static_assert(offsetof(ScratchBlockHeader, size) == 0x8u);
static_assert(offsetof(ScratchBlockHeader, tag) == 0xcu);

inline constexpr std::uint32_t kLockAcquireTarget = 0x383d70u;
inline constexpr std::uint32_t kLockReleaseTarget = 0x383d92u;
inline constexpr std::uint32_t kSplitBlockTarget = 0x38a313u;
inline constexpr std::uint32_t kAllocCounterGlobal = 0x39134cu;
inline constexpr std::uint32_t kAllocatedTag = 0x706f6c73u; // 'slop'

struct sound_ac97_alloc_scratch_block {
    enum class Access : unsigned {
        lock_init_w, req_size_r, largest_r, largest_size_r,
        list_first_r, scan_tag_r, scan_size_r, scan_best_size_r, scan_next_r,
        chosen_size_r, chosen_size_w, chosen_tag_w, largest_cmp_r,
        largest_clr_r, largest_clr_w, recompute_first_r,
        recompute_tag_r, recompute_cur_largest_r, recompute_size_r,
        recompute_largest_size_r, recompute_largest_w, recompute_next_r,
        counter_ptr_r, final_size_r, counter_r, counter_w,
        vtable_r, addref_fn_r,
    };
    enum class Outcome : unsigned {
        no_free_block, largest_too_small, list_empty, no_matching_free,
        allocated_no_split_keep_largest, allocated_split_keep_largest, allocated_recomputed_largest,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t pool = port.prolog();
        memory.store32(lock_init_w, port.ebp() - 4u, 0u);
        port.call_lock_acquire();

        const std::uint32_t req = memory.load32(req_size_r, port.ebp() + 8u);
        const std::uint32_t largest = memory.load32(largest_r, pool + 0x18u);
        const std::uint32_t aligned = port.align_size(req);
        if (!port.test_largest_nonnull(largest)) {
            port.unlock_and_return();
            return Outcome::no_free_block;
        }
        const std::uint32_t largest_size = memory.load32(largest_size_r, largest + 8u);
        if (!port.check_largest_fits(largest_size, aligned)) {
            port.unlock_and_return();
            return Outcome::largest_too_small;
        }

        const std::uint32_t head = port.set_list_head_edx(pool + 0x10u);
        std::uint32_t cur = memory.load32(list_first_r, head);
        if (port.cmp_list_end(cur, head)) {
            port.unlock_and_return();
            return Outcome::list_empty;
        }

        std::uint32_t best = 0u;
        do {
            const std::uint32_t tag = memory.load32(scan_tag_r, cur + 0xcu);
            if (port.check_tag_zero(tag)) {
                const std::uint32_t sz = memory.load32(scan_size_r, cur + 8u);
                if (port.check_block_fits(sz, aligned)) {
                    bool take = false;
                    if (port.test_best_null(best)) {
                        take = true;
                    } else {
                        const std::uint32_t best_sz = memory.load32(scan_best_size_r, best + 8u);
                        take = port.check_smaller_than_best(sz, best_sz);
                    }
                    if (take) {
                        best = cur;
                        port.set_best(best);
                    }
                }
            }
            cur = memory.load32(scan_next_r, cur);
        } while (!port.cmp_list_end(cur, head));

        if (port.test_best_null(best)) {
            port.unlock_and_return();
            return Outcome::no_matching_free;
        }

        const std::uint32_t chosen_size = memory.load32(chosen_size_r, best + 8u);
        const bool did_split = port.check_should_split(aligned, chosen_size);
        if (did_split) {
            port.split_block(pool, best, aligned, chosen_size);
            memory.store32(chosen_size_w, best + 8u, aligned);
        }
        memory.store32(chosen_tag_w, best + 0xcu, kAllocatedTag);

        const std::uint32_t cur_largest = memory.load32(largest_cmp_r, pool + 0x18u);
        const bool recomputed = port.check_was_largest(best, cur_largest);
        if (recomputed) {
            const std::uint32_t prev = memory.load32(largest_clr_r, pool + 0x18u);
            memory.store32(largest_clr_w, pool + 0x18u, port.zero_with_and(prev));
            const std::uint32_t rhead = port.set_list_head_ecx(pool + 0x10u);
            std::uint32_t node = memory.load32(recompute_first_r, rhead);
            while (!port.cmp_recompute_end(node, rhead)) {
                const std::uint32_t tag = memory.load32(recompute_tag_r, node + 0xcu);
                if (port.check_tag_zero(tag)) {
                    const std::uint32_t lg = memory.load32(recompute_cur_largest_r, pool + 0x18u);
                    bool replace = false;
                    if (port.test_recompute_largest_null(lg)) {
                        replace = true;
                    } else {
                        const std::uint32_t nsz = memory.load32(recompute_size_r, node + 8u);
                        const std::uint32_t lsz = memory.load32(recompute_largest_size_r, lg + 8u);
                        replace = port.check_greater_than_largest(nsz, lsz);
                    }
                    if (replace) {
                        memory.store32(recompute_largest_w, pool + 0x18u, node);
                    }
                }
                node = memory.load32(recompute_next_r, node);
            }
        }

        const std::uint32_t counter_ptr = memory.load32(counter_ptr_r, kAllocCounterGlobal);
        const std::uint32_t final_size = memory.load32(final_size_r, best + 8u);
        const std::uint32_t old_total = memory.load32(counter_r, counter_ptr);
        memory.store32(counter_w, counter_ptr, port.add_counter(old_total, final_size));

        const std::uint32_t vtbl = memory.load32(vtable_r, pool);
        port.push_pool_for_addref(pool);
        const std::uint32_t addref = memory.load32(addref_fn_r, vtbl + 4u);
        port.call_addref(addref);

        port.unlock_and_return();
        if (recomputed) return Outcome::allocated_recomputed_largest;
        return did_split ? Outcome::allocated_split_keep_largest : Outcome::allocated_no_split_keep_largest;
    }
};

} // namespace halo2::native_sound_ac97_alloc_scratch_block

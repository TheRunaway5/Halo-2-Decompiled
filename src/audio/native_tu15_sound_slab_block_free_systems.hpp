#pragma once
// Native TU1.5 sound slab allocator block free & coalesce (38A8A4).
// Raises IRQL (0x383D70), backs up 16 bytes from payload to the slab block
// header, subtracts block->size from *[0x39134C], marks block->in_use = 0,
// coalesces with contiguous free next/prev neighbors via run_38a768 while
// stopping at the circular list sentinel (allocator + 0x10), updates the
// allocator's largest-free-block cache (+0x18), invokes allocator->vtable[2]
// (Release, +8), and lowers IRQL (0x383D92) (stdcall RET 4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_slab_block_free {

inline constexpr std::uint32_t allocated_bytes_ptr_global = 0x39134cu;
inline constexpr std::uint32_t raise_irql_target = 0x383d70u;
inline constexpr std::uint32_t coalesce_target = 0x38a768u;
inline constexpr std::uint32_t lower_irql_target = 0x383d92u;

inline constexpr std::uint32_t block_header_delta = 0xfffffff0u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct SlabAllocatorLayout {
    std::uint32_t vtable;       // +0x00
    std::byte pad_04[0x0cu];
    std::uint32_t list_head;    // +0x10 (sentinel address)
    std::byte pad_14[0x04u];
    std::uint32_t largest_free; // +0x18
};
static_assert(offsetof(SlabAllocatorLayout, vtable) == 0x00u);
static_assert(offsetof(SlabAllocatorLayout, list_head) == 0x10u);
static_assert(offsetof(SlabAllocatorLayout, largest_free) == 0x18u);

struct SlabAllocatorVtableLayout {
    std::byte pad_00[0x08u];
    std::uint32_t release_fn; // +0x08
};
static_assert(offsetof(SlabAllocatorVtableLayout, release_fn) == 0x08u);

struct SlabBlockLayout {
    std::uint32_t next;   // +0x00
    std::uint32_t prev;   // +0x04
    std::uint32_t size;   // +0x08
    std::uint32_t in_use; // +0x0C
};
static_assert(offsetof(SlabBlockLayout, next) == 0x00u);
static_assert(offsetof(SlabBlockLayout, prev) == 0x04u);
static_assert(offsetof(SlabBlockLayout, size) == 0x08u);
static_assert(offsetof(SlabBlockLayout, in_use) == 0x0cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_slab_block_free {
    enum class Access : unsigned {
        irql_guard_clear_read,
        irql_guard_clear_write,
        payload_arg_read,
        alloc_counter_ptr_read,
        block_size_read,
        alloc_counter_sub_read,
        alloc_counter_sub_write,
        block_in_use_clear_read,
        block_in_use_clear_write,
        next_ptr_read,
        next_in_use_read,
        cur_size_fwd_read,
        prev_ptr_read,
        prev_in_use_read,
        prev_size_bwd_read,
        largest_free_read,
        cur_size_cmp_read,
        largest_size_cmp_read,
        largest_free_write,
        alloc_vtable_read,
        alloc_release_fn_read,
    };

    enum class Outcome : unsigned {
        no_coalesce_kept_hint,
        no_coalesce_updated_hint,
        coalesced_forward,
        coalesced_backward,
        coalesced_both,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t alloc) {
        using enum Access;

        frame.prologue_frame();
        const std::uint32_t old_guard = memory.load32(irql_guard_clear_read, frame.ebp_off(-4));
        memory.store32(irql_guard_clear_write, frame.ebp_off(-4), frame.and_zero(old_guard));
        frame.push_ebx_esi();
        const std::uint32_t payload = memory.load32(payload_arg_read, frame.ebp_off(8));
        std::uint32_t blk = frame.adjust_block_and_raise(alloc, payload, block_header_delta, raise_irql_target);

        const std::uint32_t counter_ptr = memory.load32(alloc_counter_ptr_read, allocated_bytes_ptr_global);
        const std::uint32_t blk_sz = memory.load32(block_size_read, at(blk, offsetof(SlabBlockLayout, size)));
        const std::uint32_t old_total = memory.load32(alloc_counter_sub_read, counter_ptr);
        memory.store32(alloc_counter_sub_write, counter_ptr, frame.sub32(old_total, blk_sz));

        const std::uint32_t old_use = memory.load32(
            block_in_use_clear_read, at(blk, offsetof(SlabBlockLayout, in_use)));
        memory.store32(block_in_use_clear_write, at(blk, offsetof(SlabBlockLayout, in_use)), frame.and_zero(old_use));

        const std::uint32_t sentinel = frame.set_sentinel(at(alloc, offsetof(SlabAllocatorLayout, list_head)));

        bool did_fwd = false;
        for (;;) {
            const std::uint32_t next_blk = memory.load32(next_ptr_read, at(blk, offsetof(SlabBlockLayout, next)));
            if (frame.equals32(next_blk, sentinel)) {
                break;
            }
            const std::uint32_t next_use = memory.load32(
                next_in_use_read, at(next_blk, offsetof(SlabBlockLayout, in_use)));
            if (!frame.is_zero32(next_use)) {
                break;
            }
            const std::uint32_t cur_sz = memory.load32(
                cur_size_fwd_read, at(blk, offsetof(SlabBlockLayout, size)));
            if (!frame.end_equals(cur_sz, blk, next_blk)) {
                break;
            }
            blk = frame.call_coalesce_fwd(next_blk, blk, alloc, coalesce_target);
            did_fwd = true;
        }

        bool did_bwd = false;
        for (;;) {
            const std::uint32_t prev_blk = memory.load32(prev_ptr_read, at(blk, offsetof(SlabBlockLayout, prev)));
            if (frame.equals32(prev_blk, sentinel)) {
                break;
            }
            const std::uint32_t prev_use = memory.load32(
                prev_in_use_read, at(prev_blk, offsetof(SlabBlockLayout, in_use)));
            if (!frame.is_zero32(prev_use)) {
                break;
            }
            const std::uint32_t prev_sz = memory.load32(
                prev_size_bwd_read, at(prev_blk, offsetof(SlabBlockLayout, size)));
            if (!frame.end_equals(prev_sz, prev_blk, blk)) {
                break;
            }
            blk = frame.call_coalesce_bwd(blk, prev_blk, alloc, coalesce_target);
            did_bwd = true;
        }

        bool updated_hint = false;
        const std::uint32_t cur_largest = memory.load32(
            largest_free_read, at(alloc, offsetof(SlabAllocatorLayout, largest_free)));
        if (!frame.test_nonnull(cur_largest)) {
            memory.store32(largest_free_write, at(alloc, offsetof(SlabAllocatorLayout, largest_free)), blk);
            updated_hint = true;
        } else {
            const std::uint32_t sz_blk = memory.load32(
                cur_size_cmp_read, at(blk, offsetof(SlabBlockLayout, size)));
            const std::uint32_t sz_largest = memory.load32(
                largest_size_cmp_read, at(cur_largest, offsetof(SlabBlockLayout, size)));
            if (frame.is_greater_u32(sz_blk, sz_largest)) {
                memory.store32(largest_free_write, at(alloc, offsetof(SlabAllocatorLayout, largest_free)), blk);
                updated_hint = true;
            }
        }

        const std::uint32_t vtbl = memory.load32(
            alloc_vtable_read, at(alloc, offsetof(SlabAllocatorLayout, vtable)));
        frame.push_alloc_arg(alloc);
        const std::uint32_t rel_fn = memory.load32(
            alloc_release_fn_read, at(vtbl, offsetof(SlabAllocatorVtableLayout, release_fn)));
        frame.call_release_and_finish(rel_fn, lower_irql_target, stack_cleanup_bytes);

        if (did_fwd && did_bwd) return Outcome::coalesced_both;
        if (did_fwd) return Outcome::coalesced_forward;
        if (did_bwd) return Outcome::coalesced_backward;
        return updated_hint ? Outcome::no_coalesce_updated_hint : Outcome::no_coalesce_kept_hint;
    }
};

} // namespace halo2::native_sound_slab_block_free

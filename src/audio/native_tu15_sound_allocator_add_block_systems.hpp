#pragma once
// Native TU1.5 sound allocator memory block registration (38A603).
// Acquires IRQL lock (run_383d70), checks whether (total_bytes - offset_bytes)
// exceeds min_usable_bytes (0x5C); if so, appends the block header at
// (base_addr + offset_bytes) to alloc->block_list (+0x08), links the remaining
// (usable - 0x0C) bytes as a free node via run_38a313 into alloc->free_list
// (+0x10), updates alloc->largest_free (+0x18), adds total_bytes to the global
// pool total pointer at 0x391350, lowers IRQL (run_383d92), and returns 1/0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_allocator_add_block {

inline constexpr std::uint32_t pool_total_ptr_global = 0x391350u;
inline constexpr std::uint32_t irql_raise_target = 0x383d70u;
inline constexpr std::uint32_t irql_lower_target = 0x383d92u;
inline constexpr std::uint32_t free_link_target = 0x38a313u;
inline constexpr std::uint32_t min_usable_bytes = 0x5cu;
inline constexpr std::uint32_t block_header_bytes = 0x0cu;
inline constexpr std::uint32_t stack_cleanup_bytes = 12u;

struct SoundAllocatorLayout {
    std::uint32_t vtable;          // +0x00
    std::uint32_t ref_count;       // +0x04
    std::uint32_t block_list_next; // +0x08
    std::uint32_t block_list_prev; // +0x0C
    std::uint32_t free_list_next;  // +0x10
    std::uint32_t free_list_prev;  // +0x14
    std::uint32_t largest_free;    // +0x18
};
static_assert(offsetof(SoundAllocatorLayout, block_list_next) == 0x08u);
static_assert(offsetof(SoundAllocatorLayout, block_list_prev) == 0x0cu);
static_assert(offsetof(SoundAllocatorLayout, free_list_next) == 0x10u);
static_assert(offsetof(SoundAllocatorLayout, largest_free) == 0x18u);

struct SoundBlockHeaderLayout {
    std::uint32_t next;      // +0x00
    std::uint32_t prev;      // +0x04
    std::uint32_t base_addr; // +0x08
};
static_assert(offsetof(SoundBlockHeaderLayout, base_addr) == 0x08u);
static_assert(sizeof(SoundBlockHeaderLayout) == block_header_bytes);

struct SoundFreeNodeLayout {
    std::uint32_t next; // +0x00
    std::uint32_t prev; // +0x04
    std::uint32_t size; // +0x08
};
static_assert(offsetof(SoundFreeNodeLayout, size) == 0x08u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_allocator_add_block {
    enum class Access : unsigned {
        local_lock_clear_read,
        local_lock_clear_write,
        total_bytes_arg_read,
        offset_bytes_arg_read,
        base_addr_arg_read,
        hdr_base_write,
        hdr_next_write,
        block_list_tail_read,
        hdr_prev_write,
        block_list_prev_write,
        hdr_prev_reload,
        tail_next_write,
        largest_free_read,
        new_node_size_read,
        largest_node_size_read,
        largest_free_write,
        pool_total_ptr_read,
        total_bytes_reload,
        pool_total_add_read,
        pool_total_add_write,
    };

    enum class Outcome : unsigned {
        block_too_small,
        added_as_first_largest,
        added_replaced_largest,
        added_kept_existing_largest,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t alloc_ptr) {
        using enum Access;

        frame.prologue_begin();
        const std::uint32_t old_lock = memory.load32(local_lock_clear_read, frame.local_lock_raised_addr());
        const std::uint32_t cleared_lock = frame.clear_lock_flag(old_lock);
        memory.store32(local_lock_clear_write, frame.local_lock_raised_addr(), cleared_lock);
        frame.prologue_raise(alloc_ptr);

        const std::uint32_t total_bytes = memory.load32(total_bytes_arg_read, frame.arg_total_addr());
        const std::uint32_t offset_bytes = memory.load32(offset_bytes_arg_read, frame.arg_offset_addr());
        std::uint32_t usable = 0u;
        if (!frame.check_usable_size(total_bytes, offset_bytes, usable)) {
            frame.call_irql_lower();
            frame.finish();
            return Outcome::block_too_small;
        }

        const std::uint32_t base_addr = memory.load32(base_addr_arg_read, frame.arg_base_addr());
        const std::uint32_t hdr = frame.compute_header_addr(offset_bytes, base_addr);
        memory.store32(hdr_base_write, at(hdr, offsetof(SoundBlockHeaderLayout, base_addr)), base_addr);

        const std::uint32_t block_list = frame.set_ecx_block_list(alloc_ptr);
        memory.store32(hdr_next_write, at(hdr, offsetof(SoundBlockHeaderLayout, next)), block_list);
        frame.push_ebx();
        const std::uint32_t tail = memory.load32(block_list_tail_read, at(block_list, 4u));
        memory.store32(hdr_prev_write, at(hdr, offsetof(SoundBlockHeaderLayout, prev)), tail);
        memory.store32(block_list_prev_write, at(block_list, 4u), hdr);
        const std::uint32_t prev = memory.load32(hdr_prev_reload, at(hdr, offsetof(SoundBlockHeaderLayout, prev)));
        memory.store32(tail_next_write, prev, hdr);

        const std::uint32_t free_node = frame.call_link_free_node(alloc_ptr, hdr, usable);

        const std::uint32_t largest = memory.load32(
            largest_free_read, at(alloc_ptr, offsetof(SoundAllocatorLayout, largest_free)));
        const bool had_largest = frame.test_largest_and_pop_ebx(largest);
        Outcome result = Outcome::added_as_first_largest;
        bool update_largest = !had_largest;
        if (had_largest) {
            const std::uint32_t new_sz = memory.load32(
                new_node_size_read, at(free_node, offsetof(SoundFreeNodeLayout, size)));
            const std::uint32_t old_sz = memory.load32(
                largest_node_size_read, at(largest, offsetof(SoundFreeNodeLayout, size)));
            if (frame.is_larger(new_sz, old_sz)) {
                update_largest = true;
                result = Outcome::added_replaced_largest;
            } else {
                result = Outcome::added_kept_existing_largest;
            }
        }
        if (update_largest) {
            memory.store32(largest_free_write, at(alloc_ptr, offsetof(SoundAllocatorLayout, largest_free)), free_node);
        }

        const std::uint32_t counter_ptr = memory.load32(pool_total_ptr_read, pool_total_ptr_global);
        const std::uint32_t reload_total = memory.load32(total_bytes_reload, frame.arg_total_addr());
        const std::uint32_t old_total = memory.load32(pool_total_add_read, counter_ptr);
        const std::uint32_t next_total = frame.add_pool_total(old_total, reload_total);
        memory.store32(pool_total_add_write, counter_ptr, next_total);

        frame.call_irql_lower();
        frame.finish();
        return result;
    }
};

} // namespace halo2::native_sound_allocator_add_block

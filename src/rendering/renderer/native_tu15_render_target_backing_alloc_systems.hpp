#pragma once
// Native TU1.5 render target backing store allocator (1DAF0).
// Allocates a 4 KB-aligned surface buffer from the top-down renderer heap
// ([0x4F2D10 + heap*4] bounded below by [0x4F2CFC + heap*4]), marks it
// write-combined (0x404) via run_2db4ca if non-zero, and configures the
// render target slot via run_1df00 (stdcall RET 16).
#include <cstdint>

namespace halo2::native_render_target_backing_alloc {

inline constexpr std::uint32_t heap_index_global = 0x4f2cf0u;
inline constexpr std::uint32_t heap_floor_array = 0x4f2cfcu;
inline constexpr std::uint32_t heap_top_array = 0x4f2d10u;

inline constexpr std::uint32_t protect_guard_target = 0x2db4cau;
inline constexpr std::uint32_t slot_configure_target = 0x1df00u;

inline constexpr std::uint32_t pitch_align_add = 0x3fu;
inline constexpr std::uint32_t pitch_align_mask = 0xffffffc0u;
inline constexpr std::uint32_t page_align_add = 0xfffu;
inline constexpr std::uint32_t page_align_mask = 0xfffff000u;
inline constexpr std::uint32_t physical_high_bit = 0x80000000u;
inline constexpr std::uint32_t write_combine_protect = 0x404u;
inline constexpr std::uint32_t stack_cleanup_bytes = 16u;

struct render_target_backing_alloc {
    enum class Access : unsigned {
        heap_index_read,
        heap_top_read,
        width_arg_read,
        heap_floor_read,
        heap_top_write,
        linear_arg_read,
        slot_arg_read,
    };

    enum class Outcome : unsigned {
        heap_exhausted,
        allocated_zero_addr,
        allocated_and_protected,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t heap_idx = memory.load32(heap_index_read, heap_index_global);
        const std::uint32_t top = memory.load32(heap_top_read, heap_top_array + heap_idx * 4u);
        frame.push_ebp();
        const std::uint32_t width = memory.load32(width_arg_read, frame.esp_off(0x0cu));
        const std::uint32_t new_top = frame.compute_aligned_alloc(heap_idx, top, width);
        const std::uint32_t floor = memory.load32(heap_floor_read, heap_floor_array + heap_idx * 4u);

        Outcome outcome = Outcome::heap_exhausted;
        if (frame.has_room(new_top, floor)) {
            const bool nonzero = frame.test_nonzero(new_top);
            memory.store32(heap_top_write, heap_top_array + heap_idx * 4u, new_top);
            frame.set_esi_from_top(new_top);
            if (!nonzero) {
                outcome = Outcome::allocated_zero_addr;
            } else {
                const bool high_nonzero = frame.or_physical_high_bit(new_top);
                if (high_nonzero) {
                    frame.call_protect_guard();
                    outcome = Outcome::allocated_and_protected;
                } else {
                    outcome = Outcome::allocated_zero_addr;
                }
            }
        }

        const std::uint32_t linear_flag = memory.load32(linear_arg_read, frame.esp_off(0x1cu));
        frame.push_slot_configure_head(linear_flag);
        const std::uint32_t slot_idx = memory.load32(slot_arg_read, frame.esp_off(0x20u));
        frame.call_slot_configure_and_finish(slot_idx);
        return outcome;
    }
};

} // namespace halo2::native_render_target_backing_alloc

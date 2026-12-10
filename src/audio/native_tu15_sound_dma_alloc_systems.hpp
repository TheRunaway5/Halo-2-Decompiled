#pragma once
// Native TU1.5 sound DMA contiguous buffer allocator (3879CB).
// Allocates contiguous memory via kernel import 0x41B640, queries actual
// allocation size via 0x41B644, accumulates the size into the active byte
// counter *[0x3912A0], and optionally zero-fills the buffer (REP STOSD +
// REP STOSB) when zero_fill != 0.
#include <cstdint>

namespace halo2::native_sound_dma_alloc {

inline constexpr std::uint32_t mm_alloc_import_global = 0x41b640u;
inline constexpr std::uint32_t mm_size_import_global = 0x41b644u;
inline constexpr std::uint32_t dma_counter_ptr_global = 0x3912a0u;
inline constexpr std::uint32_t max_physical_addr_arg = 0xffffffffu;
inline constexpr std::uint32_t min_physical_addr_arg = 0u;
inline constexpr std::uint32_t stack_cleanup_bytes = 16u;

struct sound_dma_alloc {
    enum class Access : unsigned {
        protect_arg_read,
        align_arg_read,
        size_arg_read,
        alloc_import_read,
        size_import_read,
        counter_ptr_read,
        counter_val_read,
        counter_val_write,
        zero_flag_read,
        zero_dword_write,
        zero_byte_write,
    };

    enum class Outcome : unsigned {
        alloc_failed,
        allocated_no_zero,
        allocated_zeroed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_esi();
        const std::uint32_t protect = memory.load32(protect_arg_read, frame.esp_offset(0x10u));
        frame.push_protect(protect);
        const std::uint32_t align = memory.load32(align_arg_read, frame.esp_offset(0x10u));
        frame.push_align_bounds(align);
        const std::uint32_t req_size = memory.load32(size_arg_read, frame.esp_offset(0x18u));
        frame.push_size(req_size);

        const std::uint32_t alloc_target = memory.load32(alloc_import_read, mm_alloc_import_global);
        const std::uint32_t ptr = frame.call_mm_alloc(alloc_target);
        if (!frame.test_ptr_nonzero(ptr)) {
            frame.epilogue(ptr);
            return Outcome::alloc_failed;
        }

        frame.push_query_ptr(ptr);
        const std::uint32_t size_target = memory.load32(size_import_read, mm_size_import_global);
        std::uint32_t live_ptr = ptr;
        const std::uint32_t actual_size = frame.call_mm_size(size_target, live_ptr);

        const std::uint32_t counter_ptr = memory.load32(counter_ptr_read, dma_counter_ptr_global);
        const std::uint32_t prev_total = memory.load32(counter_val_read, counter_ptr);
        memory.store32(counter_val_write, counter_ptr, frame.add_counter(prev_total, actual_size));

        const std::uint32_t zero_flag = memory.load32(zero_flag_read, frame.esp_offset(0x14u));
        if (!frame.test_zero_flag(zero_flag)) {
            frame.epilogue(live_ptr);
            return Outcome::allocated_no_zero;
        }

        std::uint32_t dwords = 0u;
        std::uint32_t dst = frame.begin_zero_fill(actual_size, live_ptr, dwords);
        const std::uint32_t dstep = frame.dword_step();
        for (std::uint32_t i = 0u; i < dwords; ++i) {
            memory.store32(zero_dword_write, dst, 0u);
            dst += dstep;
            frame.step_rep_dword(dst);
        }

        const std::uint32_t rem_bytes = frame.begin_tail_bytes(actual_size);
        const std::uint32_t bstep = frame.byte_step();
        for (std::uint32_t i = 0u; i < rem_bytes; ++i) {
            memory.store8(zero_byte_write, dst, 0u);
            dst += bstep;
            frame.step_rep_byte(dst);
        }

        frame.pop_edi();
        frame.epilogue(live_ptr);
        return Outcome::allocated_zeroed;
    }
};

} // namespace halo2::native_sound_dma_alloc

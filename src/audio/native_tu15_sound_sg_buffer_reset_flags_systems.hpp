#pragma once
// Native TU1.5 sound scatter-gather buffer entry flag reset (38A9C4).
// Pure logic: sets the end/control flag byte (+0xF) to 0x80 for every 16-byte
// descriptor entry in the scatter-gather list at ECX.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sg_buffer_reset_flags {

inline constexpr std::uint32_t entry_stride = 0x10u;
inline constexpr std::uint32_t entry_flag_offset = 0xfu;
inline constexpr std::uint8_t entry_reset_flag_byte = 0x80u;

struct SgBufferList {
    std::uint32_t entries_ptr;
    std::uint32_t entry_count;
};
static_assert(offsetof(SgBufferList, entries_ptr) == 0x0u);
static_assert(offsetof(SgBufferList, entry_count) == 0x4u);

namespace sound_sg_buffer_reset_flags {

enum class Access : unsigned {
    count_init_read,
    entries_ptr_read,
    entry_flag_write,
    count_loop_read,
};

enum class Outcome : unsigned {
    empty_entries,
    reset_entries,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.zero_counters();
    const std::uint32_t count = memory.load32(count_init_read, frame.ecx_val() + offsetof(SgBufferList, entry_count));
    if (!frame.has_entries(count)) {
        frame.finish_no_esi();
        return Outcome::empty_entries;
    }
    frame.push_esi();
    do {
        const std::uint32_t base = memory.load32(entries_ptr_read, frame.ecx_val() + offsetof(SgBufferList, entries_ptr));
        memory.store8(entry_flag_write, base + frame.edx_val() + entry_flag_offset, entry_reset_flag_byte);
        frame.advance_entry(entry_stride);
        const std::uint32_t lim = memory.load32(count_loop_read, frame.ecx_val() + offsetof(SgBufferList, entry_count));
        if (!frame.more_entries(lim)) break;
    } while (true);
    frame.finish_with_esi();
    return Outcome::reset_entries;
}

} // namespace sound_sg_buffer_reset_flags
} // namespace halo2::native_sound_sg_buffer_reset_flags

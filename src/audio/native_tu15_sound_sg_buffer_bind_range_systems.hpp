#pragma once
// Native TU1.5 sound scatter-gather buffer range bind (38BB54).
// Pure logic: sets descriptor entries_ptr = [0x3913A0] + (start_idx << 4) and
// entry_count = count, then calls 38A9C4 to reset all entry flags.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sg_buffer_bind_range {

inline constexpr std::uint32_t sg_table_base_global = 0x3913a0u;
inline constexpr std::uint32_t entry_stride_shift = 4u;
inline constexpr std::uint32_t ret_pop_bytes = 8u;

struct SgBufferList {
    std::uint32_t entries_ptr;
    std::uint32_t entry_count;
};
static_assert(offsetof(SgBufferList, entries_ptr) == 0x0u);
static_assert(offsetof(SgBufferList, entry_count) == 0x4u);

namespace sound_sg_buffer_bind_range {

enum class Access : unsigned {
    arg_start_idx_read,
    sg_table_base_read,
    entries_ptr_write,
    arg_count_read,
    entry_count_write,
};

enum class Outcome : unsigned {
    bound_range,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t start = memory.load32(arg_start_idx_read, frame.esp_off(4u));
    const std::uint32_t shifted = frame.shift_start(start, entry_stride_shift);
    const std::uint32_t base = memory.load32(sg_table_base_read, sg_table_base_global);
    const std::uint32_t ptr = frame.add_base(shifted, base);
    memory.store32(entries_ptr_write, frame.ecx_val() + offsetof(SgBufferList, entries_ptr), ptr);
    const std::uint32_t count = memory.load32(arg_count_read, frame.esp_off(8u));
    memory.store32(entry_count_write, frame.ecx_val() + offsetof(SgBufferList, entry_count), count);
    frame.call_reset_flags();
    frame.finish(ret_pop_bytes);
    return Outcome::bound_range;
}

} // namespace sound_sg_buffer_bind_range
} // namespace halo2::native_sound_sg_buffer_bind_range

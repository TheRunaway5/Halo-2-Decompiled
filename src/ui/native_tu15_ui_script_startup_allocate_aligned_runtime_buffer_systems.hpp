#pragma once
// Pure native logic for aligned runtime pool buffer allocation (0x00126890).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_allocate_aligned_runtime_buffer {

inline constexpr std::uint32_t kRuntimePoolBaseAddr = 0x4f2950u;
inline constexpr std::uint32_t kRuntimePoolOffsetAddr = 0x4f2954u;
inline constexpr std::uint32_t kRuntimePoolTrackerAddr = 0x4f295cu;
inline constexpr std::uint32_t kRecordAllocationTarget = 0x166a80u;
inline constexpr std::uint32_t kRecordStrideBytes = 4u;

struct AlignedRuntimePool {
    std::uint32_t base_ptr;
    std::uint32_t used_bytes;
    std::uint32_t reserved;
    std::uint32_t tracker;
};
static_assert(offsetof(AlignedRuntimePool, base_ptr) == 0x0u);
static_assert(offsetof(AlignedRuntimePool, used_bytes) == 0x4u);
static_assert(offsetof(AlignedRuntimePool, tracker) == 0xcu);

namespace ui_script_startup_allocate_aligned_runtime_buffer {

enum class Access : unsigned {
    base_ptr_r,
    used_bytes_r,
    local_size_w,
    used_bytes_w,
};

enum class Outcome : unsigned {
    allocated,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.reserve_local_slot();
    const std::uint32_t base = memory.load32(Access::base_ptr_r, kRuntimePoolBaseAddr);
    const std::uint32_t align = control.compute_alignment_bytes();
    const std::uint32_t used = memory.load32(Access::used_bytes_r, kRuntimePoolOffsetAddr);
    const std::uint32_t rounded_size = control.compute_padded_allocation(base, used, align);
    const std::uint32_t next_used = control.advance_used(used, rounded_size);
    memory.store32(Access::local_size_w, control.local_size_addr(), rounded_size);
    control.prepare_tracker_call();
    memory.store32(Access::used_bytes_w, kRuntimePoolOffsetAddr, next_used);
    control.call_record_allocation();
    control.finish_aligned(align);
    return Outcome::allocated;
}

} // namespace ui_script_startup_allocate_aligned_runtime_buffer
} // namespace halo2::native_ui_script_startup_allocate_aligned_runtime_buffer

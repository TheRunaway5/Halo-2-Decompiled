#pragma once
// Pure native logic for tag runtime pool 4-byte allocation (0x000D7320).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_allocate_tag_memory_block {

inline constexpr std::uint32_t kRuntimePoolBaseAddr = 0x4f2950u;
inline constexpr std::uint32_t kRuntimePoolOffsetAddr = 0x4f2954u;
inline constexpr std::uint32_t kRuntimePoolTrackerAddr = 0x4f295cu;
inline constexpr std::uint32_t kTagBlockSlotAddr = 0x4ecbf4u;
inline constexpr std::uint32_t kBlockSizeBytes = 4u;
inline constexpr std::uint32_t kRecordAllocationTarget = 0x166a80u;

struct RuntimePoolHeader {
    std::uint32_t base_ptr;
    std::uint32_t used_bytes;
    std::uint32_t reserved;
    std::uint32_t tracker;
};
static_assert(offsetof(RuntimePoolHeader, base_ptr) == 0x0u);
static_assert(offsetof(RuntimePoolHeader, used_bytes) == 0x4u);
static_assert(offsetof(RuntimePoolHeader, tracker) == 0xcu);

namespace ui_script_startup_allocate_tag_memory_block {

enum class Access : unsigned {
    used_bytes_r,
    base_ptr_r,
    used_bytes_w,
    local_size_w,
    tag_block_w,
};

enum class Outcome : unsigned {
    allocated,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.reserve_local_slot();
    const std::uint32_t used = memory.load32(Access::used_bytes_r, kRuntimePoolOffsetAddr);
    const std::uint32_t base = memory.load32(Access::base_ptr_r, kRuntimePoolBaseAddr);
    control.save_registers();
    const std::uint32_t block = control.compute_block_address(used, base);
    const std::uint32_t next_used = control.advance_used(used, kBlockSizeBytes);
    memory.store32(Access::used_bytes_w, kRuntimePoolOffsetAddr, next_used);
    const std::uint32_t local_size_addr = control.prepare_tracker_call();
    memory.store32(Access::local_size_w, local_size_addr, kBlockSizeBytes);
    control.call_record_allocation();
    control.restore_after_call();
    memory.store32(Access::tag_block_w, kTagBlockSlotAddr, block);
    control.finish();
    return Outcome::allocated;
}

} // namespace ui_script_startup_allocate_tag_memory_block
} // namespace halo2::native_ui_script_startup_allocate_tag_memory_block

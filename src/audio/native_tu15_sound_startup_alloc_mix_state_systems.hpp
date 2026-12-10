#pragma once
// Native TU1.5 sound startup mix state bump allocation (12EB50).
// Aligns the startup arena cursor to 16 bytes, reserves 0xCC bytes, logs the
// allocation via 166A80, stores the resulting pointer to 0x51DF3C, and clears
// the initialized flag at 0x51DF40.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_startup_alloc_mix_state {

inline constexpr std::uint32_t kArenaBasePtrAddr = 0x51db00u;
inline constexpr std::uint32_t kArenaOffsetAddr = 0x51db04u;
inline constexpr std::uint32_t kArenaNameAddr = 0x51db08u;
inline constexpr std::uint32_t kMixStatePtrAddr = 0x51df3cu;
inline constexpr std::uint32_t kMixStateReadyAddr = 0x51df40u;

inline constexpr std::uint32_t kAlignPad = 0xfu;
inline constexpr std::uint32_t kAlignMask = 0xfffffff0u;
inline constexpr std::uint32_t kBlockSize = 0xccu;
inline constexpr std::uint32_t kDeltaStackOff = 0x8u;
inline constexpr std::uint32_t kDeltaArgStackOff = 0xcu;
inline constexpr std::uint32_t kLogTag = 0x4u;
inline constexpr std::uint32_t kLogAllocTarget = 0x166a80u;

struct ArenaScratchFrame {
    std::uint32_t saved_edi;
    std::uint32_t saved_esi;
    std::uint32_t delta_slot;
};
static_assert(offsetof(ArenaScratchFrame, delta_slot) == kDeltaStackOff);

struct sound_startup_alloc_mix_state {
    enum class Access : unsigned {
        arena_offset_read,
        arena_base_read,
        delta_slot_write,
        arena_offset_write,
        mix_state_ptr_write,
        mix_state_ready_write,
    };

    enum class Outcome : unsigned {
        allocated,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.push_ecx();
        const std::uint32_t cur_off = memory.load32(Access::arena_offset_read, kArenaOffsetAddr);
        const std::uint32_t base = memory.load32(Access::arena_base_read, kArenaBasePtrAddr);
        const auto alloc = abi.compute_aligned_alloc(base, cur_off, kAlignPad, kAlignMask, kBlockSize);
        memory.store32(Access::delta_slot_write, abi.esp_val() + kDeltaStackOff, alloc.delta);
        abi.prepare_log_call(kArenaNameAddr, kLogTag, kDeltaArgStackOff);
        memory.store32(Access::arena_offset_write, kArenaOffsetAddr, alloc.new_off);
        abi.call_log_alloc(kLogAllocTarget);
        memory.store32(Access::mix_state_ptr_write, kMixStatePtrAddr, alloc.aligned_ptr);
        memory.store8(Access::mix_state_ready_write, kMixStateReadyAddr, 0u);
        abi.finish();
        return Outcome::allocated;
    }
};

} // namespace halo2::native_sound_startup_alloc_mix_state

#pragma once
// Native TU1.5 sound startup DSP image loader (1972C0).
// Locks the DSP image section, bump-allocates a 0x48-byte DSP runtime state
// block (0x51DF90), downloads the image via 38594D, unlocks the section, and
// on success queries four DSP effect info descriptors (indices 4..7) via 3856C6.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_startup_load_dsp_image {

inline constexpr std::uint32_t kArenaBasePtrAddr = 0x51db00u;
inline constexpr std::uint32_t kArenaOffsetAddr = 0x51db04u;
inline constexpr std::uint32_t kArenaNameAddr = 0x51db08u;
inline constexpr std::uint32_t kDspStatePtrAddr = 0x51df90u;
inline constexpr std::uint32_t kDspSectionNameAddr = 0x45fcd0u;

inline constexpr std::uint32_t kStackFrameSize = 0x8u;
inline constexpr std::uint32_t kArgDsoundOff = 0x14u;
inline constexpr std::uint32_t kDeltaSlotOff = 0x1cu;
inline constexpr std::uint32_t kDeltaArgOff = 0x20u;
inline constexpr std::uint32_t kDescPtrOff = 0x18u;
inline constexpr std::uint32_t kDescField0Off = 0x20u;
inline constexpr std::uint32_t kDescField1Off = 0x24u;
inline constexpr std::uint32_t kAlignPad = 0x3u;
inline constexpr std::uint32_t kAlignMask = 0xfffffffcu;
inline constexpr std::uint32_t kDspStateSize = 0x48u;
inline constexpr std::uint32_t kLogTag = 0x4u;
inline constexpr std::uint32_t kDescVal0 = 0x9u;
inline constexpr std::uint32_t kDescVal1 = 0xau;
inline constexpr std::uint32_t kEffectQueryFlags = 0x20u;
inline constexpr std::uint32_t kEffectQuerySize = 0x8u;
inline constexpr std::uint32_t kStackPopBytes = 4u;

inline constexpr std::uint32_t kLockSectionTarget = 0x2df851u;
inline constexpr std::uint32_t kLogAllocTarget = 0x166a80u;
inline constexpr std::uint32_t kDownloadImageTarget = 0x38594du;
inline constexpr std::uint32_t kUnlockSectionTarget = 0x2df86cu;
inline constexpr std::uint32_t kQueryEffectInfoTarget = 0x3856c6u;

struct DspRuntimeState {
    std::uint32_t image_desc;
    std::uint32_t invalid_slots[7];
    std::uint16_t invalid_tail;
    std::uint16_t zero_a;
    std::uint16_t zero_b;
    std::uint16_t pad;
    std::uint64_t effect_info[4];
};
static_assert(offsetof(DspRuntimeState, invalid_slots) == 0x4u);
static_assert(offsetof(DspRuntimeState, invalid_tail) == 0x20u);
static_assert(offsetof(DspRuntimeState, zero_a) == 0x22u);
static_assert(offsetof(DspRuntimeState, zero_b) == 0x24u);
static_assert(offsetof(DspRuntimeState, effect_info) == 0x28u);
static_assert(sizeof(DspRuntimeState) == kDspStateSize);

struct sound_startup_load_dsp_image {
    enum class Access : unsigned {
        arg_dsound_read,
        arena_offset_read,
        arena_base_read,
        delta_slot_write,
        arena_offset_write,
        init_neg_0_write,
        init_neg_1_write,
        init_neg_2_write,
        init_neg_3_write,
        init_neg_4_write,
        init_neg_5_write,
        init_neg_6_write,
        init_neg_tail_write,
        init_zero_a_write,
        init_zero_b_write,
        dsp_state_ptr_write,
        desc_field0_write,
        desc_field1_write,
        dsp_state_q0_read,
        dsp_state_q1_read,
        dsp_state_q2_read,
        dsp_state_q3_read,
    };

    enum class Outcome : unsigned {
        section_missing,
        download_failed,
        loaded_and_queried,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.prologue(kStackFrameSize);
        const std::uint32_t dsound = memory.load32(Access::arg_dsound_read, abi.esp_val() + kArgDsoundOff);
        if (!abi.lock_dsp_section(kDspSectionNameAddr, kLockSectionTarget)) {
            abi.finish(kStackFrameSize, kStackPopBytes);
            return Outcome::section_missing;
        }
        const std::uint32_t cur_off = memory.load32(Access::arena_offset_read, kArenaOffsetAddr);
        const std::uint32_t base = memory.load32(Access::arena_base_read, kArenaBasePtrAddr);
        const auto alloc = abi.compute_aligned_alloc(base, cur_off, kAlignPad, kAlignMask, kDspStateSize);
        memory.store32(Access::delta_slot_write, abi.esp_val() + kDeltaSlotOff, alloc.delta);
        abi.prepare_log_call(kArenaNameAddr, kLogTag, kDeltaArgOff);
        memory.store32(Access::arena_offset_write, kArenaOffsetAddr, alloc.new_off);
        abi.call_log_alloc(kLogAllocTarget);

        const std::uint32_t neg_base = abi.prepare_init_slots(alloc.aligned_ptr);
        memory.store32(Access::init_neg_0_write, neg_base + 0x0u, 0xffffffffu);
        memory.store32(Access::init_neg_1_write, neg_base + 0x4u, 0xffffffffu);
        memory.store32(Access::init_neg_2_write, neg_base + 0x8u, 0xffffffffu);
        memory.store32(Access::init_neg_3_write, neg_base + 0xcu, 0xffffffffu);
        memory.store32(Access::init_neg_4_write, neg_base + 0x10u, 0xffffffffu);
        memory.store32(Access::init_neg_5_write, neg_base + 0x14u, 0xffffffffu);
        memory.store32(Access::init_neg_6_write, neg_base + 0x18u, 0xffffffffu);
        memory.store16(Access::init_neg_tail_write, neg_base + 0x1cu, 0xffffu);

        abi.clear_eax();
        memory.store16(Access::init_zero_a_write, alloc.aligned_ptr + offsetof(DspRuntimeState, zero_a), 0u);
        abi.push_dsp_ptr(alloc.aligned_ptr);
        memory.store16(Access::init_zero_b_write, alloc.aligned_ptr + offsetof(DspRuntimeState, zero_b), 0u);
        abi.prepare_download_args(kDescPtrOff, kDspSectionNameAddr);
        memory.store32(Access::dsp_state_ptr_write, kDspStatePtrAddr, alloc.aligned_ptr);
        memory.store32(Access::desc_field0_write, abi.esp_val() + kDescField0Off, kDescVal0);
        memory.store32(Access::desc_field1_write, abi.esp_val() + kDescField1Off, kDescVal1);
        const bool ok = abi.download_and_unlock(kDownloadImageTarget, kDspSectionNameAddr, kUnlockSectionTarget);
        if (!ok) {
            abi.finish(kStackFrameSize, kStackPopBytes);
            return Outcome::download_failed;
        }
        const std::uint32_t st0 = memory.load32(Access::dsp_state_q0_read, kDspStatePtrAddr);
        abi.query_effect_info(0u, dsound, st0, offsetof(DspRuntimeState, effect_info) + 0x0u,
                              4u, kEffectQueryFlags, kEffectQuerySize, kQueryEffectInfoTarget);
        const std::uint32_t st1 = memory.load32(Access::dsp_state_q1_read, kDspStatePtrAddr);
        abi.query_effect_info(1u, dsound, st1, offsetof(DspRuntimeState, effect_info) + 0x8u,
                              5u, kEffectQueryFlags, kEffectQuerySize, kQueryEffectInfoTarget);
        const std::uint32_t st2 = memory.load32(Access::dsp_state_q2_read, kDspStatePtrAddr);
        abi.query_effect_info(2u, dsound, st2, offsetof(DspRuntimeState, effect_info) + 0x10u,
                              6u, kEffectQueryFlags, kEffectQuerySize, kQueryEffectInfoTarget);
        const std::uint32_t st3 = memory.load32(Access::dsp_state_q3_read, kDspStatePtrAddr);
        abi.query_effect_info(3u, dsound, st3, offsetof(DspRuntimeState, effect_info) + 0x18u,
                              7u, kEffectQueryFlags, kEffectQuerySize, kQueryEffectInfoTarget);
        abi.finish(kStackFrameSize, kStackPopBytes);
        return Outcome::loaded_and_queried;
    }
};

} // namespace halo2::native_sound_startup_load_dsp_image

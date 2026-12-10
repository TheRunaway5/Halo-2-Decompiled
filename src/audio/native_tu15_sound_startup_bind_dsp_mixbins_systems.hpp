#pragma once
// Native TU1.5 sound startup DSP mixbin binder (1973E0).
// Verifies the loaded DSP image has 15 effects (0xF), iterates five static
// effect-table entries at 0x44ED54 (stride 8), queries each effect's state
// via 3856C6, decodes mixbin offsets in [0xC00..0xFE0] or [0x1400..0x17E0],
// and invokes 2275A0 to bind matching mixbin streams.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_startup_bind_dsp_mixbins {

inline constexpr std::uint32_t kDspStatePtrAddr = 0x51df90u;
inline constexpr std::uint32_t kEffectTableAddr = 0x44ed54u;

inline constexpr std::uint32_t kStackFrameSize = 0x3cu;
inline constexpr std::uint32_t kExpectedEffectCount = 0xfu;
inline constexpr std::uint32_t kEffectTableBytes = 0x28u; // 5 entries * 8 bytes
inline constexpr std::uint32_t kEffectEntryStride = 0x8u;
inline constexpr std::uint32_t kInfoStackOff = 0x8u;
inline constexpr std::uint32_t kInfoDataStackOff = 0x18u;
inline constexpr std::uint32_t kInfoStructSize = 0x3cu;
inline constexpr std::uint32_t kRange1Min = 0xc00u;
inline constexpr std::uint32_t kRange1Max = 0xfe0u;
inline constexpr std::uint32_t kRange2Min = 0x1400u;
inline constexpr std::uint32_t kRange2Max = 0x17e0u;
inline constexpr std::uint32_t kInvalidMixbin = 0xffffffffu;
inline constexpr std::uint8_t kBindMask = 0x2u;

inline constexpr std::uint32_t kQueryEffectInfoTarget = 0x3856c6u;
inline constexpr std::uint32_t kAllocMixbinStreamTarget = 0x2275a0u;

struct DspRuntimeHeader {
    std::uint32_t image_desc_ptr;
};
static_assert(offsetof(DspRuntimeHeader, image_desc_ptr) == 0x0u);

struct DspImageDesc {
    std::uint32_t effect_count;
};
static_assert(offsetof(DspImageDesc, effect_count) == 0x0u);

struct DspMixbinTableEntry {
    std::uint32_t effect_index;
    std::uint32_t field_index;
};
static_assert(offsetof(DspMixbinTableEntry, effect_index) == 0x0u);
static_assert(offsetof(DspMixbinTableEntry, field_index) == 0x4u);
static_assert(sizeof(DspMixbinTableEntry) == kEffectEntryStride);

struct sound_startup_bind_dsp_mixbins {
    enum class Access : unsigned {
        dsp_state_ptr_read,
        dsp_image_desc_ptr_read,
        dsp_effect_count_read,
        entry_effect_index_read,
        entry_field_index_read,
        info_field_value_read,
        entry_effect_mask_read,
    };

    enum class Outcome : unsigned {
        effect_count_mismatch,
        scanned_no_bind,
        scanned_with_bind,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint32_t dsp_state = memory.load32(Access::dsp_state_ptr_read, kDspStatePtrAddr);
        const std::uint32_t desc_ptr = memory.load32(Access::dsp_image_desc_ptr_read,
                                                     dsp_state + offsetof(DspRuntimeHeader, image_desc_ptr));
        const std::uint32_t count = memory.load32(Access::dsp_effect_count_read,
                                                  desc_ptr + offsetof(DspImageDesc, effect_count));
        if (!abi.alloc_frame_and_check_count(kStackFrameSize, count, kExpectedEffectCount)) {
            abi.finish_early(kStackFrameSize);
            return Outcome::effect_count_mismatch;
        }
        std::uint32_t off = abi.init_loop();
        bool any_bound = false;
        for (;;) {
            const std::uint32_t eff_idx = memory.load32(Access::entry_effect_index_read,
                                                        kEffectTableAddr + off + offsetof(DspMixbinTableEntry, effect_index));
            abi.query_effect_info(eff_idx, kInfoStructSize, kInfoStackOff, kQueryEffectInfoTarget);
            const std::uint32_t field_idx = memory.load32(Access::entry_field_index_read,
                                                          kEffectTableAddr + off + offsetof(DspMixbinTableEntry, field_index));
            const std::uint32_t raw_val = memory.load32(Access::info_field_value_read,
                                                        abi.esp_val() + kInfoDataStackOff + field_idx * 4u);
            const std::uint32_t mixbin = abi.decode_mixbin(raw_val, kRange1Min, kRange1Max, kRange2Min, kRange2Max, kInvalidMixbin);
            const std::uint32_t mask_idx = memory.load32(Access::entry_effect_mask_read,
                                                         kEffectTableAddr + off + offsetof(DspMixbinTableEntry, effect_index));
            if (abi.should_bind(mask_idx, kBindMask, mixbin, kInvalidMixbin)) {
                abi.bind_mixbin(mixbin, kAllocMixbinStreamTarget);
                any_bound = true;
            }
            if (!abi.advance_loop(off, kEffectEntryStride, kEffectTableBytes)) break;
        }
        abi.finish_after_loop(kStackFrameSize);
        return any_bound ? Outcome::scanned_with_bind : Outcome::scanned_no_bind;
    }
};

} // namespace halo2::native_sound_startup_bind_dsp_mixbins

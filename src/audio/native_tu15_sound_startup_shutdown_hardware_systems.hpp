#pragma once
// Native TU1.5 sound hardware shutdown pass (2254F0).
// Invokes pre-shutdown hook 225CA0, releases all active voice COM interfaces
// (vtable +0x4) and clears the voice count, releases all mixbin stream buffer
// pairs via 384025, releases the primary DirectSound interface via 38400A,
// tears down the sound mutex at 0x48B8E8 via 2B7E80, and clears global
// mix-state and initialized flags.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_startup_shutdown_hardware {

inline constexpr std::uint32_t kSoundHwStatePtrAddr = 0x52d674u;
inline constexpr std::uint32_t kMixStatePtrAddr = 0x51df3cu;
inline constexpr std::uint32_t kSoundMutexAddr = 0x48b8e8u;

inline constexpr std::uint32_t kVoiceSlotStride = 0x34u;
inline constexpr std::uint32_t kMixbinSlotStride = 0x3cu;

inline constexpr std::uint32_t kPreShutdownTarget = 0x225ca0u;
inline constexpr std::uint32_t kReleaseStreamTarget = 0x384025u;
inline constexpr std::uint32_t kReleaseDsoundTarget = 0x38400au;
inline constexpr std::uint32_t kCleanupMutexTarget = 0x2b7e80u;

struct VoiceSlot {
    std::byte pad0[0x24];
    std::uint32_t com_obj;
    std::byte pad1[0xc];
};
static_assert(offsetof(VoiceSlot, com_obj) == 0x24u);
static_assert(sizeof(VoiceSlot) == kVoiceSlotStride);

struct MixbinSlot {
    std::byte pad0[0x34];
    std::uint32_t secondary_buf;
    std::uint32_t primary_buf;
};
static_assert(offsetof(MixbinSlot, secondary_buf) == 0x34u);
static_assert(offsetof(MixbinSlot, primary_buf) == 0x38u);
static_assert(sizeof(MixbinSlot) == kMixbinSlotStride);

struct SoundHwState {
    std::uint8_t initialized;
    std::byte pad0[0x3];
    std::int16_t voice_count;
    std::int16_t mixbin_count;
    std::byte pad1[0x4];
    VoiceSlot voices[128];
    std::byte pad2[0xc];
    MixbinSlot mixbins[64];
    std::byte pad3[0x198];
    std::uint32_t dsound_ptr;
};
static_assert(offsetof(SoundHwState, initialized) == 0x0u);
static_assert(offsetof(SoundHwState, voice_count) == 0x4u);
static_assert(offsetof(SoundHwState, mixbin_count) == 0x6u);
static_assert(offsetof(SoundHwState, voices) == 0xcu);
static_assert(offsetof(SoundHwState, voices) + offsetof(VoiceSlot, com_obj) == 0x30u);
static_assert(offsetof(SoundHwState, mixbins) == 0x1a18u);
static_assert(offsetof(SoundHwState, mixbins) + offsetof(MixbinSlot, secondary_buf) == 0x1a4cu);
static_assert(offsetof(SoundHwState, dsound_ptr) == 0x2ab0u);

struct ComVtable {
    std::uint32_t addref;
    std::uint32_t release;
};
static_assert(offsetof(ComVtable, release) == 0x4u);

struct sound_startup_shutdown_hardware {
    enum class Access : unsigned {
        hw_state_ptr_read,
        voice_count_check_read,
        voice_obj_read,
        voice_vtable_ptr_read,
        voice_release_fn_read,
        hw_state_after_voice_read,
        voice_obj_clear_write,
        voice_count_loop_read,
        voice_count_clear_write,
        mixbin_count_check_read,
        mixbin_sec_read,
        hw_state_after_sec_read,
        mixbin_sec_clear_write,
        mixbin_pri_read,
        hw_state_after_pri_read,
        mixbin_pri_clear_write,
        mixbin_count_loop_read,
        dsound_ptr_read,
        hw_state_after_ds_read,
        dsound_ptr_clear_write,
        hw_state_final_read,
        mix_state_clear_write,
        hw_initialized_clear_write,
    };

    enum class Outcome : unsigned {
        nothing_active,
        released_voices_only,
        released_mixbins_or_dsound,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.prologue_and_pre_shutdown(kPreShutdownTarget);
        std::uint32_t hw = memory.load32(Access::hw_state_ptr_read, kSoundHwStatePtrAddr);
        bool released_voice = false;
        bool released_other = false;

        if (abi.init_zero_and_has_voices_array(hw, offsetof(SoundHwState, voices))) {
            abi.zero_ebp();
            const std::uint16_t vc0 = memory.load16(Access::voice_count_check_read, hw + offsetof(SoundHwState, voice_count));
            if (abi.is_positive16(vc0)) {
                std::uint32_t byte_off = abi.zero_edi();
                for (;;) {
                    const std::uint32_t vobj = memory.load32(Access::voice_obj_read,
                                                             hw + byte_off + (offsetof(SoundHwState, voices) + offsetof(VoiceSlot, com_obj)));
                    const std::uint32_t slot_addr = abi.check_voice_obj(vobj, hw, byte_off,
                                                                        offsetof(SoundHwState, voices) + offsetof(VoiceSlot, com_obj));
                    if (slot_addr != 0u) {
                        const std::uint32_t vtbl = memory.load32(Access::voice_vtable_ptr_read, vobj);
                        abi.push_voice_obj(vobj);
                        const std::uint32_t fn = memory.load32(Access::voice_release_fn_read, vtbl + offsetof(ComVtable, release));
                        abi.call_voice_release(fn);
                        hw = memory.load32(Access::hw_state_after_voice_read, kSoundHwStatePtrAddr);
                        memory.store32(Access::voice_obj_clear_write, slot_addr, 0u);
                        released_voice = true;
                    }
                    const std::uint16_t vc = memory.load16(Access::voice_count_loop_read, hw + offsetof(SoundHwState, voice_count));
                    if (!abi.advance_voice_loop(vc, byte_off, kVoiceSlotStride)) break;
                }
            }
            memory.store16(Access::voice_count_clear_write, hw + offsetof(SoundHwState, voice_count), 0u);
        }

        if (abi.has_mixbins_array(hw, offsetof(SoundHwState, mixbins))) {
            abi.zero_ebp();
            const std::uint16_t mc0 = memory.load16(Access::mixbin_count_check_read, hw + offsetof(SoundHwState, mixbin_count));
            if (abi.is_positive16(mc0)) {
                std::uint32_t byte_off = abi.zero_edi();
                for (;;) {
                    const std::uint32_t sec = memory.load32(Access::mixbin_sec_read,
                                                            hw + byte_off + (offsetof(SoundHwState, mixbins) + offsetof(MixbinSlot, secondary_buf)));
                    const std::uint32_t entry_addr = abi.prepare_mixbin_entry(hw, byte_off, offsetof(SoundHwState, mixbins));
                    if (abi.is_nonzero_ebx_cmp(sec)) {
                        abi.release_mixbin_sec(sec, kReleaseStreamTarget);
                        hw = memory.load32(Access::hw_state_after_sec_read, kSoundHwStatePtrAddr);
                        memory.store32(Access::mixbin_sec_clear_write, entry_addr + offsetof(MixbinSlot, secondary_buf), 0u);
                        released_other = true;
                    }
                    const std::uint32_t pri = memory.load32(Access::mixbin_pri_read, entry_addr + offsetof(MixbinSlot, primary_buf));
                    if (abi.is_nonzero_ebx_cmp(pri)) {
                        abi.release_mixbin_pri(pri, kReleaseStreamTarget);
                        hw = memory.load32(Access::hw_state_after_pri_read, kSoundHwStatePtrAddr);
                        memory.store32(Access::mixbin_pri_clear_write, entry_addr + offsetof(MixbinSlot, primary_buf), 0u);
                        released_other = true;
                    }
                    const std::uint16_t mc = memory.load16(Access::mixbin_count_loop_read, hw + offsetof(SoundHwState, mixbin_count));
                    if (!abi.advance_mixbin_loop(mc, byte_off, kMixbinSlotStride)) break;
                }
            }
        }

        const std::uint32_t ds = memory.load32(Access::dsound_ptr_read, hw + offsetof(SoundHwState, dsound_ptr));
        if (abi.is_nonzero_ebx_cmp(ds)) {
            abi.release_dsound(ds, kReleaseDsoundTarget);
            const std::uint32_t hw2 = memory.load32(Access::hw_state_after_ds_read, kSoundHwStatePtrAddr);
            memory.store32(Access::dsound_ptr_clear_write, hw2 + offsetof(SoundHwState, dsound_ptr), 0u);
            released_other = true;
        }

        abi.cleanup_mutex(kSoundMutexAddr, kCleanupMutexTarget);
        const std::uint32_t hw_fin = memory.load32(Access::hw_state_final_read, kSoundHwStatePtrAddr);
        abi.pop_edi_esi_ebp();
        memory.store32(Access::mix_state_clear_write, kMixStatePtrAddr, 0u);
        memory.store8(Access::hw_initialized_clear_write, hw_fin + offsetof(SoundHwState, initialized), 0u);
        abi.finish();

        if (released_other) return Outcome::released_mixbins_or_dsound;
        if (released_voice) return Outcome::released_voices_only;
        return Outcome::nothing_active;
    }
};

} // namespace halo2::native_sound_startup_shutdown_hardware

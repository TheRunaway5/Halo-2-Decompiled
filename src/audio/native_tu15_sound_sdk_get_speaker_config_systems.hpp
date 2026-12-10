#pragma once
// Pure native logic for Xbox audio speaker configuration read (0x0033C29D).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_get_speaker_config {

inline constexpr std::uint32_t kSpeakerConfigPtrImportAddr = 0x41b784u;

struct SpeakerConfigSlot {
    std::uint32_t speaker_flags;
};
static_assert(offsetof(SpeakerConfigSlot, speaker_flags) == 0x0u);

namespace sound_sdk_get_speaker_config {

enum class Access : unsigned {
    config_ptr_r,
    config_val_r,
};

enum class Outcome : unsigned {
    loaded,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t slot = memory.load32(Access::config_ptr_r, kSpeakerConfigPtrImportAddr);
    (void)memory.load32(Access::config_val_r, slot + std::uint32_t(offsetof(SpeakerConfigSlot, speaker_flags)));
    control.finish();
    return Outcome::loaded;
}

} // namespace sound_sdk_get_speaker_config
} // namespace halo2::native_sound_sdk_get_speaker_config

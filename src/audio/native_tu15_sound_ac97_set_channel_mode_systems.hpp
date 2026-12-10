#pragma once
// Native TU1.5 AC97 SPDIF channel mode setter (38EE84).
// Under lock (383D70/383D92), if channel->type == 1 (SPDIF), stores mode into
// channel->spdif_mode (+0x28) and MMIO register 0xFEC0017C.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_set_channel_mode {

struct Ac97SpdifChannelLayout {
    std::uint32_t channel_type;
    std::uint32_t pad04[9];
    std::uint32_t spdif_mode;
};
static_assert(offsetof(Ac97SpdifChannelLayout, channel_type) == 0x0u);
static_assert(offsetof(Ac97SpdifChannelLayout, spdif_mode) == 0x28u);

inline constexpr std::uint32_t kLockAcquireTarget = 0x383d70u;
inline constexpr std::uint32_t kLockReleaseTarget = 0x383d92u;
inline constexpr std::uint32_t kMmioSpdifModeReg = 0xfec0017cu;

struct sound_ac97_set_channel_mode {
    enum class Access : unsigned { lock_clr_r, lock_clr_w, type_r, mode_arg_r, mode_w, mmio_w };
    enum class Outcome : unsigned { channel_not_spdif, channel_spdif_updated };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t bp = port.prolog_frame();
        const std::uint32_t prev = memory.load32(lock_clr_r, bp - 4u);
        memory.store32(lock_clr_w, bp - 4u, port.zero_with_and(prev));
        const std::uint32_t ch = port.prolog_lock();

        const std::uint32_t ctype = memory.load32(type_r, ch);
        Outcome out = Outcome::channel_not_spdif;
        if (port.is_spdif(ctype)) {
            const std::uint32_t mode = memory.load32(mode_arg_r, bp + 8u);
            memory.store32(mode_w, ch + 0x28u, mode);
            memory.store32(mmio_w, kMmioSpdifModeReg, mode);
            out = Outcome::channel_spdif_updated;
        }
        port.unlock_and_return();
        return out;
    }
};

} // namespace halo2::native_sound_ac97_set_channel_mode

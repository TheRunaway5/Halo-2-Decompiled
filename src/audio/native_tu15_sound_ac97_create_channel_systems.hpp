#pragma once
// Native TU1.5 AC97 channel factory (38EEF1).
// Under lock (383D70/383D92), allocates a 0x30-byte channel object via 387A32,
// initializes channel_type (+0), default mode 0x2000000 (+0x28), parent device
// (+8), records slot in device->channels[id], writes optional *out_channel, and
// returns S_OK (0) or E_OUTOFMEMORY (0x8007000E).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_create_channel {

struct Ac97CreatedChannelLayout {
    std::uint32_t channel_type;
    std::uint32_t pad04;
    std::uint32_t parent_device;
    std::uint32_t pad0c[7];
    std::uint32_t default_mode;
};
static_assert(offsetof(Ac97CreatedChannelLayout, channel_type) == 0x0u);
static_assert(offsetof(Ac97CreatedChannelLayout, parent_device) == 0x8u);
static_assert(offsetof(Ac97CreatedChannelLayout, default_mode) == 0x28u);

inline constexpr std::uint32_t kLockAcquireTarget = 0x383d70u;
inline constexpr std::uint32_t kLockReleaseTarget = 0x383d92u;
inline constexpr std::uint32_t kAllocTarget = 0x387a32u;
inline constexpr std::uint32_t kAllocTag = 0x626f5344u;
inline constexpr std::uint32_t kDefaultSpdifMode = 0x2000000u;

struct sound_ac97_create_channel {
    enum class Access : unsigned {
        lock_clr_r, lock_clr_w, id_arg_r,
        ch_type_w, ch_mode_w, ch_dev_w,
        dev_slot_w, out_ptr_r, out_val_w,
    };
    enum class Outcome : unsigned { alloc_failed, created_without_out_ptr, created_with_out_ptr };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t bp = port.prolog_frame();
        const std::uint32_t prev = memory.load32(lock_clr_r, bp - 4u);
        memory.store32(lock_clr_w, bp - 4u, port.zero_with_and(prev));
        const std::uint32_t dev = port.prolog_lock();

        std::uint32_t ch = port.alloc_channel();
        const bool ok = port.test_alloc(ch);
        const std::uint32_t id = memory.load32(id_arg_r, bp + 8u);
        if (ok) {
            memory.store32(ch_type_w, ch, id);
            memory.store32(ch_mode_w, ch + 0x28u, kDefaultSpdifMode);
            memory.store32(ch_dev_w, ch + 8u, dev);
        } else {
            ch = port.zero_eax();
        }
        memory.store32(dev_slot_w, dev + id * 4u, ch);
        const bool hr_neg = port.compute_hr(ch);
        Outcome out = Outcome::alloc_failed;
        if (!hr_neg) {
            const std::uint32_t out_ptr = memory.load32(out_ptr_r, bp + 0xcu);
            if (port.test_out_ptr(out_ptr)) {
                memory.store32(out_val_w, out_ptr, ch);
                out = Outcome::created_with_out_ptr;
            } else {
                out = Outcome::created_without_out_ptr;
            }
        }
        port.unlock_and_return();
        return out;
    }
};

} // namespace halo2::native_sound_ac97_create_channel

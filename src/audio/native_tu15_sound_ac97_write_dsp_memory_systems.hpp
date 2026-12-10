#pragma once
// Native TU1.5 AC97 DSP helper: forward DSP memory write (38851E).
// Computes &device->base_address (+4), loads interface pointer (+8), forwards
// (offset, size, &base_address) to DSP interface method 0x38DE07.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_write_dsp_memory {

struct DspChannelDeviceLayout {
    std::uint32_t vtable;
    std::uint32_t base_address;
    std::uint32_t interface_ptr;
};
static_assert(offsetof(DspChannelDeviceLayout, base_address) == 0x4u);
static_assert(offsetof(DspChannelDeviceLayout, interface_ptr) == 0x8u);

inline constexpr std::uint32_t kWriteDspTarget = 0x38de07u;

struct sound_ac97_write_dsp_memory {
    enum class Access : unsigned { iface_r, size_r, offset_r };
    enum class Outcome : unsigned { forwarded };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t dev = port.entry_device();
        const std::uint32_t base_ptr = port.compute_base_ptr(dev);
        (void)memory.load32(iface_r, dev + 8u);
        port.push_base_ptr(base_ptr);
        const std::uint32_t size = memory.load32(size_r, port.esp() + 0xcu);
        port.push_size(size);
        const std::uint32_t offset = memory.load32(offset_r, port.esp() + 0xcu);
        port.push_offset(offset);
        port.call_write();
        port.finish();
        return Outcome::forwarded;
    }
};

} // namespace halo2::native_sound_ac97_write_dsp_memory

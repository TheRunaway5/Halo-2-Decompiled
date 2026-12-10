#pragma once
// Native TU1.5 AC97 DSP manager constructor (38F5E2).
// Zero-initializes dsp_device (+4), dsp_image (+0), and state_ptr (+8), and
// returns this in EAX.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_init_dsp_manager {

struct DspManagerLayout {
    std::uint32_t dsp_image;
    std::uint32_t dsp_device;
    std::uint32_t state_ptr;
};
static_assert(offsetof(DspManagerLayout, dsp_image) == 0u);
static_assert(offsetof(DspManagerLayout, dsp_device) == 4u);
static_assert(offsetof(DspManagerLayout, state_ptr) == 8u);

struct sound_ac97_init_dsp_manager {
    enum class Access : unsigned { dev_w, img_w, state_w };
    enum class Outcome : unsigned { initialized };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t mgr = port.prolog();
        memory.store32(dev_w, mgr + 4u, 0u);
        memory.store32(img_w, mgr, 0u);
        memory.store32(state_w, mgr + 8u, 0u);
        port.finish();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_sound_ac97_init_dsp_manager

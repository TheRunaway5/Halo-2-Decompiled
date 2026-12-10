#pragma once
// Native TU1.5 AC97 DSP manager state pointer getter (38F5EF).
// Returns mgr->state_ptr (+8) in EAX.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_get_dsp_state {

struct DspManagerStateLayout {
    std::uint32_t dsp_image;
    std::uint32_t dsp_device;
    std::uint32_t state_ptr;
};
static_assert(offsetof(DspManagerStateLayout, state_ptr) == 8u);

struct sound_ac97_get_dsp_state {
    enum class Access : unsigned { state_r };
    enum class Outcome : unsigned { loaded };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t mgr = port.entry_mgr();
        (void)memory.load32(state_r, mgr + 8u);
        port.finish();
        return Outcome::loaded;
    }
};

} // namespace halo2::native_sound_ac97_get_dsp_state

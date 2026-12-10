#pragma once
// Native TU1.5 AC97 DSP mix buffer descriptor writer (38F66A).
// Resolves mgr->dsp_image (+0)->ring (+0x10)->base (+0) and writes mix_offset
// at +0x440 and (mix_size_bytes >> 2) at +0x444.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_set_dsp_mix_buffer {

struct DspMixRegBlock {
    std::uint8_t pad000[0x440];
    std::uint32_t mix_offset;
    std::uint32_t mix_size_dwords;
};
static_assert(offsetof(DspMixRegBlock, mix_offset) == 0x440u);
static_assert(offsetof(DspMixRegBlock, mix_size_dwords) == 0x444u);

struct sound_ac97_set_dsp_mix_buffer {
    enum class Access : unsigned {
        img1_r, ring1_r, base1_r, offset_arg_r, mix_off_w,
        img2_r, ring2_r, size_arg_r, base2_r, mix_size_w,
    };
    enum class Outcome : unsigned { configured };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t mgr = port.entry_mgr();
        const std::uint32_t img1 = memory.load32(img1_r, mgr);
        const std::uint32_t ring1 = memory.load32(ring1_r, img1 + 0x10u);
        const std::uint32_t base1 = memory.load32(base1_r, ring1);
        const std::uint32_t off = memory.load32(offset_arg_r, port.esp() + 4u);
        memory.store32(mix_off_w, base1 + 0x440u, off);

        const std::uint32_t img2 = memory.load32(img2_r, mgr);
        const std::uint32_t ring2 = memory.load32(ring2_r, img2 + 0x10u);
        const std::uint32_t sz = memory.load32(size_arg_r, port.esp() + 8u);
        const std::uint32_t base2 = memory.load32(base2_r, ring2);
        const std::uint32_t dwords = port.shr2_eax(sz);
        memory.store32(mix_size_w, base2 + 0x444u, dwords);
        port.finish();
        return Outcome::configured;
    }
};

} // namespace halo2::native_sound_ac97_set_dsp_mix_buffer

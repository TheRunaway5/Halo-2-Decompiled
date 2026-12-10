#pragma once
// Native TU1.5 AC97 DSP scratch buffer descriptor writer (38F692).
// Resolves mgr->dsp_image (+0)->ring (+0x10)->base (+0) and writes offset at
// +0x448, enable flags 1 at +0x460 and +0x468, and (size_bytes >> 2) at +0x44C.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_set_dsp_scratch_buffer {

struct DspScratchRegBlock {
    std::uint8_t pad000[0x448];
    std::uint32_t scratch_offset;
    std::uint32_t scratch_size_dwords;
    std::uint32_t pad450[4];
    std::uint32_t enable_a;
    std::uint32_t pad464;
    std::uint32_t enable_b;
};
static_assert(offsetof(DspScratchRegBlock, scratch_offset) == 0x448u);
static_assert(offsetof(DspScratchRegBlock, scratch_size_dwords) == 0x44cu);
static_assert(offsetof(DspScratchRegBlock, enable_a) == 0x460u);
static_assert(offsetof(DspScratchRegBlock, enable_b) == 0x468u);

struct sound_ac97_set_dsp_scratch_buffer {
    enum class Access : unsigned {
        img1_r, ring1_r, base1_r, offset_arg_r, scratch_off_w,
        img2_r, ring2_r, base2_r, enable_a_w,
        img3_r, ring3_r, base3_r, enable_b_w,
        img4_r, ring4_r, size_arg_r, base4_r, scratch_size_w,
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
        memory.store32(scratch_off_w, base1 + 0x448u, off);

        const std::uint32_t img2 = memory.load32(img2_r, mgr);
        const std::uint32_t ring2 = memory.load32(ring2_r, img2 + 0x10u);
        const std::uint32_t base2 = memory.load32(base2_r, ring2);
        const std::uint32_t one = port.make_one_eax();
        memory.store32(enable_a_w, base2 + 0x460u, one);

        const std::uint32_t img3 = memory.load32(img3_r, mgr);
        const std::uint32_t ring3 = memory.load32(ring3_r, img3 + 0x10u);
        const std::uint32_t base3 = memory.load32(base3_r, ring3);
        memory.store32(enable_b_w, base3 + 0x468u, one);

        const std::uint32_t img4 = memory.load32(img4_r, mgr);
        const std::uint32_t ring4 = memory.load32(ring4_r, img4 + 0x10u);
        const std::uint32_t sz = memory.load32(size_arg_r, port.esp() + 8u);
        const std::uint32_t base4 = memory.load32(base4_r, ring4);
        const std::uint32_t dwords = port.shr2_eax(sz);
        memory.store32(scratch_size_w, base4 + 0x44cu, dwords);
        port.finish();
        return Outcome::configured;
    }
};

} // namespace halo2::native_sound_ac97_set_dsp_scratch_buffer

#pragma once
// Native TU1.5 AC97 GP DSP image loader (38F6F4).
// Allocates a 0x28-byte DSP image object (387A32), constructs (38DD0C) and
// resets (38DD54) it, uploads static code/table segments (0x573860, 0x573B80),
// iterates 6 effect entries via 38F544 uploading each to DSP X-RAM via 38DE59,
// uploads header table (0x57A980), caches state pointer mgr+8, uploads the
// 0x90-byte stack descriptor table to offset 0x400, and commits via 38F5F3.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_load_dsp_image {

struct DspLoaderManagerLayout {
    std::uint32_t dsp_image;
    std::uint32_t dsp_device;
    std::uint32_t state_ptr;
};
static_assert(offsetof(DspLoaderManagerLayout, dsp_image) == 0u);
static_assert(offsetof(DspLoaderManagerLayout, dsp_device) == 4u);
static_assert(offsetof(DspLoaderManagerLayout, state_ptr) == 8u);

inline constexpr std::uint32_t kAllocTag = 0x626f5344u;
inline constexpr std::uint32_t kAllocTarget = 0x387a32u;
inline constexpr std::uint32_t kCtorTarget = 0x38dd0cu;
inline constexpr std::uint32_t kInitTarget = 0x38dd54u;
inline constexpr std::uint32_t kUploadTarget = 0x38de59u;
inline constexpr std::uint32_t kQueryEffectTarget = 0x38f544u;
inline constexpr std::uint32_t kCommitTarget = 0x38f5f3u;
inline constexpr std::uint32_t kStaticSeg0 = 0x573860u;
inline constexpr std::uint32_t kStaticSeg1 = 0x573b80u;
inline constexpr std::uint32_t kStaticHeader = 0x57a980u;
inline constexpr std::uint32_t kGlobalScratchSize = 0x391448u;

struct sound_ac97_load_dsp_image {
    enum class Access : unsigned {
        dev_arg_r, dev_w, img_w,
        img_seg0_r, img_seg1_r, local_ptr_w, local_len_w,
        desc_hdr0_w, desc_hdr1_w,
        loop_len1_r, loop_img_r, loop_ptr_r, loop_len2_r,
        desc_off_w, desc_len_w,
        img_hdr_r, desc_hdr_off_w, desc_hdr_len_w,
        img_state_r, ring_state_r, base_state_r, state_ptr_w,
        clr_38_w, clr_3c_w, clr_44_w, clr_4c_w,
        desc_end_off_w, desc_end_len_w,
        scratch_sz_r,
    };
    enum class Outcome : unsigned { loaded_with_ctor, loaded_after_alloc_null };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t bp = port.prolog_frame();
        const std::uint32_t dev = memory.load32(dev_arg_r, bp + 0x7cu);
        const std::uint32_t mgr = port.prolog_save_and_push_alloc();
        memory.store32(dev_w, mgr + 4u, dev);

        std::uint32_t img = port.call_alloc();
        const bool had_ctor = port.check_alloc_nonnull(img);
        if (had_ctor) {
            img = port.call_ctor(img);
        } else {
            img = port.zero_eax();
        }
        port.prep_init(img);
        memory.store32(img_w, mgr, img);
        port.call_init();

        const std::uint32_t img0 = memory.load32(img_seg0_r, mgr);
        port.call_upload_seg0(img0);

        const std::uint32_t img1 = memory.load32(img_seg1_r, mgr);
        port.prep_upload_seg1(img1);
        memory.store32(local_ptr_w, bp + 0x70u, kStaticSeg1);
        memory.store32(local_len_w, bp + 0x7cu, 0x17fu);
        port.call_upload();

        memory.store32(desc_hdr0_w, bp - 0x20u, 0x24u);
        memory.store32(desc_hdr1_w, bp - 0x1cu, 6u);
        std::uint32_t cursor = port.init_cursor_300();
        std::uint32_t idx = 0u;
        do {
            port.call_query_effect(bp + 0x7cu, bp + 0x70u, idx);
            const std::uint32_t elen = memory.load32(loop_len1_r, bp + 0x7cu);
            const std::uint32_t limg = memory.load32(loop_img_r, mgr);
            port.push_effect_len_bytes(limg, elen);
            const std::uint32_t eptr = memory.load32(loop_ptr_r, bp + 0x70u);
            port.push_effect_ptr_and_off(eptr, cursor);
            port.call_upload_loop();
            const std::uint32_t elen2 = memory.load32(loop_len2_r, bp + 0x7cu);
            memory.store32(desc_off_w, bp - 0x18u + idx * 8u, cursor);
            cursor = port.add_cursor(cursor, elen2);
            memory.store32(desc_len_w, bp - 0x14u + idx * 8u, elen2);
            idx = port.inc_idx(idx);
        } while (port.cmp_idx_below_6(idx));

        const std::uint32_t imgh = memory.load32(img_hdr_r, mgr);
        const std::uint32_t hdr_byte_off = port.prep_upload_hdr(imgh, cursor);
        memory.store32(desc_hdr_off_w, bp + 0x30u, cursor);
        memory.store32(desc_hdr_len_w, bp + 0x34u, 0x18u);
        port.call_upload_hdr();

        const std::uint32_t imgs = memory.load32(img_state_r, mgr);
        const std::uint32_t ring = memory.load32(ring_state_r, imgs + 0x10u);
        const std::uint32_t base = memory.load32(base_state_r, ring);
        const std::uint32_t st_ptr = port.add_state_off(base, hdr_byte_off);
        memory.store32(state_ptr_w, mgr + 8u, st_ptr);

        port.zero_eax();
        memory.store32(clr_38_w, bp + 0x38u, 0u);
        memory.store32(clr_3c_w, bp + 0x3cu, 0u);
        memory.store32(clr_44_w, bp + 0x44u, 0u);
        memory.store32(clr_4c_w, bp + 0x4cu, 0u);

        cursor = port.prep_upload_desc(bp - 0x20u, cursor);
        memory.store32(desc_end_off_w, bp + 0x68u, cursor);
        memory.store32(desc_end_len_w, bp + 0x6cu, 0x2000u);
        port.call_upload_desc();

        const std::uint32_t ssz = memory.load32(scratch_sz_r, kGlobalScratchSize);
        port.call_commit_and_finish(mgr, ssz);
        return had_ctor ? Outcome::loaded_with_ctor : Outcome::loaded_after_alloc_null;
    }
};

} // namespace halo2::native_sound_ac97_load_dsp_image

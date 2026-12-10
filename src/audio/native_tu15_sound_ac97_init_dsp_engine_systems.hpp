#pragma once
// Native TU1.5 AC97 DSP engine initialization (38E2E0).
// Halts GP DSP, allocates and initializes DSP manager (387A32/38F5E2/38F6F4)
// if not yet present, programs GP/EP FIFO and 2 scratch-page table regions,
// configures mix/scratch buffers and Dolby/speaker output state when newly
// initialized, then unmasks and starts the GP DSP.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_init_dsp_engine {

struct DspEngineLayout {
    std::uint32_t pad00[3];
    std::uint32_t dsp_device;
    std::uint32_t dsp_manager;
};
static_assert(offsetof(DspEngineLayout, dsp_device) == 0xcu);
static_assert(offsetof(DspEngineLayout, dsp_manager) == 0x10u);

struct DspOutputStateLayout {
    std::uint32_t header;
    std::uint32_t field04;
    std::uint32_t field08;
    std::uint32_t speaker_mode;
};
static_assert(offsetof(DspOutputStateLayout, field04) == 0x4u);
static_assert(offsetof(DspOutputStateLayout, field08) == 0x8u);
static_assert(offsetof(DspOutputStateLayout, speaker_mode) == 0xcu);

inline constexpr std::uint32_t kAllocTag = 0x626f5344u; // 'DSob'
inline constexpr std::uint32_t kAllocTarget = 0x387a32u;
inline constexpr std::uint32_t kInitMgrTarget = 0x38f5e2u;
inline constexpr std::uint32_t kLoadImageTarget = 0x38f6f4u;
inline constexpr std::uint32_t kSetMixTarget = 0x38f66au;
inline constexpr std::uint32_t kSetScratchTarget = 0x38f692u;
inline constexpr std::uint32_t kWriteDspTarget = 0x38851eu;
inline constexpr std::uint32_t kGetStateTarget = 0x38f5efu;

inline constexpr std::uint32_t kRegGpReset = 0xfe85fffcu;
inline constexpr std::uint32_t kRegScratchBase = 0xfe80204cu;
inline constexpr std::uint32_t kRegGpStatus0 = 0xfe85ff00u;
inline constexpr std::uint32_t kRegGpStatus1 = 0xfe85ff04u;
inline constexpr std::uint32_t kRegScratchLimit = 0xfe8020e0u;
inline constexpr std::uint32_t kRegRegionBase = 0xfe804028u;
inline constexpr std::uint32_t kRegGpIntEnable = 0xfe85ff5cu;
inline constexpr std::uint32_t kRegGpMask0 = 0xfe85ff10u;
inline constexpr std::uint32_t kRegGpMask1 = 0xfe85ff14u;

inline constexpr std::uint32_t kGlobalScratchPhys = 0x391404u;
inline constexpr std::uint32_t kGlobalScratchSize = 0x391378u;
inline constexpr std::uint32_t kGlobalPageTable = 0x391400u;
inline constexpr std::uint32_t kGlobalRegionSizes = 0x390b70u;
inline constexpr std::uint32_t kGlobalScratchRam = 0x391374u;
inline constexpr std::uint32_t kGlobalSpeakerConfig = 0x390be4u;
inline constexpr std::uint32_t kGlobalDspParams = 0x391410u;

struct sound_ac97_init_dsp_engine {
    enum class Access : unsigned {
        gp_halt_w, mgr_check_r, hr_init_w, is_new_w,
        mgr_store_w, hr_alloc_w, dev_for_load_r,
        scratch_phys_r, reg_scratch_base_w, reg_status0_w, reg_status1_w,
        scratch_size_r, reg_scratch_limit_w, page_table_r, local_pt_w,
        local_pidx_w, local_rem_w,
        region_size_test_r, local_lpages_w,
        pidx_for_inner_r, pt_for_inner_r,
        scratch_ram_r, pte_hi_r, pte_hi_w, lpages_inc_r, lpages_inc_w,
        pte_lo_w, region_size_inner_r, lpages_cmp_r,
        pidx_for_reg_r, reg_start_w, region_size_end_r, lpages_for_add_r,
        pidx_add_r, pidx_add_w, reg_end_w, rem_dec_r, rem_dec_w,
        hr_post_r, is_new_post_r,
        mgr_mix_r, mgr_scratch_r, dev_write_r,
        speaker_cfg_r, mgr_state_r,
        state_f04_w, state_f08_w, speaker_cfg2_r, state_mode_w,
        hr_final_r, reg_int_en_w, reg_mask0_w, reg_mask1_w, reg_gp_start_w,
    };
    enum class Outcome : unsigned {
        existing_mgr_zero_regions,
        alloc_failed,
        new_mgr_speaker_skipped_mode2,
        new_mgr_speaker_skipped_bit16,
        new_mgr_speaker_configured_mono,
        new_mgr_speaker_configured_stereo,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t eng = port.prolog();
        const std::uint32_t bp = port.ebp();

        memory.store32(gp_halt_w, kRegGpReset, 1u);
        const std::uint32_t existing_mgr = memory.load32(mgr_check_r, eng + 0x10u);
        const std::uint32_t is_new = port.after_mgr_check(existing_mgr);
        memory.store32(hr_init_w, bp - 0xcu, 0u);
        const bool need_alloc = port.test_is_new(is_new);
        memory.store32(is_new_w, bp - 0x14u, is_new);

        if (need_alloc) {
            const std::uint32_t raw = port.alloc_mgr();
            std::uint32_t mgr = 0u;
            if (port.check_alloc_nonnull(raw)) {
                mgr = port.call_init_mgr(raw);
            } else {
                mgr = port.zero_eax();
            }
            const std::uint32_t hr = port.compute_hr(mgr);
            memory.store32(mgr_store_w, eng + 0x10u, mgr);
            memory.store32(hr_alloc_w, bp - 0xcu, hr);
            if (!port.hr_is_negative()) {
                const std::uint32_t dev = memory.load32(dev_for_load_r, eng + 0xcu);
                port.call_load_image(mgr, dev);
            }
        }

        const std::uint32_t phys = memory.load32(scratch_phys_r, kGlobalScratchPhys);
        memory.store32(reg_scratch_base_w, kRegScratchBase, phys);
        memory.store32(reg_status0_w, kRegGpStatus0, 0u);
        memory.store32(reg_status1_w, kRegGpStatus1, 0u);
        const std::uint32_t ssz = memory.load32(scratch_size_r, kGlobalScratchSize);
        memory.store32(reg_scratch_limit_w, kRegScratchLimit, port.compute_scratch_limit(ssz));
        const std::uint32_t pt = memory.load32(page_table_r, kGlobalPageTable);
        memory.store32(local_pt_w, bp - 0x18u, pt);
        memory.store32(local_pidx_w, bp - 8u, 0u);
        port.setup_region_loop();
        memory.store32(local_rem_w, bp - 0x10u, 2u);

        std::uint32_t reg_ptr = kRegRegionBase;
        std::uint32_t sz_ptr = kGlobalRegionSizes;
        for (;;) {
            const std::uint32_t rsize = memory.load32(region_size_test_r, sz_ptr);
            const bool has_pages = port.test_region_pages(rsize);
            memory.store32(local_lpages_w, bp - 4u, port.ebx_val());
            if (has_pages) {
                const std::uint32_t pidx = memory.load32(pidx_for_inner_r, bp - 8u);
                const std::uint32_t pt_base = memory.load32(pt_for_inner_r, bp - 0x18u);
                std::uint32_t off = port.inner_init_off(pidx);
                std::uint32_t pte = port.inner_init_pte(pt_base, pidx);
                for (;;) {
                    const std::uint32_t ram = memory.load32(scratch_ram_r, kGlobalScratchRam);
                    const std::uint32_t hi = memory.load32(pte_hi_r, pte + 4u);
                    memory.store32(pte_hi_w, pte + 4u, port.zero_with_and(hi));
                    const std::uint32_t pte_addr = port.add_ram_off(ram, off);
                    const std::uint32_t lp = memory.load32(lpages_inc_r, bp - 4u);
                    memory.store32(lpages_inc_w, bp - 4u, port.inc32(lp));
                    memory.store32(pte_lo_w, pte, pte_addr);
                    const std::uint32_t rsz = memory.load32(region_size_inner_r, sz_ptr);
                    const std::uint32_t limit_pages = port.shr12_ebx(rsz);
                    off = port.advance_off(off);
                    pte = port.advance_pte(pte);
                    const std::uint32_t cur_lp = memory.load32(lpages_cmp_r, bp - 4u);
                    if (!port.cmp_below(cur_lp, limit_pages)) break;
                }
                port.clear_ebx();
            }
            const std::uint32_t pidx2 = memory.load32(pidx_for_reg_r, bp - 8u);
            const std::uint32_t base_off = port.shl12_eax(pidx2);
            memory.store32(reg_start_w, reg_ptr - 4u, base_off);
            const std::uint32_t rsz_end = memory.load32(region_size_end_r, sz_ptr);
            const std::uint32_t end_off = port.add_end_off(rsz_end, base_off);
            const std::uint32_t lpages = memory.load32(lpages_for_add_r, bp - 4u);
            const std::uint32_t old_pidx = memory.load32(pidx_add_r, bp - 8u);
            memory.store32(pidx_add_w, bp - 8u, port.add_pidx(old_pidx, lpages));
            memory.store32(reg_end_w, reg_ptr, end_off);
            sz_ptr = port.advance_sz_ptr(sz_ptr);
            reg_ptr = port.advance_reg_ptr(reg_ptr);
            const std::uint32_t rem = memory.load32(rem_dec_r, bp - 0x10u);
            const std::uint32_t new_rem = port.dec32(rem);
            memory.store32(rem_dec_w, bp - 0x10u, new_rem);
            if (port.zf()) break;
        }

        Outcome outcome = Outcome::existing_mgr_zero_regions;
        const std::uint32_t hr_post = memory.load32(hr_post_r, bp - 0xcu);
        if (port.check_hr_negative(hr_post)) {
            outcome = Outcome::alloc_failed;
        } else {
            const std::uint32_t new_post = memory.load32(is_new_post_r, bp - 0x14u);
            if (port.check_nonzero_ebx(new_post)) {
                const std::uint32_t mgr1 = memory.load32(mgr_mix_r, eng + 0x10u);
                port.call_set_mix(mgr1);
                const std::uint32_t mgr2 = memory.load32(mgr_scratch_r, eng + 0x10u);
                port.call_set_scratch(mgr2);
                const std::uint32_t dev2 = memory.load32(dev_write_r, eng + 0xcu);
                port.call_write_dsp(dev2);

                const std::uint32_t cfg = memory.load32(speaker_cfg_r, kGlobalSpeakerConfig);
                if (port.speaker_is_mode2(cfg)) {
                    outcome = Outcome::new_mgr_speaker_skipped_mode2;
                } else if (port.speaker_has_bit16(cfg)) {
                    outcome = Outcome::new_mgr_speaker_skipped_bit16;
                } else {
                    const std::uint32_t mgr3 = memory.load32(mgr_state_r, eng + 0x10u);
                    const std::uint32_t st = port.call_get_state(mgr3);
                    memory.store32(state_f04_w, st + 4u, port.ebx_val());
                    memory.store32(state_f08_w, st + 8u, port.ebx_val());
                    const std::uint32_t cfg2 = memory.load32(speaker_cfg2_r, kGlobalSpeakerConfig);
                    const std::uint32_t mode = port.compute_speaker_mode(cfg2);
                    memory.store32(state_mode_w, st + 0xcu, mode);
                    outcome = (mode == 1u) ? Outcome::new_mgr_speaker_configured_mono : Outcome::new_mgr_speaker_configured_stereo;
                }
            }
        }

        (void)memory.load32(hr_final_r, bp - 0xcu);
        memory.store32(reg_int_en_w, kRegGpIntEnable, port.ebx_val());
        port.pop_edi();
        memory.store32(reg_mask0_w, kRegGpMask0, 1u);
        port.pop_esi();
        memory.store32(reg_mask1_w, kRegGpMask1, 0xffffffffu);
        memory.store32(reg_gp_start_w, kRegGpReset, 3u);
        port.finish();
        return outcome;
    }
};

} // namespace halo2::native_sound_ac97_init_dsp_engine

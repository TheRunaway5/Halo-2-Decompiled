#pragma once
// Native TU1.5 sound hardware startup initializer (224EC0).
// Allocates and zero-initializes the 0x2AD8-byte SoundHwState block at
// 0x52D674, initializes DirectSound caps/distance/rolloff/speakers/headroom,
// loads the DSP image (1972C0), sets listener defaults (2271A0), allocates
// mix state (12EB50), initializes voice pools (225EF0), mixbin entries
// (227480), DSP mixbins (1973E0), 3D reverb/submix streams, COM mixer hook
// (0x48B8A0), two silence buffers (227EA0), and default gain scalars, tearing
// down via 2254F0 on any failure.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_startup_initialize_hardware {

inline constexpr std::uint32_t kArenaBasePtrAddr = 0x51db00u;
inline constexpr std::uint32_t kArenaOffsetAddr = 0x51db04u;
inline constexpr std::uint32_t kArenaNameAddr = 0x51db08u;
inline constexpr std::uint32_t kSoundHwStatePtrAddr = 0x52d674u;
inline constexpr std::uint32_t kListenerPosPtrAddr = 0x474d08u;
inline constexpr std::uint32_t kListenerFwdPtrAddr = 0x474d10u;
inline constexpr std::uint32_t kPoolStat0Addr = 0x48b8ecu;
inline constexpr std::uint32_t kPoolStat1Addr = 0x48b8f8u;
inline constexpr std::uint32_t kPoolStat2Addr = 0x48b8fcu;
inline constexpr std::uint32_t kMixerHookObjAddr = 0x48b8a0u;
inline constexpr std::uint32_t kMixerConfigAddr = 0x47c77cu;
inline constexpr std::uint32_t kDefaultGainFloatAddr = 0x46a0d0u;

inline constexpr std::uint32_t kStackFrameSize = 0x80u;
inline constexpr std::uint32_t kHwStateSize = 0x2ad8u;
inline constexpr std::uint32_t kHwStateDwords = 0xab6u;
inline constexpr std::uint32_t kAlignPad = 0x3u;
inline constexpr std::uint32_t kAlignMask = 0xfffffffcu;
inline constexpr std::uint32_t kLogTag = 0x4u;
inline constexpr std::uint32_t kDistanceFactorBits = 0x4043126fu;
inline constexpr std::uint32_t kListenerDwords = 0xeu;
inline constexpr std::uint32_t kArgConfigOff = 0x94u;
inline constexpr std::uint32_t kSuccessFlagOff = 0x13u;
inline constexpr std::uint32_t kStackPopBytes = 4u;

inline constexpr std::uint32_t kLogAllocTarget = 0x166a80u;
inline constexpr std::uint32_t kCreateDsoundTarget = 0x387877u;
inline constexpr std::uint32_t kGetCapsTarget = 0x38568eu;
inline constexpr std::uint32_t kSetDistFactorTarget = 0x3875e6u;
inline constexpr std::uint32_t kSetRolloffTarget = 0x3876adu;
inline constexpr std::uint32_t kGetSpeakerCfgTarget = 0x3856aau;
inline constexpr std::uint32_t kSetHeadroomTarget = 0x385717u;
inline constexpr std::uint32_t kSetI3dl2Target = 0x38760au;
inline constexpr std::uint32_t kCommitDeferredTarget = 0x38403bu;
inline constexpr std::uint32_t kLoadDspImageTarget = 0x1972c0u;
inline constexpr std::uint32_t kSetListenerTarget = 0x2271a0u;
inline constexpr std::uint32_t kAllocMixStateTarget = 0x12eb50u;
inline constexpr std::uint32_t kInitVoiceTarget = 0x225ef0u;
inline constexpr std::uint32_t kInitMixbinTarget = 0x227480u;
inline constexpr std::uint32_t kBindDspMixbinsTarget = 0x1973e0u;
inline constexpr std::uint32_t kCreateBufTarget = 0x38759eu;
inline constexpr std::uint32_t kPlayBufTarget = 0x3857bfu;
inline constexpr std::uint32_t kSetMinDistTarget = 0x386700u;
inline constexpr std::uint32_t kSetMaxDistTarget = 0x386724u;
inline constexpr std::uint32_t kSetVolTarget = 0x38574fu;
inline constexpr std::uint32_t kSetMixbinsTarget = 0x3866c4u;
inline constexpr std::uint32_t kAllocSilenceTarget = 0x227ea0u;
inline constexpr std::uint32_t kShutdownHwTarget = 0x2254f0u;

struct SoundStartupConfig {
    std::int16_t pool_counts[3];
    std::byte pad0[0x6];
    std::int16_t mixbin_count;
};
static_assert(offsetof(SoundStartupConfig, pool_counts) == 0x0u);
static_assert(offsetof(SoundStartupConfig, mixbin_count) == 0xcu);

struct SoundHwState {
    std::uint8_t initialized;
    std::uint8_t surround_enabled;
    std::byte pad0[0x2];
    std::int16_t voice_count;
    std::int16_t mixbin_count;
    std::int16_t mixbin_initial_count;
    std::byte pad1[0x1a02];
    std::int16_t pool_start[3];
    std::int16_t pool_end[3];
    std::byte pad2[0xff4];
    std::uint32_t env_params[16];
    std::uint32_t reverb_mixbin_ids[3];
    std::uint32_t reverb_pri_bufs[3];
    std::uint32_t reverb_sec_bufs[3];
    std::uint32_t submix_bufs[8];
    std::uint32_t silence_bufs[2];
    std::uint32_t silence_tags[2];
    std::uint32_t caps_block[4];
    std::uint32_t dsound_ptr;
    std::uint32_t mixer_hook_ptr;
    std::uint32_t pad3;
    std::uint32_t gain_scalars[4];
    std::uint32_t sample_rate_hz;
    std::uint32_t zero_scalar;
    std::uint32_t tail_pad;
};
static_assert(offsetof(SoundHwState, initialized) == 0x0u);
static_assert(offsetof(SoundHwState, surround_enabled) == 0x1u);
static_assert(offsetof(SoundHwState, voice_count) == 0x4u);
static_assert(offsetof(SoundHwState, mixbin_count) == 0x6u);
static_assert(offsetof(SoundHwState, mixbin_initial_count) == 0x8u);
static_assert(offsetof(SoundHwState, pool_start) == 0x1a0cu);
static_assert(offsetof(SoundHwState, pool_end) == 0x1a12u);
static_assert(offsetof(SoundHwState, env_params) == 0x2a0cu);
static_assert(offsetof(SoundHwState, reverb_mixbin_ids) == 0x2a4cu);
static_assert(offsetof(SoundHwState, reverb_pri_bufs) == 0x2a58u);
static_assert(offsetof(SoundHwState, reverb_sec_bufs) == 0x2a64u);
static_assert(offsetof(SoundHwState, submix_bufs) == 0x2a70u);
static_assert(offsetof(SoundHwState, silence_bufs) == 0x2a90u);
static_assert(offsetof(SoundHwState, silence_tags) == 0x2a98u);
static_assert(offsetof(SoundHwState, caps_block) == 0x2aa0u);
static_assert(offsetof(SoundHwState, dsound_ptr) == 0x2ab0u);
static_assert(offsetof(SoundHwState, mixer_hook_ptr) == 0x2ab4u);
static_assert(offsetof(SoundHwState, gain_scalars) == 0x2abcu);
static_assert(offsetof(SoundHwState, sample_rate_hz) == 0x2accu);
static_assert(offsetof(SoundHwState, zero_scalar) == 0x2ad0u);
static_assert(sizeof(SoundHwState) == kHwStateSize);

struct sound_startup_initialize_hardware {
    enum class Access : unsigned {
        arena_offset_read,
        arena_base_read,
        delta_slot_write,
        arena_offset_write,
        hw_zero_dword_write,
        hw_state_ptr_write,
        hw_init_clear_write,
        hw_caps_read,
        ds_caps_read,
        hw_dist_read,
        ds_dist_read,
        hw_roll_read,
        ds_roll_read,
        hw_spk_read,
        ds_spk_read,
        spk_cfg_stack_read,
        hw_surround_read,
        hw_surround_write,
        hw_headroom_read,
        ds_headroom_read,
        hw_i3dl2_read,
        ds_i3dl2_read,
        hw_dsp_read,
        ds_dsp_read,
        listener_pos_ptr_read,
        listener_zero_dword_write,
        lpos_0_read,
        lpos_1_read,
        lpos_2_read,
        lpos_0_write,
        listener_fwd_ptr_read,
        lpos_1_write,
        lfwd_0_read,
        lpos_2_write,
        lfwd_1_read,
        lfwd_2_read,
        lfwd_0_write,
        lfwd_1_write,
        lfwd_2_write,
        success_init_write,
        arg_cfg_read,
        hw_pool_init_read,
        pool_stat0_write,
        pool_stat2_write,
        pool_stat1_write,
        pool_start_delta_write,
        pool_end_delta_write,
        pool_start_delta_reload_read,
        pool_vc_start_read,
        pool_start_write,
        pool_cnt_add_read,
        pool_vc_rmw_read,
        pool_vc_rmw_write,
        pool_base_idx_write,
        pool_cnt_loop_read,
        pool_base_idx_read,
        hw_after_voice_read,
        success_voice_set1_write,
        success_voice_set0_write,
        success_voice_read,
        pool_vc_end_read,
        pool_end_delta_read,
        pool_end_write,
        arg_cfg_mb_read,
        cfg_mb_count_read,
        hw_mb_count_write,
        hw_mb_init_count_write,
        success_mb_reload_read,
        arg_cfg_mb_loop_read,
        cfg_mb_count_loop_read,
        hw_after_mb_read,
        success_mb_set1_write,
        success_mb_set0_write,
        success_mb_read,
        ds_bind_dsp_read,
        hw_reverb_read,
        env_2a0c_write,
        env_2a10_write,
        env_2a14_write,
        env_2a18_write,
        env_2a1c_write,
        env_2a20_write,
        env_2a24_write,
        env_2a38_write,
        reverb_id0_write,
        reverb_id1_write,
        reverb_id2_write,
        reverb_id_loop_read,
        rpri_desc_0_write,
        rpri_desc_4_write,
        rpri_desc_8_write,
        rpri_desc_c_write,
        rpri_desc_10_write,
        ds_rpri_read,
        rpri_desc_14_write,
        rpri_desc_size_write,
        rpri_desc_flags_write,
        rpri_desc_id_write,
        rpri_buf_play_read,
        hw_rsec_read,
        rsec_desc_0_write,
        rsec_desc_4_write,
        rsec_desc_8_write,
        rsec_desc_c_write,
        rsec_desc_10_write,
        rsec_desc_14_write,
        ds_rsec_read,
        rsec_desc_size_write,
        rsec_desc_flags_write,
        rsec_desc_id_write,
        rsec_buf_mindist_read,
        rsec_buf_maxdist_read,
        rsec_buf_play_read,
        hw_reverb_next_read,
        mixer_hook_old_read,
        mixer_hook_old_vtbl_read,
        mixer_hook_old_rel_read,
        hw_after_old_rel_read,
        hw_surround_hook0_read,
        mixer_hook_ptr_write,
        mixer_hook_new_vtbl_read,
        mixer_hook_new_fn0_read,
        hw_after_fn0_read,
        mixer_hook_ptr_reload_read,
        hw_surround_hook2_read,
        mixer_hook_vtbl2_read,
        mixer_hook_fn8_read,
        submix_id0_write,
        submix_id1_write,
        submix_id2_write,
        submix_id3_write,
        submix_id4_write,
        submix_id5_write,
        submix_id6_write,
        submix_id7_write,
        submix_tgt0_write,
        submix_tgt1_write,
        submix_tgt2_write,
        submix_tgt3_write,
        hw_submix_read,
        submix_id_stack_read,
        sm_desc_0_write,
        sm_desc_4_write,
        sm_desc_8_write,
        sm_desc_c_write,
        sm_desc_10_write,
        sm_desc_14_write,
        sm_desc_size_write,
        sm_desc_flags_write,
        sm_desc_id_write,
        ds_submix_read,
        sm_buf_vol_read,
        sm_tgt_stack_read,
        sm_mb_id_write,
        sm_mb_vol_write,
        sm_mb_ptr_write,
        sm_mb_cnt_write,
        sm_buf_mix_read,
        sm_buf_play_read,
        hw_silence_init_read,
        hw_silence_loop_read,
        silence_tag_write,
        default_gain_float_read,
        success_final_read,
        gain_0_write,
        gain_1_write,
        gain_2_write,
        gain_3_write,
        sample_rate_write,
        zero_scalar_write,
        hw_init_set1_write,
        success_fail_reload_read,
    };

    enum class Outcome : unsigned {
        early_dsound_failed,
        dsp_load_failed,
        substep_failed_shutdown,
        initialized_ok,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.sub_frame(kStackFrameSize);
        const std::uint32_t cur_off = memory.load32(Access::arena_offset_read, kArenaOffsetAddr);
        const std::uint32_t base = memory.load32(Access::arena_base_read, kArenaBasePtrAddr);
        const auto alloc = abi.push_saved_and_compute_alloc(base, cur_off, kAlignPad, kAlignMask, kHwStateSize);
        memory.store32(Access::delta_slot_write, abi.esp_val() + 0x14u, alloc.delta);
        abi.prepare_log_call(kArenaNameAddr, kLogTag);
        memory.store32(Access::arena_offset_write, kArenaOffsetAddr, alloc.new_off);
        abi.call_log_alloc(kLogAllocTarget);

        abi.prepare_hw_zero_fill(alloc.aligned_ptr, kHwStateDwords);
        for (std::uint32_t i = 0u; i < kHwStateDwords; ++i) {
            memory.store32(Access::hw_zero_dword_write, abi.edi_val(), 0u);
            abi.step_stosd();
        }
        abi.zero_ebp();
        memory.store32(Access::hw_state_ptr_write, kSoundHwStatePtrAddr, alloc.aligned_ptr);
        memory.store8(Access::hw_init_clear_write, alloc.aligned_ptr + offsetof(SoundHwState, initialized), 0u);
        if (!abi.call_create_dsound(alloc.aligned_ptr, offsetof(SoundHwState, dsound_ptr), kCreateDsoundTarget)) {
            abi.call_shutdown_and_finish(kShutdownHwTarget, kStackFrameSize, kStackPopBytes);
            return Outcome::early_dsound_failed;
        }
        const std::uint32_t hw1 = memory.load32(Access::hw_caps_read, kSoundHwStatePtrAddr);
        const std::uint32_t ds1 = memory.load32(Access::ds_caps_read, hw1 + offsetof(SoundHwState, dsound_ptr));
        if (!abi.call_get_caps(hw1 + offsetof(SoundHwState, caps_block), ds1, kGetCapsTarget)) {
            abi.call_shutdown_and_finish(kShutdownHwTarget, kStackFrameSize, kStackPopBytes);
            return Outcome::early_dsound_failed;
        }
        const std::uint32_t hw2 = memory.load32(Access::hw_dist_read, kSoundHwStatePtrAddr);
        const std::uint32_t ds2 = memory.load32(Access::ds_dist_read, hw2 + offsetof(SoundHwState, dsound_ptr));
        if (!abi.call_set_dist_factor(ds2, kDistanceFactorBits, kSetDistFactorTarget)) {
            abi.call_shutdown_and_finish(kShutdownHwTarget, kStackFrameSize, kStackPopBytes);
            return Outcome::early_dsound_failed;
        }
        const std::uint32_t hw3 = memory.load32(Access::hw_roll_read, kSoundHwStatePtrAddr);
        const std::uint32_t ds3 = memory.load32(Access::ds_roll_read, hw3 + offsetof(SoundHwState, dsound_ptr));
        if (!abi.call_set_rolloff(ds3, kSetRolloffTarget)) {
            abi.call_shutdown_and_finish(kShutdownHwTarget, kStackFrameSize, kStackPopBytes);
            return Outcome::early_dsound_failed;
        }
        const std::uint32_t hw4 = memory.load32(Access::hw_spk_read, kSoundHwStatePtrAddr);
        const std::uint32_t ds4 = memory.load32(Access::ds_spk_read, hw4 + offsetof(SoundHwState, dsound_ptr));
        if (!abi.call_get_speaker_cfg(ds4, kGetSpeakerCfgTarget)) {
            abi.call_shutdown_and_finish(kShutdownHwTarget, kStackFrameSize, kStackPopBytes);
            return Outcome::early_dsound_failed;
        }

        const std::uint32_t spk = memory.load32(Access::spk_cfg_stack_read, abi.esp_val() + 0x14u);
        const std::uint8_t sur = abi.decode_surround(spk);
        const std::uint32_t hw5 = memory.load32(Access::hw_surround_read, kSoundHwStatePtrAddr);
        memory.store8(Access::hw_surround_write, hw5 + offsetof(SoundHwState, surround_enabled), sur);

        abi.init_headroom_loop();
        for (;;) {
            const std::uint32_t hw_h = memory.load32(Access::hw_headroom_read, kSoundHwStatePtrAddr);
            const std::uint32_t ds_h = memory.load32(Access::ds_headroom_read, hw_h + offsetof(SoundHwState, dsound_ptr));
            if (!abi.call_set_headroom_step(ds_h, kSetHeadroomTarget)) break;
        }
        const std::uint32_t hw6 = memory.load32(Access::hw_i3dl2_read, kSoundHwStatePtrAddr);
        const std::uint32_t ds6 = memory.load32(Access::ds_i3dl2_read, hw6 + offsetof(SoundHwState, dsound_ptr));
        abi.call_i3dl2_and_commit(ds6, kSetI3dl2Target, kCommitDeferredTarget);

        const std::uint32_t hw7 = memory.load32(Access::hw_dsp_read, kSoundHwStatePtrAddr);
        const std::uint32_t ds7 = memory.load32(Access::ds_dsp_read, hw7 + offsetof(SoundHwState, dsound_ptr));
        if (!abi.call_load_dsp_image(ds7, kLoadDspImageTarget)) {
            abi.call_shutdown_and_finish(kShutdownHwTarget, kStackFrameSize, kStackPopBytes);
            return Outcome::dsp_load_failed;
        }

        const std::uint32_t lpos_ptr = memory.load32(Access::listener_pos_ptr_read, kListenerPosPtrAddr);
        abi.prepare_listener_zero_fill(kListenerDwords);
        for (std::uint32_t i = 0u; i < kListenerDwords; ++i) {
            memory.store32(Access::listener_zero_dword_write, abi.edi_val(), 0u);
            abi.step_stosd();
        }
        const std::uint32_t p0 = memory.load32(Access::lpos_0_read, lpos_ptr + 0x0u);
        const std::uint32_t p1 = memory.load32(Access::lpos_1_read, lpos_ptr + 0x4u);
        const std::uint32_t p2 = memory.load32(Access::lpos_2_read, lpos_ptr + 0x8u);
        memory.store32(Access::lpos_0_write, abi.esp_val() + 0x64u, p0);
        const std::uint32_t lfwd_ptr = memory.load32(Access::listener_fwd_ptr_read, kListenerFwdPtrAddr);
        memory.store32(Access::lpos_1_write, abi.esp_val() + 0x68u, p1);
        const std::uint32_t f0 = memory.load32(Access::lfwd_0_read, lfwd_ptr + 0x0u);
        memory.store32(Access::lpos_2_write, abi.esp_val() + 0x6cu, p2);
        const std::uint32_t f1 = memory.load32(Access::lfwd_1_read, lfwd_ptr + 0x4u);
        const std::uint32_t f2 = memory.load32(Access::lfwd_2_read, lfwd_ptr + 0x8u);
        memory.store32(Access::lfwd_0_write, abi.esp_val() + 0x70u, f0);
        abi.push_listener_ptr();
        memory.store32(Access::lfwd_1_write, abi.esp_val() + 0x78u, f1);
        memory.store32(Access::lfwd_2_write, abi.esp_val() + 0x7cu, f2);
        abi.call_set_listener(kSetListenerTarget);

        abi.set_bl_one();
        memory.store8(Access::success_init_write, abi.esp_val() + kSuccessFlagOff, 1u);
        abi.call_alloc_mix_state(kAllocMixStateTarget);

        std::uint32_t cfg_cursor = memory.load32(Access::arg_cfg_read, abi.esp_val() + kArgConfigOff);
        const auto deltas = abi.compute_pool_deltas(cfg_cursor, offsetof(SoundHwState, pool_start), offsetof(SoundHwState, pool_end));
        memory.store32(Access::pool_end_delta_write, abi.esp_val() + 0x20u, deltas.end_delta);
        std::uint32_t hw_cur = memory.load32(Access::hw_pool_init_read, kSoundHwStatePtrAddr);
        memory.store32(Access::pool_stat0_write, kPoolStat0Addr, 0u);
        memory.store32(Access::pool_stat2_write, kPoolStat2Addr, 0u);
        memory.store32(Access::pool_stat1_write, kPoolStat1Addr, 0x10000u);
        memory.store32(Access::pool_start_delta_write, abi.esp_val() + 0x14u, deltas.start_delta);

        std::uint32_t start_delta_cur = deltas.start_delta;
        for (std::uint32_t pool_iter = 0u;; ++pool_iter) {
            if (pool_iter != 0u) {
                start_delta_cur = memory.load32(Access::pool_start_delta_reload_read, abi.esp_val() + 0x14u);
            }
            const std::uint16_t vc0 = memory.load16(Access::pool_vc_start_read, hw_cur + offsetof(SoundHwState, voice_count));
            const std::uint32_t start_off = abi.prep_pool_start_store(start_delta_cur, cfg_cursor, vc0);
            memory.store16(Access::pool_start_write, hw_cur + start_off, vc0);
            const std::uint16_t pcnt = memory.load16(Access::pool_cnt_add_read, cfg_cursor);
            const std::uint16_t vc_old = memory.load16(Access::pool_vc_rmw_read, hw_cur + offsetof(SoundHwState, voice_count));
            const std::uint16_t vc_new = abi.add16(vc_old, pcnt);
            memory.store16(Access::pool_vc_rmw_write, hw_cur + offsetof(SoundHwState, voice_count), vc_new);
            memory.store32(Access::pool_base_idx_write, abi.esp_val() + 0x18u, abi.edi_val());
            if (abi.zero_edi_and_test_bl()) {
                for (;;) {
                    const std::uint16_t lim16 = memory.load16(Access::pool_cnt_loop_read, cfg_cursor);
                    if (!abi.check_edi_lt_sext16(lim16)) break;
                    if (abi.test_bl()) {
                        const std::uint32_t base_idx = memory.load32(Access::pool_base_idx_read, abi.esp_val() + 0x18u);
                        const bool ok_v = abi.call_init_voice(base_idx, kInitVoiceTarget);
                        hw_cur = memory.load32(Access::hw_after_voice_read, kSoundHwStatePtrAddr);
                        memory.store8(Access::success_voice_set1_write, abi.esp_val() + kSuccessFlagOff, 1u);
                        if (!ok_v) {
                            memory.store8(Access::success_voice_set0_write, abi.esp_val() + kSuccessFlagOff, 0u);
                        }
                    } else {
                        memory.store8(Access::success_voice_set0_write, abi.esp_val() + kSuccessFlagOff, 0u);
                    }
                    const std::uint8_t cur_ok = memory.load8(Access::success_voice_read, abi.esp_val() + kSuccessFlagOff);
                    if (!abi.inc_edi_and_continue_bl(cur_ok)) break;
                }
            }
            const std::uint16_t vc_end = memory.load16(Access::pool_vc_end_read, hw_cur + offsetof(SoundHwState, voice_count));
            const std::uint32_t end_delta = memory.load32(Access::pool_end_delta_read, abi.esp_val() + 0x20u);
            const auto end_step = abi.advance_pool_loop(vc_end, end_delta, cfg_cursor);
            memory.store16(Access::pool_end_write, hw_cur + end_step.end_off, end_step.end_val);
            if (!end_step.more) break;
        }

        const std::uint32_t cfg_mb = memory.load32(Access::arg_cfg_mb_read, abi.esp_val() + kArgConfigOff);
        const std::uint16_t mb_cnt0 = memory.load16(Access::cfg_mb_count_read, cfg_mb + offsetof(SoundStartupConfig, mixbin_count));
        const bool run_mb = abi.zero_esi_and_test_bl();
        memory.store16(Access::hw_mb_count_write, hw_cur + offsetof(SoundHwState, mixbin_count), mb_cnt0);
        memory.store16(Access::hw_mb_init_count_write, hw_cur + offsetof(SoundHwState, mixbin_initial_count), mb_cnt0);
        if (run_mb) {
            for (std::uint32_t mb_iter = 0u;; ++mb_iter) {
                if (mb_iter != 0u) {
                    const std::uint8_t reloaded = memory.load8(Access::success_mb_reload_read, abi.esp_val() + kSuccessFlagOff);
                    (void)reloaded;
                }
                const std::uint32_t cfg_l = memory.load32(Access::arg_cfg_mb_loop_read, abi.esp_val() + kArgConfigOff);
                const std::uint16_t lim_mb = memory.load16(Access::cfg_mb_count_loop_read, cfg_l + offsetof(SoundStartupConfig, mixbin_count));
                if (!abi.check_esi_lt_sext16(lim_mb)) break;
                if (abi.test_bl()) {
                    const bool ok_m = abi.call_init_mixbin(kInitMixbinTarget);
                    hw_cur = memory.load32(Access::hw_after_mb_read, kSoundHwStatePtrAddr);
                    memory.store8(Access::success_mb_set1_write, abi.esp_val() + kSuccessFlagOff, 1u);
                    if (!ok_m) {
                        memory.store8(Access::success_mb_set0_write, abi.esp_val() + kSuccessFlagOff, 0u);
                    }
                } else {
                    memory.store8(Access::success_mb_set0_write, abi.esp_val() + kSuccessFlagOff, 0u);
                }
                const std::uint8_t cur_ok = memory.load8(Access::success_mb_read, abi.esp_val() + kSuccessFlagOff);
                if (!abi.inc_esi_and_continue(cur_ok)) break;
            }
        }

        const std::uint32_t ds_bind = memory.load32(Access::ds_bind_dsp_read, hw_cur + offsetof(SoundHwState, dsound_ptr));
        abi.call_bind_dsp_mixbins(ds_bind, kBindDspMixbinsTarget);

        std::uint32_t hw_rev = memory.load32(Access::hw_reverb_read, kSoundHwStatePtrAddr);
        abi.prep_reverb_consts();
        memory.store32(Access::env_2a0c_write, hw_rev + 0x2a0cu, 0u);
        memory.store32(Access::env_2a10_write, hw_rev + 0x2a10u, 0xc0c0a8c1u);
        memory.store32(Access::env_2a14_write, hw_rev + 0x2a14u, 0u);
        memory.store32(Access::env_2a18_write, hw_rev + 0x2a18u, 0xc0c0a8c1u);
        memory.store32(Access::env_2a1c_write, hw_rev + 0x2a1cu, 0xc0c0a8c1u);
        memory.store32(Access::env_2a20_write, hw_rev + 0x2a20u, 0xc0400000u);
        memory.store32(Access::env_2a24_write, hw_rev + 0x2a24u, 0xc0c0a8c1u);
        memory.store32(Access::env_2a38_write, hw_rev + 0x2a38u, 0xc0c0a8c1u);
        memory.store32(Access::reverb_id0_write, hw_rev + 0x2a4cu, 0x17u);
        memory.store32(Access::reverb_id1_write, hw_rev + 0x2a50u, 0x18u);
        memory.store32(Access::reverb_id2_write, hw_rev + 0x2a54u, 0x19u);

        std::uint32_t rev_off = abi.init_reverb_loop();
        for (;;) {
            const std::uint32_t rid = memory.load32(Access::reverb_id_loop_read, hw_rev + rev_off - 0x18u);
            abi.zero_edx();
            memory.store32(Access::rpri_desc_0_write, abi.esp_val() + 0x28u, 0u);
            memory.store32(Access::rpri_desc_4_write, abi.esp_val() + 0x2cu, 0u);
            memory.store32(Access::rpri_desc_8_write, abi.esp_val() + 0x30u, 0u);
            memory.store32(Access::rpri_desc_c_write, abi.esp_val() + 0x34u, 0u);
            memory.store32(Access::rpri_desc_10_write, abi.esp_val() + 0x38u, 0u);
            const auto rptrs = abi.prep_rpri_args(hw_rev, rev_off);
            const std::uint32_t ds_r = memory.load32(Access::ds_rpri_read, hw_rev + offsetof(SoundHwState, dsound_ptr));
            abi.push_rpri_desc_ptr();
            memory.store32(Access::rpri_desc_14_write, abi.esp_val() + 0x48u, 0u);
            abi.push_rpri_ds(ds_r);
            memory.store32(Access::rpri_desc_size_write, abi.esp_val() + 0x38u, 0x18u);
            memory.store32(Access::rpri_desc_flags_write, abi.esp_val() + 0x3cu, 0x100000u);
            memory.store32(Access::rpri_desc_id_write, abi.esp_val() + 0x4cu, rid);
            if (abi.call_create_rpri(kCreateBufTarget)) {
                const std::uint32_t b = memory.load32(Access::rpri_buf_play_read, rptrs.pri_slot);
                abi.call_play_rpri(b, kPlayBufTarget);
            }
            const std::uint32_t hw_rs = memory.load32(Access::hw_rsec_read, kSoundHwStatePtrAddr);
            abi.zero_eax();
            memory.store32(Access::rsec_desc_0_write, abi.esp_val() + 0x40u, 0u);
            memory.store32(Access::rsec_desc_4_write, abi.esp_val() + 0x44u, 0u);
            memory.store32(Access::rsec_desc_8_write, abi.esp_val() + 0x48u, 0u);
            memory.store32(Access::rsec_desc_c_write, abi.esp_val() + 0x4cu, 0u);
            abi.push0_rsec();
            memory.store32(Access::rsec_desc_10_write, abi.esp_val() + 0x54u, 0u);
            abi.push_rsec_slot(rptrs.sec_slot);
            memory.store32(Access::rsec_desc_14_write, abi.esp_val() + 0x5cu, 0u);
            const std::uint32_t ds_rs = memory.load32(Access::ds_rsec_read, hw_rs + offsetof(SoundHwState, dsound_ptr));
            abi.push_rsec_desc_and_ds(ds_rs);
            memory.store32(Access::rsec_desc_size_write, abi.esp_val() + 0x50u, 0x18u);
            memory.store32(Access::rsec_desc_flags_write, abi.esp_val() + 0x54u, 0x100010u);
            memory.store32(Access::rsec_desc_id_write, abi.esp_val() + 0x64u, rid);
            if (abi.call_create_rsec(kCreateBufTarget)) {
                const std::uint32_t sb0 = memory.load32(Access::rsec_buf_mindist_read, rptrs.sec_slot);
                abi.call_rsec_mindist(sb0, kSetMinDistTarget);
                const std::uint32_t sb1 = memory.load32(Access::rsec_buf_maxdist_read, rptrs.sec_slot);
                abi.call_rsec_maxdist(sb1, kSetMaxDistTarget);
                const std::uint32_t sb2 = memory.load32(Access::rsec_buf_play_read, rptrs.sec_slot);
                abi.call_play_rsec(sb2, kPlayBufTarget);
            }
            hw_rev = memory.load32(Access::hw_reverb_next_read, kSoundHwStatePtrAddr);
            if (!abi.advance_reverb_loop(rev_off)) break;
        }

        const std::uint32_t old_hook = memory.load32(Access::mixer_hook_old_read, hw_rev + offsetof(SoundHwState, mixer_hook_ptr));
        if (abi.is_nonzero32(old_hook)) {
            abi.set_eax(old_hook);
            const std::uint32_t old_vtbl = memory.load32(Access::mixer_hook_old_vtbl_read, old_hook);
            const std::uint32_t old_rel = memory.load32(Access::mixer_hook_old_rel_read, old_vtbl + 4u);
            abi.call_old_hook_release(old_rel);
            hw_rev = memory.load32(Access::hw_after_old_rel_read, kSoundHwStatePtrAddr);
        }
        abi.zero_edx();
        const std::uint8_t sur0 = memory.load8(Access::hw_surround_hook0_read, hw_rev + offsetof(SoundHwState, surround_enabled));
        abi.set_ecx(kMixerHookObjAddr);
        memory.store32(Access::mixer_hook_ptr_write, hw_rev + offsetof(SoundHwState, mixer_hook_ptr), kMixerHookObjAddr);
        abi.push_hook_fn0_args(sur0, hw_rev);
        const std::uint32_t new_vtbl = memory.load32(Access::mixer_hook_new_vtbl_read, kMixerHookObjAddr);
        const std::uint32_t new_fn0 = memory.load32(Access::mixer_hook_new_fn0_read, new_vtbl + 0u);
        abi.call_new_hook_fn0(new_fn0);

        const std::uint32_t hw_h2 = memory.load32(Access::hw_after_fn0_read, kSoundHwStatePtrAddr);
        const std::uint32_t hook2 = memory.load32(Access::mixer_hook_ptr_reload_read, hw_h2 + offsetof(SoundHwState, mixer_hook_ptr));
        const std::uint8_t sur2 = memory.load8(Access::hw_surround_hook2_read, hw_h2 + offsetof(SoundHwState, surround_enabled));
        const std::uint32_t vtbl2 = memory.load32(Access::mixer_hook_vtbl2_read, hook2);
        abi.push_hook_fn8_args(sur2, kMixerConfigAddr);
        const std::uint32_t fn8 = memory.load32(Access::mixer_hook_fn8_read, vtbl2 + 8u);
        abi.call_new_hook_fn8(fn8);

        abi.init_submix_stack_base();
        memory.store32(Access::submix_id0_write, abi.esp_val() + 0x58u, 0xfu);
        memory.store32(Access::submix_id1_write, abi.esp_val() + 0x5cu, 0x10u);
        memory.store32(Access::submix_id2_write, abi.esp_val() + 0x60u, 0x11u);
        memory.store32(Access::submix_id3_write, abi.esp_val() + 0x64u, 0x12u);
        memory.store32(Access::submix_id4_write, abi.esp_val() + 0x68u, 0x13u);
        memory.store32(Access::submix_id5_write, abi.esp_val() + 0x6cu, 0x14u);
        memory.store32(Access::submix_id6_write, abi.esp_val() + 0x70u, 0x15u);
        memory.store32(Access::submix_id7_write, abi.esp_val() + 0x74u, 0x16u);
        memory.store32(Access::submix_tgt0_write, abi.esp_val() + 0x28u, 0x6u);
        memory.store32(Access::submix_tgt1_write, abi.esp_val() + 0x2cu, 0x7u);
        memory.store32(Access::submix_tgt2_write, abi.esp_val() + 0x30u, 0x8u);
        memory.store32(Access::submix_tgt3_write, abi.esp_val() + 0x34u, 0x9u);

        std::uint32_t sm_off = abi.init_submix_outer();
        for (;;) {
            std::uint32_t sm_inner = abi.init_submix_inner();
            for (;;) {
                const std::uint32_t hw_sm = memory.load32(Access::hw_submix_read, kSoundHwStatePtrAddr);
                const std::uint32_t sm_id = memory.load32(Access::submix_id_stack_read, sm_off + abi.ebp_val());
                abi.zero_ecx();
                memory.store32(Access::sm_desc_0_write, abi.esp_val() + 0x40u, 0u);
                memory.store32(Access::sm_desc_4_write, abi.esp_val() + 0x44u, 0u);
                memory.store32(Access::sm_desc_8_write, abi.esp_val() + 0x48u, 0u);
                memory.store32(Access::sm_desc_c_write, abi.esp_val() + 0x4cu, 0u);
                memory.store32(Access::sm_desc_10_write, abi.esp_val() + 0x50u, 0u);
                const std::uint32_t sm_slot = abi.push0_and_set_sm_slot(hw_sm, sm_off);
                memory.store32(Access::sm_desc_14_write, abi.esp_val() + 0x58u, 0u);
                abi.push_sm_slot_and_desc_ptr(sm_slot);
                memory.store32(Access::sm_desc_size_write, abi.esp_val() + 0x48u, 0x18u);
                memory.store32(Access::sm_desc_flags_write, abi.esp_val() + 0x4cu, 0x100000u);
                memory.store32(Access::sm_desc_id_write, abi.esp_val() + 0x5cu, sm_id);
                const std::uint32_t ds_sm = memory.load32(Access::ds_submix_read, hw_sm + offsetof(SoundHwState, dsound_ptr));
                if (abi.call_create_submix(ds_sm, kCreateBufTarget)) {
                    const std::uint32_t smb0 = memory.load32(Access::sm_buf_vol_read, sm_slot);
                    abi.call_sm_set_vol(smb0, kSetVolTarget);
                    const std::uint32_t tgt = memory.load32(Access::sm_tgt_stack_read, abi.esp_val() + 0x28u + sm_inner * 4u);
                    const auto mb_ptrs = abi.prep_sm_mixbin_ptrs();
                    memory.store32(Access::sm_mb_id_write, abi.esp_val() + 0x20u, tgt);
                    memory.store32(Access::sm_mb_vol_write, abi.esp_val() + 0x24u, 0u);
                    memory.store32(Access::sm_mb_ptr_write, abi.esp_val() + 0x1cu, mb_ptrs.pair_ptr);
                    memory.store32(Access::sm_mb_cnt_write, abi.esp_val() + 0x18u, 1u);
                    const std::uint32_t smb1 = memory.load32(Access::sm_buf_mix_read, sm_slot);
                    abi.call_sm_set_mixbins(mb_ptrs.desc_ptr, smb1, kSetMixbinsTarget);
                    const std::uint32_t smb2 = memory.load32(Access::sm_buf_play_read, sm_slot);
                    abi.call_play_submix(smb2, kPlayBufTarget);
                }
                if (!abi.advance_submix_inner(sm_inner, sm_off)) break;
            }
            if (!abi.more_submix_outer(sm_off)) break;
        }

        std::uint32_t hw_sil = memory.load32(Access::hw_silence_init_read, kSoundHwStatePtrAddr);
        std::uint32_t sil_off = abi.init_silence_loop();
        for (;;) {
            abi.call_alloc_silence(hw_sil, sil_off, kAllocSilenceTarget);
            hw_sil = memory.load32(Access::hw_silence_loop_read, kSoundHwStatePtrAddr);
            memory.store32(Access::silence_tag_write, hw_sil + sil_off, 0xffffffffu);
            if (!abi.advance_silence_loop(sil_off)) break;
        }

        const std::uint32_t gain_bits = memory.load32(Access::default_gain_float_read, kDefaultGainFloatAddr);
        abi.load_xmm0_scalar(gain_bits);
        const std::uint8_t final_ok = memory.load8(Access::success_final_read, abi.esp_val() + kSuccessFlagOff);
        const bool ok_all = abi.test_cl(final_ok);
        memory.store32(Access::gain_0_write, hw_sil + 0x2abcu, gain_bits);
        memory.store32(Access::gain_1_write, hw_sil + 0x2ac0u, gain_bits);
        memory.store32(Access::gain_2_write, hw_sil + 0x2ac4u, gain_bits);
        memory.store32(Access::gain_3_write, hw_sil + 0x2ac8u, gain_bits);
        abi.zero_xmm0();
        memory.store32(Access::sample_rate_write, hw_sil + 0x2accu, 0x1f40u);
        memory.store32(Access::zero_scalar_write, hw_sil + 0x2ad0u, 0u);
        if (ok_all) {
            abi.pop_edi_esi_ebp_ok();
            memory.store8(Access::hw_init_set1_write, hw_sil + offsetof(SoundHwState, initialized), 1u);
            abi.finish_ok(kStackFrameSize, kStackPopBytes);
            return Outcome::initialized_ok;
        }
        const std::uint8_t fail_bl = memory.load8(Access::success_fail_reload_read, abi.esp_val() + kSuccessFlagOff);
        (void)fail_bl;
        abi.call_shutdown_and_finish(kShutdownHwTarget, kStackFrameSize, kStackPopBytes);
        return Outcome::substep_failed_shutdown;
    }
};

} // namespace halo2::native_sound_startup_initialize_hardware

#pragma once
// Native TU1.5 unit speech lipsync curve evaluator (110520).
// Pure logic: unpacks active lipsync channel weights, evaluates piecewise
// cubic Hermite curves at the current playback time, temporally blends with
// prior weights, retains up to 12 dominant channels, and quantizes them into
// signed int8 [-128, 127] slots on the unit lipsync state.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_speech_lipsync_eval {

inline constexpr std::uint32_t weight_scale_global = 0x5564d8u;
inline constexpr std::uint32_t epsilon_float_global = 0x46a0ecu;
inline constexpr std::uint32_t hermite_three_global = 0x46a0e4u;
inline constexpr std::uint32_t hermite_two_global = 0x46a11cu;
inline constexpr std::uint32_t one_float_global = 0x46a0d0u;
inline constexpr std::uint32_t max_weight_sentinel_global = 0x45695cu;
inline constexpr std::uint32_t quantize_scale_global = 0x46a270u;

inline constexpr std::uint32_t min_packet_bytes = 0x10u;
inline constexpr std::uint16_t curve_block_magic = 0x96cu;
inline constexpr std::uint32_t max_prev_channels = 24u;
inline constexpr std::uint32_t max_active_channels = 12u;
inline constexpr std::uint32_t override_channel_first = 0x12u;
inline constexpr std::uint32_t override_channel_second = 0x13u;
inline constexpr std::uint32_t override_channel_third = 0x14u;
inline constexpr std::uint32_t abs_mask = 0x7fffffffu;
inline constexpr std::uint32_t clamp_min_i8 = 0xffffff80u;
inline constexpr std::uint32_t clamp_max_i8 = 0x7fu;
inline constexpr std::uint32_t frame_bytes = 0x108u;
inline constexpr std::uint32_t ret_pop_bytes = 12u;

struct LipsyncPacket {
    std::uint32_t byte_size;
    std::uint32_t curve_block_ptr;
};
static_assert(offsetof(LipsyncPacket, byte_size) == 0x0u);
static_assert(offsetof(LipsyncPacket, curve_block_ptr) == 0x4u);

struct LipsyncCurveBlock {
    std::int16_t curve_count;
    std::uint16_t magic;
    std::uint8_t reserved[0x8];
    std::uint32_t time_scale_bits;
    std::uint32_t curves_start;
};
static_assert(offsetof(LipsyncCurveBlock, curve_count) == 0x0u);
static_assert(offsetof(LipsyncCurveBlock, magic) == 0x2u);
static_assert(offsetof(LipsyncCurveBlock, time_scale_bits) == 0xcu);
static_assert(offsetof(LipsyncCurveBlock, curves_start) == 0x10u);

struct LipsyncCurveDesc {
    std::int16_t key_count;
    std::int16_t first_key_index;
};
static_assert(sizeof(LipsyncCurveDesc) == 0x4u);
static_assert(offsetof(LipsyncCurveDesc, key_count) == 0x0u);
static_assert(offsetof(LipsyncCurveDesc, first_key_index) == 0x2u);

struct LipsyncKeyframe {
    std::int16_t time_i16;
    std::int16_t value_i16;
};
static_assert(sizeof(LipsyncKeyframe) == 0x4u);
static_assert(offsetof(LipsyncKeyframe, time_i16) == 0x0u);
static_assert(offsetof(LipsyncKeyframe, value_i16) == 0x2u);

struct UnitLipsyncState {
    std::uint8_t reserved[0xc];
    std::uint32_t playback_time_bits;
    std::uint8_t reserved2[0x4];
    std::int8_t active_channels[12];
    std::int8_t active_weights[12];
};
static_assert(offsetof(UnitLipsyncState, playback_time_bits) == 0xcu);
static_assert(offsetof(UnitLipsyncState, active_channels) == 0x14u);
static_assert(offsetof(UnitLipsyncState, active_weights) == 0x20u);

namespace unit_speech_lipsync_eval {

enum class Access : unsigned {
    arg_time_read,
    state_time_write,
    packet_size_read,
    packet_block_read,
    local_block_write,
    block_magic_read,
    weight_scale_read,
    local_active_zero_write,
    unpack_ch0_read, unpack_cnt0_read, unpack_w0_read, unpack_prev0_write,
    unpack_ch1_read, unpack_cnt1_read, unpack_w1_read, unpack_prev1_write,
    unpack_ch2_read, unpack_cnt2_read, unpack_w2_read, unpack_prev2_write,
    unpack_ch3_read, unpack_cnt3_read, unpack_w3_read, unpack_prev3_write,
    unpack_ch4_read, unpack_cnt4_read, unpack_w4_read, unpack_prev4_write,
    unpack_ch5_read, unpack_cnt5_read, unpack_w5_read, unpack_prev5_write,
    clear_ch_d0_write, clear_ch_d1_write, clear_ch_d2_write,
    local_weights_ptr_write,
    clear_w_d0_write, clear_w_d1_write, clear_w_d2_write,
    block_count_read,
    local_count_write,
    local_keys_base_write,
    epsilon_read,
    hoist_xmm1_read, hoist_xmm5_read, hoist_xmm6_read, hoist_xmm3_read, hoist_xmm2_read,
    local_desc_ptr_write,
    local_prev_delta_write,
    loop_reload_time_read,
    loop_desc_ptr_read,
    desc_first_key_read,
    loop_keys_base_read,
    arg_override_read,
    local_sample_zero_write,
    desc_key_count_read,
    loop_magic_read,
    first_key_time_read, first_key_val_read, first_time_scale_read,
    last_key_time_read, last_key_val_read, last_time_scale_read,
    local_first_val_write, local_last_val_write,
    fallback_last_val_read,
    local_sample_last_write,
    search_key_time_read, search_block_reload_read, search_time_scale_read,
    local_search_time_write, fallback_search_time_read,
    pair_k0_time_read, pair_k0_val_read, pair_k0_scale_read,
    pair_k1_time_read, pair_k1_val_read, pair_k1_scale_read,
    local_v0_write, local_t1_write, local_v1_write,
    fallback_v0_read,
    interp_time_read,
    hermite_three_read, hermite_two_read,
    local_s_zero_write,
    one_float_read,
    local_s_one_write, local_s_clamp_write,
    x87_v1_read, reload_t1_read, x87_v0_sub_read, x87_s_mul_read, x87_v0_add_read,
    local_sample_interp_write,
    x87_eps_interp_read,
    local_sample_eps_zero_write,
    reload_first_val_read,
    x87_sample_read, local_prev_delta_reload_read, local_desc_reload_read,
    x87_prev_sub_read, arg_rate_read, x87_prev_add_read,
    local_sample_blend_write, local_abs_blend_write,
    x87_eps_blend_read,
    local_active_count_read,
    local_sample_insert_read, top_weight_insert_write, top_chan_insert_write,
    local_active_count_write,
    local_sample_deg_write,
    local_sample_before_first_write,
    max_sentinel_read,
    min0_load, min0_tmp_write, min0_mask_read, min0_mask_write, min0_cmp_read, min0_x87_load, min0_abs_write, min0_reload,
    min1_load, min1_tmp_write, min1_mask_read, min1_mask_write, min1_cmp_read, min1_x87_load, min1_abs_write, min1_reload,
    min2_load, min2_tmp_write, min2_mask_read, min2_mask_write, min2_cmp_read, min2_x87_load, min2_abs_write, min2_reload,
    min3_load, min3_tmp_write, min3_mask_read, min3_mask_write, min3_cmp_read, min3_x87_load, min3_abs_write, min3_reload,
    min4_load, min4_tmp_write, min4_mask_read, min4_mask_write, min4_cmp_read, min4_x87_load, min4_abs_write, min4_reload,
    min5_load, min5_tmp_write, min5_mask_read, min5_mask_write, min5_cmp_read, min5_x87_load, min5_abs_write, min5_reload,
    replace_abs_read, replace_sample_read, top_weight_replace_write, top_chan_replace_write,
    next_desc_read, next_count_read, next_desc_write,
    quant_count_read, quant_weights_ptr_read, quant_scale_read,
    quant_chan_read, quant_weight_read, state_chan_write, quant_tmp_write, quant_tmp_read, state_weight_write,
};

enum class Outcome : unsigned {
    size_too_small,
    null_curve_block,
    magic_mismatch,
    empty_curve_count,
    evaluated_no_active,
    evaluated_active_only,
    evaluated_with_eviction,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t time_bits = memory.load32(arg_time_read, frame.esp_off(4u));
    frame.set_xmm7(time_bits);
    memory.store32(state_time_write, frame.edx_val() + offsetof(UnitLipsyncState, playback_time_bits), frame.xmm7_bits());
    const std::uint32_t pkt_size = memory.load32(packet_size_read, frame.eax_val() + offsetof(LipsyncPacket, byte_size));
    frame.alloc_frame(frame_bytes);
    if (frame.is_size_too_small(pkt_size, min_packet_bytes)) {
        frame.finish_early();
        return Outcome::size_too_small;
    }

    frame.push_ebx();
    const std::uint32_t block = memory.load32(packet_block_read, frame.eax_val() + offsetof(LipsyncPacket, curve_block_ptr));
    frame.push_ebp_zero();
    const bool block_null = frame.cmp_block_null(block);
    memory.store32(local_block_write, frame.esp_off(0x3cu), block);
    if (block_null) {
        frame.finish_ebx_ebp();
        return Outcome::null_curve_block;
    }

    const std::uint16_t magic = memory.load16(block_magic_read, block + offsetof(LipsyncCurveBlock, magic));
    if (frame.is_magic_mismatch(magic, curve_block_magic)) {
        frame.finish_ebx_ebp();
        return Outcome::magic_mismatch;
    }

    const std::uint32_t wscale = memory.load32(weight_scale_read, weight_scale_global);
    frame.set_xmm0(wscale);
    frame.push_edi();
    frame.setup_prev_zero_fill(max_prev_channels);
    memory.store32(local_active_zero_write, frame.esp_off(0x20u), 0u);
    frame.rep_stosd_prev();
    frame.push_esi();

    // Unpack 12 prior (channel, weight) entries in 2 unrolled groups of 6.
    static constexpr Access ch_rd[6]{unpack_ch0_read, unpack_ch1_read, unpack_ch2_read, unpack_ch3_read, unpack_ch4_read, unpack_ch5_read};
    static constexpr Access cnt_rd[6]{unpack_cnt0_read, unpack_cnt1_read, unpack_cnt2_read, unpack_cnt3_read, unpack_cnt4_read, unpack_cnt5_read};
    static constexpr Access w_rd[6]{unpack_w0_read, unpack_w1_read, unpack_w2_read, unpack_w3_read, unpack_w4_read, unpack_w5_read};
    static constexpr Access prev_wr[6]{unpack_prev0_write, unpack_prev1_write, unpack_prev2_write, unpack_prev3_write, unpack_prev4_write, unpack_prev5_write};
    const std::uint32_t state_ptr = frame.edx_val();
    do {
        const std::uint32_t idx = frame.eax_val();
        for (unsigned k = 0; k < 6u; ++k) {
            const std::uint8_t ch8 = memory.load8(ch_rd[k], state_ptr + idx + offsetof(UnitLipsyncState, active_channels) + k);
            if (!frame.check_channel_nonneg(ch8)) continue;
            const std::uint16_t cnt16 = memory.load16(cnt_rd[k], block + offsetof(LipsyncCurveBlock, curve_count));
            if (!frame.check_channel_in_bounds(cnt16, max_prev_channels)) continue;
            const std::uint8_t w8 = memory.load8(w_rd[k], state_ptr + idx + offsetof(UnitLipsyncState, active_weights) + k);
            const std::uint32_t wf = frame.scale_prior_weight(w8);
            memory.store32(prev_wr[k], frame.esp_off(0xb8u) + frame.ecx_val() * 4u, wf);
        }
    } while (frame.advance_unpack_group(max_active_channels));

    // Zero top_channels[12], top_weights[12], and lipsync_state active arrays.
    frame.rep_stosd_top_arrays(max_active_channels);
    const std::uint32_t ch_dst = frame.set_ecx_state_channels(state_ptr + offsetof(UnitLipsyncState, active_channels));
    memory.store32(clear_ch_d0_write, ch_dst, 0u);
    memory.store32(clear_ch_d1_write, ch_dst + 4u, 0u);
    const std::uint32_t w_dst = frame.advance_edx_state_weights(offsetof(UnitLipsyncState, active_weights));
    memory.store32(clear_ch_d2_write, ch_dst + 8u, 0u);
    memory.store32(local_weights_ptr_write, frame.esp_off(0x1cu), w_dst);
    memory.store32(clear_w_d0_write, w_dst, 0u);
    memory.store32(clear_w_d1_write, w_dst + 4u, 0u);
    memory.store32(clear_w_d2_write, w_dst + 8u, 0u);

    const std::uint16_t count16 = memory.load16(block_count_read, block + offsetof(LipsyncCurveBlock, curve_count));
    const bool has_curves = frame.setup_curve_loop_bounds(block, count16);
    memory.store32(local_count_write, frame.esp_off(0x40u), frame.ecx_val());
    memory.store32(local_keys_base_write, frame.esp_off(0x3cu), frame.edx_val());
    if (!has_curves) {
        frame.finish_all();
        return Outcome::empty_curve_count;
    }

    // Hoisted constants and register-allocated locals.
    frame.set_xmm4(memory.load32(epsilon_read, epsilon_float_global));
    frame.set_xmm1(memory.load32(hoist_xmm1_read, frame.esp_off(0x2cu)));
    frame.set_xmm5(memory.load32(hoist_xmm5_read, frame.esp_off(0x1cu)));
    frame.set_xmm6(memory.load32(hoist_xmm6_read, frame.esp_off(0x1cu)));
    frame.set_xmm3(memory.load32(hoist_xmm3_read, frame.esp_off(0x1cu)));
    frame.set_xmm2(memory.load32(hoist_xmm2_read, frame.esp_off(0x34u)));
    frame.compute_prev_delta();
    memory.store32(local_desc_ptr_write, frame.esp_off(0x20u), frame.eax_val());
    memory.store32(local_prev_delta_write, frame.esp_off(0x54u), frame.ecx_val());

    bool any_eviction = false;
    bool first_iter = true;
    for (;;) {
        if (!first_iter) {
            frame.set_xmm7(memory.load32(loop_reload_time_read, frame.esp_off(0x11cu)));
        }
        first_iter = false;

        const std::uint32_t desc_ptr = memory.load32(loop_desc_ptr_read, frame.esp_off(0x20u));
        const std::uint16_t first_key = memory.load16(desc_first_key_read, desc_ptr + offsetof(LipsyncCurveDesc, first_key_index));
        const std::uint32_t keys_base = memory.load32(loop_keys_base_read, frame.esp_off(0x3cu));
        const std::uint32_t keys_ptr = frame.prepare_curve_keys(keys_base, first_key);
        const std::uint8_t ovr_flag = memory.load8(arg_override_read, frame.esp_off(0x124u));
        const bool ovr_nz = frame.test_byte_nonzero(ovr_flag);
        memory.store32(local_sample_zero_write, frame.esp_off(0x14u), frame.xmm0_bits());
        const bool suppressed = frame.eval_override_suppression(ovr_nz, override_channel_first, override_channel_second, override_channel_third);

        const std::uint16_t key_count = memory.load16(desc_key_count_read, desc_ptr + offsetof(LipsyncCurveDesc, key_count));
        if (frame.should_eval_curve(key_count, suppressed)) {
            const std::uint32_t last_key_ptr = frame.compute_last_key_ptr(keys_ptr, key_count);
            const std::uint16_t cur_magic = memory.load16(loop_magic_read, block + offsetof(LipsyncCurveBlock, magic));
            if (frame.is_magic_equal_di(cur_magic, curve_block_magic)) {
                const std::uint16_t kt0 = memory.load16(first_key_time_read, keys_ptr + offsetof(LipsyncKeyframe, time_i16));
                frame.cvtsi_xmm5(kt0);
                const std::uint16_t kv0 = memory.load16(first_key_val_read, keys_ptr + offsetof(LipsyncKeyframe, value_i16));
                const std::uint32_t ts0 = memory.load32(first_time_scale_read, block + offsetof(LipsyncCurveBlock, time_scale_bits));
                frame.scale_first_key(ts0, kv0);
                const std::uint16_t kt1 = memory.load16(last_key_time_read, last_key_ptr + offsetof(LipsyncKeyframe, time_i16));
                const std::uint16_t kv1 = memory.load16(last_key_val_read, last_key_ptr + offsetof(LipsyncKeyframe, value_i16));
                frame.cvtsi_xmm0_and_scale_first_val(kv1, kt1);
                const std::uint32_t ts1 = memory.load32(last_time_scale_read, block + offsetof(LipsyncCurveBlock, time_scale_bits));
                frame.scale_last_key(ts1);
                memory.store32(local_first_val_write, frame.esp_off(0x2cu), frame.xmm1_bits());
                memory.store32(local_last_val_write, frame.esp_off(0x48u), frame.xmm0_bits());
            } else {
                frame.set_xmm0(memory.load32(fallback_last_val_read, frame.esp_off(0x48u)));
            }

            if (frame.before_or_single_key(key_count)) {
                memory.store32(local_sample_before_first_write, frame.esp_off(0x14u), frame.xmm1_bits());
            } else if (frame.at_or_after_last_key()) {
                memory.store32(local_sample_last_write, frame.esp_off(0x14u), frame.xmm0_bits());
            } else {
                const bool has_loop = frame.begin_key_search(key_count, keys_ptr);
                bool found = false;
                if (has_loop) {
                    for (;;) {
                        if (frame.check_di_magic(curve_block_magic)) {
                            const std::uint16_t kt = memory.load16(search_key_time_read, frame.esi_val() + offsetof(LipsyncKeyframe, time_i16));
                            frame.cvtsi_xmm0_ebx(kt);
                            const std::uint32_t blk_r = memory.load32(search_block_reload_read, frame.esp_off(0x44u));
                            const std::uint32_t ts = memory.load32(search_time_scale_read, blk_r + offsetof(LipsyncCurveBlock, time_scale_bits));
                            frame.mul_xmm0_ts(ts);
                            memory.store32(local_search_time_write, frame.esp_off(0x50u), frame.xmm0_bits());
                        } else {
                            frame.set_xmm0(memory.load32(fallback_search_time_read, frame.esp_off(0x50u)));
                        }
                        if (frame.step_key_search_found()) {
                            found = true;
                            break;
                        }
                        if (!frame.step_key_search_continue()) {
                            break;
                        }
                    }
                }
                if (found && frame.has_prev_key_index()) {
                    const std::uint32_t k0_off = frame.eax_val() * 4u;
                    if (frame.check_di_magic(curve_block_magic)) {
                        const std::uint16_t k0t = memory.load16(pair_k0_time_read, keys_ptr + k0_off + 0u);
                        frame.cvtsi_xmm3(k0t);
                        const std::uint16_t k0v = memory.load16(pair_k0_val_read, keys_ptr + k0_off + 2u);
                        const std::uint32_t ts0 = memory.load32(pair_k0_scale_read, frame.ebx_val() + offsetof(LipsyncCurveBlock, time_scale_bits));
                        frame.scale_k0(ts0, k0v);
                        const std::uint16_t k1t = memory.load16(pair_k1_time_read, keys_ptr + k0_off + 4u);
                        const std::uint16_t k1v = memory.load16(pair_k1_val_read, keys_ptr + k0_off + 6u);
                        frame.cvtsi_xmm2(k1t);
                        const std::uint32_t ts1 = memory.load32(pair_k1_scale_read, frame.ebx_val() + offsetof(LipsyncCurveBlock, time_scale_bits));
                        frame.scale_k1(ts1, k1v);
                        memory.store32(local_v0_write, frame.esp_off(0x30u), frame.xmm7_bits());
                        memory.store32(local_t1_write, frame.esp_off(0x34u), frame.xmm2_bits());
                        memory.store32(local_v1_write, frame.esp_off(0x4cu), frame.xmm0_bits());
                    } else {
                        frame.set_xmm7(memory.load32(fallback_v0_read, frame.esp_off(0x30u)));
                    }

                    if (frame.is_dt_degenerate()) {
                        memory.store32(local_sample_deg_write, frame.esp_off(0x14u), frame.xmm7_bits());
                    } else {
                        const std::uint32_t t_now = memory.load32(interp_time_read, frame.esp_off(0x11cu));
                        frame.compute_u_and_u2(t_now);
                        const std::uint32_t c3 = memory.load32(hermite_three_read, hermite_three_global);
                        frame.mul_hermite_3(c3);
                        const std::uint32_t c2 = memory.load32(hermite_two_read, hermite_two_global);
                        if (frame.finish_hermite_and_below_zero(c2)) {
                            memory.store32(local_s_zero_write, frame.esp_off(0x28u), frame.xmm1_bits());
                        } else {
                            const std::uint32_t one_b = memory.load32(one_float_read, one_float_global);
                            const bool le_one = frame.compare_s_le_one(one_b);
                            memory.store32(local_s_one_write, frame.esp_off(0x28u), frame.xmm0_bits());
                            if (le_one) {
                                memory.store32(local_s_clamp_write, frame.esp_off(0x28u), frame.xmm2_bits());
                            }
                        }

                        const std::uint32_t v1_b = memory.load32(x87_v1_read, frame.esp_off(0x4cu));
                        frame.x87_push_f32(v1_b);
                        frame.set_xmm2(memory.load32(reload_t1_read, frame.esp_off(0x34u)));
                        frame.x87_sub_f32(memory.load32(x87_v0_sub_read, frame.esp_off(0x30u)));
                        frame.x87_mul_f32(memory.load32(x87_s_mul_read, frame.esp_off(0x28u)));
                        frame.x87_add_f32(memory.load32(x87_v0_add_read, frame.esp_off(0x30u)));
                        memory.store32(local_sample_interp_write, frame.esp_off(0x14u), frame.x87_spill_nopop());
                        frame.x87_fabs();
                        const std::uint32_t eps_b = memory.load32(x87_eps_interp_read, epsilon_float_global);
                        if (frame.x87_eps_gt_top(eps_b)) {
                            memory.store32(local_sample_eps_zero_write, frame.esp_off(0x14u), frame.xmm1_bits());
                        }
                        frame.set_xmm1(memory.load32(reload_first_val_read, frame.esp_off(0x2cu)));
                    }
                }
            }

            // Temporal blend (L110938).
            frame.x87_push_f32(memory.load32(x87_sample_read, frame.esp_off(0x14u)));
            const std::uint32_t pdelta = memory.load32(local_prev_delta_reload_read, frame.esp_off(0x54u));
            const std::uint32_t dptr = memory.load32(local_desc_reload_read, frame.esp_off(0x20u));
            const std::uint32_t prev_addr = pdelta + dptr;
            frame.x87_sub_f32(memory.load32(x87_prev_sub_read, prev_addr));
            frame.x87_mul_f32(memory.load32(arg_rate_read, frame.esp_off(0x120u)));
            frame.x87_add_f32(memory.load32(x87_prev_add_read, prev_addr));
            memory.store32(local_sample_blend_write, frame.esp_off(0x14u), frame.x87_spill_nopop());
            frame.x87_fabs();
            memory.store32(local_abs_blend_write, frame.esp_off(0x38u), frame.x87_spill_nopop());
            const std::uint32_t eps_b2 = memory.load32(x87_eps_blend_read, epsilon_float_global);
            if (!frame.x87_eps_gt_top(eps_b2)) {
                const std::uint32_t active_n = memory.load32(local_active_count_read, frame.esp_off(0x24u));
                if (frame.has_free_active_slot(active_n, max_active_channels)) {
                    const std::uint32_t sval = memory.load32(local_sample_insert_read, frame.esp_off(0x14u));
                    frame.set_xmm0(sval);
                    memory.store32(top_weight_insert_write, frame.esp_off(0x58u) + active_n * 4u, frame.xmm0_bits());
                    memory.store32(top_chan_insert_write, frame.esp_off(0x88u) + active_n * 4u, frame.ebp_val());
                    const std::uint32_t next_n = frame.inc_eax(active_n);
                    memory.store32(local_active_count_write, frame.esp_off(0x24u), next_n);
                } else {
                    any_eviction = true;
                    const std::uint32_t sent = memory.load32(max_sentinel_read, max_weight_sentinel_global);
                    frame.begin_min_scan(sent, abs_mask);
                    static constexpr Access min_acc[6][8]{
                        {min0_load, min0_tmp_write, min0_mask_read, min0_mask_write, min0_cmp_read, min0_x87_load, min0_abs_write, min0_reload},
                        {min1_load, min1_tmp_write, min1_mask_read, min1_mask_write, min1_cmp_read, min1_x87_load, min1_abs_write, min1_reload},
                        {min2_load, min2_tmp_write, min2_mask_read, min2_mask_write, min2_cmp_read, min2_x87_load, min2_abs_write, min2_reload},
                        {min3_load, min3_tmp_write, min3_mask_read, min3_mask_write, min3_cmp_read, min3_x87_load, min3_abs_write, min3_reload},
                        {min4_load, min4_tmp_write, min4_mask_read, min4_mask_write, min4_cmp_read, min4_x87_load, min4_abs_write, min4_reload},
                        {min5_load, min5_tmp_write, min5_mask_read, min5_mask_write, min5_cmp_read, min5_x87_load, min5_abs_write, min5_reload},
                    };
                    static constexpr std::uint32_t slot_disp[6]{0xfffffffcu, 0x0u, 0x4u, 0x8u, 0xcu, 0x10u};
                    static constexpr std::uint32_t idx_disp[6]{0xfffffffeu, 0xffffffffu, 0x0u, 0x1u, 0x2u, 0x3u};
                    do {
                        const std::uint32_t base_ptr = frame.eax_val();
                        for (unsigned k = 0; k < 6u; ++k) {
                            const std::uint32_t slot_addr = base_ptr + slot_disp[k];
                            const std::uint32_t raw = memory.load32(min_acc[k][0], slot_addr);
                            frame.set_xmm7(raw);
                            memory.store32(min_acc[k][1], frame.esp_off(0x10u), frame.xmm7_bits());
                            const std::uint32_t mval = memory.load32(min_acc[k][2], frame.esp_off(0x10u));
                            const std::uint32_t masked = frame.mask_abs(mval);
                            memory.store32(min_acc[k][3], frame.esp_off(0x10u), masked);
                            const std::uint32_t cmpv = memory.load32(min_acc[k][4], frame.esp_off(0x10u));
                            if (frame.is_xmm0_gt(cmpv)) {
                                const std::uint32_t raw2 = memory.load32(min_acc[k][5], slot_addr);
                                frame.x87_push_f32(raw2);
                                frame.set_min_idx(idx_disp[k]);
                                frame.x87_fabs();
                                memory.store32(min_acc[k][6], frame.esp_off(0x18u), frame.x87_spill_pop());
                                frame.set_xmm0(memory.load32(min_acc[k][7], frame.esp_off(0x18u)));
                            }
                        }
                    } while (frame.advance_min_scan(max_active_channels));

                    const std::uint32_t cur_abs = memory.load32(replace_abs_read, frame.esp_off(0x38u));
                    if (frame.is_cur_abs_gt_min(cur_abs)) {
                        const std::uint32_t sval = memory.load32(replace_sample_read, frame.esp_off(0x14u));
                        frame.set_xmm0(sval);
                        const std::uint32_t ridx = frame.edx_val();
                        memory.store32(top_weight_replace_write, frame.esp_off(0x58u) + ridx * 4u, frame.xmm0_bits());
                        memory.store32(top_chan_replace_write, frame.esp_off(0x88u) + ridx * 4u, frame.ebp_val());
                    }
                }
            }
        }

        // Advance outer loop (L110add).
        const std::uint32_t cur_desc = memory.load32(next_desc_read, frame.esp_off(0x20u));
        const std::uint32_t total_curves = memory.load32(next_count_read, frame.esp_off(0x40u));
        const auto [next_desc, more_curves] = frame.advance_curve_loop(cur_desc, total_curves);
        memory.store32(next_desc_write, frame.esp_off(0x20u), next_desc);
        if (!more_curves) break;
    }

    // Quantize active channels (0x110af5).
    const std::uint32_t final_active = memory.load32(quant_count_read, frame.esp_off(0x24u));
    if (!frame.has_active_to_quantize(final_active)) {
        frame.finish_all();
        return Outcome::evaluated_no_active;
    }

    const std::uint32_t w_out = memory.load32(quant_weights_ptr_read, frame.esp_off(0x1cu));
    const std::uint32_t qscale = memory.load32(quant_scale_read, quantize_scale_global);
    frame.begin_quantize_loop(w_out, qscale, final_active);
    do {
        const std::uint32_t off = frame.edx_val();
        const std::uint8_t ch = memory.load8(quant_chan_read, frame.esp_off(0x88u) + off);
        const std::uint32_t wf = memory.load32(quant_weight_read, frame.esp_off(0x58u) + off);
        frame.scale_quant_weight(ch, wf);
        memory.store8(state_chan_write, frame.ecx_val() - 0xcu, ch);
        memory.store32(quant_tmp_write, frame.esp_off(0x1cu), frame.xmm0_bits());
        const std::uint32_t qtmp = memory.load32(quant_tmp_read, frame.esp_off(0x1cu));
        const std::uint8_t qbyte = frame.clamp_quant_byte(qtmp, clamp_min_i8, clamp_max_i8);
        memory.store8(state_weight_write, frame.ecx_val(), qbyte);
    } while (frame.advance_quantize_loop());

    frame.finish_all();
    return any_eviction ? Outcome::evaluated_with_eviction : Outcome::evaluated_active_only;
}

} // namespace unit_speech_lipsync_eval
} // namespace halo2::native_unit_speech_lipsync_eval

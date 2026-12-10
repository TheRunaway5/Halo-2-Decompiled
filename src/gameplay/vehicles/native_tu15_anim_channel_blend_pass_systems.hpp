#pragma once
// Native TU1.5 animation channel blend pass (288E70).
// Pure logic: blends rotation (128-bit SSE shortest-arc NLERP with RSQRTSS),
// translation (3-float lerp with root-node Z scale), and scale (1-float lerp)
// channels across bitmask-filtered skeleton nodes via globals at 0x510F10..0x510FA0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_anim_channel_blend_pass {

inline constexpr std::uint32_t sample_buf_global = 0x510f10u;
inline constexpr std::uint32_t sample_tx_global = 0x510f20u;
inline constexpr std::uint32_t sample_ty_global = 0x510f24u;
inline constexpr std::uint32_t sample_tz_global = 0x510f28u;
inline constexpr std::uint32_t sample_scale_global = 0x510f2cu;
inline constexpr std::uint32_t node_count_global = 0x510f3cu;
inline constexpr std::uint32_t dst_count_global = 0x510f40u;
inline constexpr std::uint32_t blend_weight_global = 0x510f50u;
inline constexpr std::uint32_t graph_ctx_global = 0x510f58u;
inline constexpr std::uint32_t rot_decode_fn_global = 0x510f64u;
inline constexpr std::uint32_t trans_decode_fn_global = 0x510f68u;
inline constexpr std::uint32_t scale_decode_fn_global = 0x510f6cu;
inline constexpr std::uint32_t rot_mask_ptr_global = 0x510f70u;
inline constexpr std::uint32_t trans_mask_ptr_global = 0x510f74u;
inline constexpr std::uint32_t scale_mask_ptr_global = 0x510f78u;
inline constexpr std::uint32_t dst_xforms_global = 0x510f7cu;
inline constexpr std::uint32_t rot_cursor_global = 0x510f94u;
inline constexpr std::uint32_t trans_cursor_global = 0x510f98u;
inline constexpr std::uint32_t scale_cursor_global = 0x510f9cu;
inline constexpr std::uint32_t sample_out_ptr_global = 0x510fa0u;
inline constexpr std::uint32_t sign_mask_vec_global = 0x48c7e0u;

inline constexpr std::uint32_t node_xform_shift = 5u;
inline constexpr std::uint32_t mask_group_bits = 8u;
inline constexpr std::uint32_t frame_bytes = 0x24u;

struct GraphBlendContext {
    std::uint8_t reserved[0xc];
    std::uint32_t node_map_ptr;
    std::uint32_t reserved2;
    std::uint32_t node_mask_ptr;
    std::uint32_t root_z_scale_bits;
};
static_assert(offsetof(GraphBlendContext, node_map_ptr) == 0xcu);
static_assert(offsetof(GraphBlendContext, node_mask_ptr) == 0x14u);
static_assert(offsetof(GraphBlendContext, root_z_scale_bits) == 0x18u);

struct NodeTransform {
    std::uint32_t quat[4];
    std::uint32_t tx_bits;
    std::uint32_t ty_bits;
    std::uint32_t tz_bits;
    std::uint32_t scale_bits;
};
static_assert(sizeof(NodeTransform) == 0x20u);
static_assert(offsetof(NodeTransform, tx_bits) == 0x10u);
static_assert(offsetof(NodeTransform, ty_bits) == 0x14u);
static_assert(offsetof(NodeTransform, tz_bits) == 0x18u);
static_assert(offsetof(NodeTransform, scale_bits) == 0x1cu);

namespace anim_channel_blend_pass {

enum class Access : unsigned {
    node_count_read,
    rot_mask_ptr_read,
    local_ncount_write,
    rot_cursor_zero_write, trans_cursor_zero_write, scale_cursor_zero_write,
    sample_out_rot_write,
    rot_mask_byte_read, local_rot_byte_write, local_rot_ptr_write, local_rot_end_write,
    rot_ctx_mask_read, rot_node_mask_ptr_read, rot_node_mask_word_read,
    rot_ctx_map_read, rot_node_map_ptr_read, rot_mapped_idx_read, rot_dst_count_read,
    rot_dst_xforms_read, local_rot_xform_write, rot_decode_fn_read,
    rot_weight_read, local_rot_weight_write, local_rot_xform_reload1_read,
    rot_dst_quat_read, rot_src_quat_read,
    local_rot_weight_reload_read, rot_sign_mask_read,
    local_rot_xform_reload2_read, rot_dst_quat_write,
    local_rot_byte_reload_read,
    rot_cursor_read, local_ncount_rot_read, rot_cursor_write, local_rot_end_reload_read,
    local_rot_byte_shift_write, local_rot_ptr_reload_read,

    trans_mask_ptr_read, sample_out_trans_write,
    trans_mask_byte_read, local_trans_byte_write, local_trans_ptr_write, local_trans_end_write,
    trans_ctx_mask_read, trans_node_mask_ptr_read, trans_node_mask_word_read,
    trans_ctx_map_read, trans_node_map_ptr_read, trans_mapped_idx_read, trans_dst_count_read,
    trans_dst_xforms_read, trans_decode_fn_read,
    trans_ctx_root_read, trans_root_z_scale_read, trans_sample_tz_mul_read, trans_sample_tz_write,
    trans_sample_tx_read, trans_dst_tx_sub_read, trans_weight_x_read, trans_dst_tx_add_read,
    local_trans_byte_reload_read, trans_dst_tx_write,
    trans_sample_ty_read, trans_dst_ty_sub_read, trans_weight_y_read, trans_dst_ty_add_read, trans_dst_ty_write,
    trans_sample_tz_read, trans_dst_tz_sub_read, trans_weight_z_read, trans_dst_tz_add_read, trans_dst_tz_write,
    trans_cursor_read, local_ncount_trans_read, trans_cursor_write, local_trans_end_reload_read,
    local_trans_byte_shift_write, local_trans_ptr_reload_read,

    scale_mask_ptr_read, sample_out_scale_write,
    scale_mask_byte_read, local_scale_byte_write, local_scale_ptr_write, local_scale_end_write,
    scale_ctx_mask_read, scale_node_mask_ptr_read, scale_node_mask_word_read,
    scale_ctx_map_read, scale_node_map_ptr_read, scale_mapped_idx_read, scale_dst_count_read,
    scale_dst_xforms_read, scale_decode_fn_read,
    scale_sample_read, scale_dst_sub_read, scale_weight_read, scale_dst_add_read,
    local_scale_byte_reload_read, scale_dst_write,
    scale_cursor_read, local_ncount_scale_read, scale_cursor_write, local_scale_end_reload_read,
    local_scale_byte_shift_write, local_scale_ptr_reload_read,
};

enum class Outcome : unsigned {
    empty_nodes,
    masks_all_zero,
    blended_channels,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.prologue(frame_bytes);
    const std::uint32_t ncnt = memory.load32(node_count_read, node_count_global);
    const bool has_nodes = frame.push_saved_and_cmp_gt_zero(ncnt);
    const std::uint32_t rot_mp_init = memory.load32(rot_mask_ptr_read, rot_mask_ptr_global);
    memory.store32(local_ncount_write, frame.esp_off(0x1cu), ncnt);
    memory.store32(rot_cursor_zero_write, rot_cursor_global, 0u);
    memory.store32(trans_cursor_zero_write, trans_cursor_global, 0u);
    memory.store32(scale_cursor_zero_write, scale_cursor_global, 0u);
    memory.store32(sample_out_rot_write, sample_out_ptr_global, sample_buf_global);

    bool any_active = false;
    if (has_nodes) {
        std::uint32_t rot_mp = rot_mp_init;
        do {
            const std::uint8_t mb = memory.load8(rot_mask_byte_read, rot_mp);
            const auto [next_mp, nz] = frame.inc_edi_and_test_byte(rot_mp, mb);
            rot_mp = next_mp;
            memory.store32(local_rot_byte_write, frame.esp_off(0x24u), mb);
            memory.store32(local_rot_ptr_write, frame.esp_off(0x18u), rot_mp);
            if (!nz) {
                frame.advance_esi_skip(mask_group_bits);
            } else {
                const auto [end_i, enter] = frame.compute_group_end_esi(mask_group_bits);
                memory.store32(local_rot_end_write, frame.esp_off(0x20u), end_i);
                if (enter) {
                    do {
                        if (frame.is_low_bit_set()) {
                            any_active = true;
                            const std::uint32_t ctx = memory.load32(rot_ctx_mask_read, graph_ctx_global);
                            const std::uint32_t nmask = memory.load32(rot_node_mask_ptr_read, ctx + offsetof(GraphBlendContext, node_mask_ptr));
                            const std::uint32_t mw_addr = frame.prep_node_mask_addr_esi(nmask);
                            const std::uint32_t mw = memory.load32(rot_node_mask_word_read, mw_addr);
                            if (frame.test_mask_ebx(mw)) {
                                const std::uint32_t ctx2 = memory.load32(rot_ctx_map_read, graph_ctx_global);
                                const std::uint32_t nmap = memory.load32(rot_node_map_ptr_read, ctx2 + offsetof(GraphBlendContext, node_map_ptr));
                                const std::uint16_t midx = memory.load16(rot_mapped_idx_read, nmap + frame.esi_val() * 2u);
                                if (frame.is_mapped_nonneg_eax(midx)) {
                                    const std::uint32_t dcnt = memory.load32(rot_dst_count_read, dst_count_global);
                                    if (frame.is_eax_lt(dcnt)) {
                                        const std::uint32_t xbase = memory.load32(rot_dst_xforms_read, dst_xforms_global);
                                        const std::uint32_t xptr = frame.compute_xform_eax(xbase, node_xform_shift);
                                        memory.store32(local_rot_xform_write, frame.esp_off(0x2cu), xptr);
                                        const std::uint32_t fn = memory.load32(rot_decode_fn_read, rot_decode_fn_global);
                                        frame.call_rot_decode(fn);

                                        const std::uint32_t w_b = memory.load32(rot_weight_read, blend_weight_global);
                                        frame.set_xmm0(w_b);
                                        memory.store32(local_rot_weight_write, frame.esp_off(0x28u), frame.xmm0_bits());
                                        const std::uint32_t xptr1 = memory.load32(local_rot_xform_reload1_read, frame.esp_off(0x2cu));
                                        frame.set_ebx_sample_buf(sample_buf_global);
                                        const auto q0 = memory.load128(rot_dst_quat_read, xptr1);
                                        const auto q1 = memory.load128(rot_src_quat_read, sample_buf_global);
                                        frame.quat_dot_prep(q0, q1);
                                        const std::uint32_t w_r = memory.load32(local_rot_weight_reload_read, frame.esp_off(0x28u));
                                        frame.splat_weight_xmm3(w_r);
                                        const auto smask = memory.load128(rot_sign_mask_read, sign_mask_vec_global);
                                        const auto qout = frame.quat_nlerp_normalize(smask);
                                        const std::uint32_t xptr2 = memory.load32(local_rot_xform_reload2_read, frame.esp_off(0x2cu));
                                        memory.store128(rot_dst_quat_write, xptr2, qout);
                                        (void)memory.load32(local_rot_byte_reload_read, frame.esp_off(0x24u));
                                    }
                                }
                            }
                            const std::uint32_t rcur = memory.load32(rot_cursor_read, rot_cursor_global);
                            (void)memory.load32(local_ncount_rot_read, frame.esp_off(0x1cu));
                            const std::uint32_t rnext = frame.inc_eax(rcur);
                            memory.store32(rot_cursor_write, rot_cursor_global, rnext);
                            (void)memory.load32(local_rot_end_reload_read, frame.esp_off(0x20u));
                        }
                        const auto [sh_b, more_b] = frame.advance_rot_inner();
                        memory.store32(local_rot_byte_shift_write, frame.esp_off(0x24u), sh_b);
                        if (!more_b) break;
                    } while (true);
                    rot_mp = memory.load32(local_rot_ptr_reload_read, frame.esp_off(0x18u));
                }
            }
        } while (frame.more_rot_outer());
    }

    // Pass 2: Translations (0x288ff1).
    const std::uint32_t trans_mp_init = memory.load32(trans_mask_ptr_read, trans_mask_ptr_global);
    const bool has_trans = frame.prep_pass2_and_check();
    memory.store32(sample_out_trans_write, sample_out_ptr_global, sample_buf_global);
    if (has_trans) {
        std::uint32_t trans_mp = trans_mp_init;
        do {
            const std::uint8_t mb = memory.load8(trans_mask_byte_read, trans_mp);
            const auto [next_mp, nz] = frame.inc_esi_and_test_byte(trans_mp, mb);
            trans_mp = next_mp;
            memory.store32(local_trans_byte_write, frame.esp_off(0x20u), mb);
            memory.store32(local_trans_ptr_write, frame.esp_off(0x18u), trans_mp);
            if (!nz) {
                frame.advance_ebx_skip(mask_group_bits);
            } else {
                const auto [end_i, enter] = frame.compute_group_end_ebx(mask_group_bits);
                memory.store32(local_trans_end_write, frame.esp_off(0x24u), end_i);
                if (enter) {
                    do {
                        if (frame.is_low_bit_set()) {
                            any_active = true;
                            const std::uint32_t ctx = memory.load32(trans_ctx_mask_read, graph_ctx_global);
                            const std::uint32_t nmask = memory.load32(trans_node_mask_ptr_read, ctx + offsetof(GraphBlendContext, node_mask_ptr));
                            const std::uint32_t mw_addr = frame.prep_node_mask_addr_ebx(nmask);
                            const std::uint32_t mw = memory.load32(trans_node_mask_word_read, mw_addr);
                            if (frame.test_mask_edi(mw)) {
                                const std::uint32_t ctx2 = memory.load32(trans_ctx_map_read, graph_ctx_global);
                                const std::uint32_t nmap = memory.load32(trans_node_map_ptr_read, ctx2 + offsetof(GraphBlendContext, node_map_ptr));
                                const std::uint16_t midx = memory.load16(trans_mapped_idx_read, nmap + frame.ebx_val() * 2u);
                                if (frame.is_mapped_nonneg_esi(midx)) {
                                    const std::uint32_t dcnt = memory.load32(trans_dst_count_read, dst_count_global);
                                    if (frame.is_esi_lt(dcnt)) {
                                        const std::uint32_t xbase = memory.load32(trans_dst_xforms_read, dst_xforms_global);
                                        const std::uint32_t xptr = frame.compute_xform_esi(xbase, node_xform_shift);
                                        const std::uint32_t fn = memory.load32(trans_decode_fn_read, trans_decode_fn_global);
                                        frame.call_trans_decode(fn);

                                        if (frame.is_root_node_ebx()) {
                                            const std::uint32_t ctx_r = memory.load32(trans_ctx_root_read, graph_ctx_global);
                                            const std::uint32_t rzs = memory.load32(trans_root_z_scale_read, ctx_r + offsetof(GraphBlendContext, root_z_scale_bits));
                                            const std::uint32_t stz = memory.load32(trans_sample_tz_mul_read, sample_tz_global);
                                            frame.mul_root_z(rzs, stz);
                                            memory.store32(trans_sample_tz_write, sample_tz_global, frame.xmm0_bits());
                                        }

                                        const std::uint32_t stx = memory.load32(trans_sample_tx_read, sample_tx_global);
                                        const std::uint32_t dtx1 = memory.load32(trans_dst_tx_sub_read, xptr + offsetof(NodeTransform, tx_bits));
                                        const std::uint32_t wx = memory.load32(trans_weight_x_read, blend_weight_global);
                                        const std::uint32_t dtx2 = memory.load32(trans_dst_tx_add_read, xptr + offsetof(NodeTransform, tx_bits));
                                        frame.lerp_xmm0(stx, dtx1, wx, dtx2);
                                        (void)memory.load32(local_trans_byte_reload_read, frame.esp_off(0x20u));
                                        memory.store32(trans_dst_tx_write, xptr + offsetof(NodeTransform, tx_bits), frame.xmm0_bits());

                                        const std::uint32_t sty = memory.load32(trans_sample_ty_read, sample_ty_global);
                                        const std::uint32_t dty1 = memory.load32(trans_dst_ty_sub_read, xptr + offsetof(NodeTransform, ty_bits));
                                        const std::uint32_t wy = memory.load32(trans_weight_y_read, blend_weight_global);
                                        const std::uint32_t dty2 = memory.load32(trans_dst_ty_add_read, xptr + offsetof(NodeTransform, ty_bits));
                                        frame.lerp_xmm0(sty, dty1, wy, dty2);
                                        memory.store32(trans_dst_ty_write, xptr + offsetof(NodeTransform, ty_bits), frame.xmm0_bits());

                                        const std::uint32_t stz2 = memory.load32(trans_sample_tz_read, sample_tz_global);
                                        const std::uint32_t dtz1 = memory.load32(trans_dst_tz_sub_read, xptr + offsetof(NodeTransform, tz_bits));
                                        const std::uint32_t wz = memory.load32(trans_weight_z_read, blend_weight_global);
                                        const std::uint32_t dtz2 = memory.load32(trans_dst_tz_add_read, xptr + offsetof(NodeTransform, tz_bits));
                                        frame.lerp_xmm0(stz2, dtz1, wz, dtz2);
                                        memory.store32(trans_dst_tz_write, xptr + offsetof(NodeTransform, tz_bits), frame.xmm0_bits());
                                    }
                                }
                            }
                            const std::uint32_t tcur = memory.load32(trans_cursor_read, trans_cursor_global);
                            (void)memory.load32(local_ncount_trans_read, frame.esp_off(0x1cu));
                            const std::uint32_t tnext = frame.inc_eax(tcur);
                            memory.store32(trans_cursor_write, trans_cursor_global, tnext);
                            (void)memory.load32(local_trans_end_reload_read, frame.esp_off(0x24u));
                        }
                        const auto [sh_b, more_b] = frame.advance_ebx_inner();
                        memory.store32(local_trans_byte_shift_write, frame.esp_off(0x20u), sh_b);
                        if (!more_b) break;
                    } while (true);
                    trans_mp = memory.load32(local_trans_ptr_reload_read, frame.esp_off(0x18u));
                }
            }
        } while (frame.more_ebx_outer());
    }

    // Pass 3: Scales (0x28914b).
    const std::uint32_t scale_mp_init = memory.load32(scale_mask_ptr_read, scale_mask_ptr_global);
    const bool has_scale = frame.prep_pass3_and_check();
    memory.store32(sample_out_scale_write, sample_out_ptr_global, sample_buf_global);
    if (has_scale) {
        std::uint32_t scale_mp = scale_mp_init;
        do {
            const std::uint8_t mb = memory.load8(scale_mask_byte_read, scale_mp);
            const auto [next_mp, nz] = frame.inc_esi_and_test_byte(scale_mp, mb);
            scale_mp = next_mp;
            memory.store32(local_scale_byte_write, frame.esp_off(0x20u), mb);
            memory.store32(local_scale_ptr_write, frame.esp_off(0x18u), scale_mp);
            if (!nz) {
                frame.advance_ebx_skip(mask_group_bits);
            } else {
                const auto [end_i, enter] = frame.compute_group_end_ebx(mask_group_bits);
                memory.store32(local_scale_end_write, frame.esp_off(0x24u), end_i);
                if (enter) {
                    do {
                        if (frame.is_low_bit_set()) {
                            any_active = true;
                            const std::uint32_t ctx = memory.load32(scale_ctx_mask_read, graph_ctx_global);
                            const std::uint32_t nmask = memory.load32(scale_node_mask_ptr_read, ctx + offsetof(GraphBlendContext, node_mask_ptr));
                            const std::uint32_t mw_addr = frame.prep_node_mask_addr_ebx(nmask);
                            const std::uint32_t mw = memory.load32(scale_node_mask_word_read, mw_addr);
                            if (frame.test_mask_edi(mw)) {
                                const std::uint32_t ctx2 = memory.load32(scale_ctx_map_read, graph_ctx_global);
                                const std::uint32_t nmap = memory.load32(scale_node_map_ptr_read, ctx2 + offsetof(GraphBlendContext, node_map_ptr));
                                const std::uint16_t midx = memory.load16(scale_mapped_idx_read, nmap + frame.ebx_val() * 2u);
                                if (frame.is_mapped_nonneg_eax(midx)) {
                                    const std::uint32_t dcnt = memory.load32(scale_dst_count_read, dst_count_global);
                                    if (frame.is_eax_lt(dcnt)) {
                                        const std::uint32_t xbase = memory.load32(scale_dst_xforms_read, dst_xforms_global);
                                        const std::uint32_t xptr = frame.compute_xform_eax_to_esi(xbase, node_xform_shift);
                                        const std::uint32_t fn = memory.load32(scale_decode_fn_read, scale_decode_fn_global);
                                        frame.call_scale_decode(fn);

                                        const std::uint32_t ss = memory.load32(scale_sample_read, sample_scale_global);
                                        const std::uint32_t ds1 = memory.load32(scale_dst_sub_read, xptr + offsetof(NodeTransform, scale_bits));
                                        const std::uint32_t ws = memory.load32(scale_weight_read, blend_weight_global);
                                        const std::uint32_t ds2 = memory.load32(scale_dst_add_read, xptr + offsetof(NodeTransform, scale_bits));
                                        frame.lerp_xmm0(ss, ds1, ws, ds2);
                                        (void)memory.load32(local_scale_byte_reload_read, frame.esp_off(0x20u));
                                        memory.store32(scale_dst_write, xptr + offsetof(NodeTransform, scale_bits), frame.xmm0_bits());
                                    }
                                }
                            }
                            const std::uint32_t scur = memory.load32(scale_cursor_read, scale_cursor_global);
                            (void)memory.load32(local_ncount_scale_read, frame.esp_off(0x1cu));
                            const std::uint32_t snext = frame.inc_eax(scur);
                            memory.store32(scale_cursor_write, scale_cursor_global, snext);
                            (void)memory.load32(local_scale_end_reload_read, frame.esp_off(0x24u));
                        }
                        const auto [sh_b, more_b] = frame.advance_ebx_inner();
                        memory.store32(local_scale_byte_shift_write, frame.esp_off(0x20u), sh_b);
                        if (!more_b) break;
                    } while (true);
                    scale_mp = memory.load32(local_scale_ptr_reload_read, frame.esp_off(0x18u));
                }
            }
        } while (frame.more_ebx_outer());
    }

    frame.finish();
    if (!has_nodes) return Outcome::empty_nodes;
    return any_active ? Outcome::blended_channels : Outcome::masks_all_zero;
}

} // namespace anim_channel_blend_pass
} // namespace halo2::native_anim_channel_blend_pass

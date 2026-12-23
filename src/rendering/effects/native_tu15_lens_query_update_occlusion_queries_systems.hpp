#pragma once
// Pure native domain logic for lens flare occlusion query update loop (20750).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_update_occlusion_queries {

inline constexpr std::uint32_t kOcclusionEnabledFlagAddr = 0x52dfd8u;
inline constexpr std::uint32_t kOcclusionActiveFlagAddr = 0x52dfd9u;
inline constexpr std::uint32_t kActivePlayerIndexAddr = 0x532094u;
inline constexpr std::uint32_t kRenderFrameCounterAddr = 0x4922c0u;
inline constexpr std::uint32_t kPlayerLastFrameTableAddr = 0x532084u;
inline constexpr std::uint32_t kQueryCountAddr = 0x531fbcu;
inline constexpr std::uint32_t kQueryIssuedBitmaskAddr = 0x531fc0u;
inline constexpr std::uint32_t kQueryVisCursorStartAddr = 0x52dfdfu;
inline constexpr std::uint32_t kQueryEntryStride = 0x20u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kScale255Addr = 0x46a26cu;
inline constexpr std::uint32_t kMax255Addr = 0x46a148u;

inline constexpr std::uint32_t kReadVisibilityResultTarget = 0x402710u;
inline constexpr std::uint32_t kFtolTarget = 0x32cc0cu;
inline constexpr std::uint32_t kReleaseQueryTarget = 0x20e30u;

struct LensQuerySlot {
    std::uint8_t header_bytes[3];
    std::uint8_t visibility_u8;
    std::uint16_t flags_and_link;
    std::uint16_t total_pixels;
    std::uint32_t tag_handle;
};
static_assert(offsetof(LensQuerySlot, visibility_u8) == 3u);
static_assert(offsetof(LensQuerySlot, flags_and_link) == 4u);
static_assert(offsetof(LensQuerySlot, total_pixels) == 6u);
static_assert(offsetof(LensQuerySlot, tag_handle) == 8u);

namespace lens_query_update_occlusion_queries {

enum class Access : unsigned {
    enabled_flag_r,
    active_flag_r,
    player_index_r,
    frame_counter_r,
    player_last_frame_r,
    local_frame_w,
    local_player_w,
    query_count_init_r,
    local_ring_w,
    local_handle_init_w,
    local_ring_reload_r,
    entry_hdr_r,
    entry_flags_r,
    issued_mask_r,
    local_passed_zero_w,
    entry_total_px_r,
    local_passed_r,
    one_const_r,
    scale_255_r,
    local_vis_zero_w,
    max_255_r,
    local_vis_max_w,
    local_vis_val_w,
    local_vis_fp_r,
    entry_hdr_mode_r,
    entry_vis_direct_w,
    entry_flags_fade_r,
    entry_tag_handle_r,
    tag_table_ptr_r,
    tag_def_ptr_r,
    tag_fade_flags_r,
    entry_vis_cur_r,
    entry_vis_down_w,
    entry_vis_blend_w,
    entry_vis_min_r,
    entry_vis_min1_w,
    entry_vis_minkeep_w,
    entry_vis_zero_w,
    local_handle_r,
    query_count_loop_r,
    local_player_reload_r,
    local_handle_w,
    local_frame_end_r,
    player_last_frame_w,
};

enum class Outcome : unsigned {
    disabled_or_stale_frame,
    empty_query_list,
    updated_queries,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint8_t en = memory.load8(Access::enabled_flag_r, kOcclusionEnabledFlagAddr);
    adapter.enter_frame();
    if (!adapter.is_nonzero_u8(en)) {
        adapter.epilog_early_no_ebx();
        return Outcome::disabled_or_stale_frame;
    }
    const std::uint8_t act = memory.load8(Access::active_flag_r, kOcclusionActiveFlagAddr);
    if (!adapter.is_nonzero_u8(act)) {
        adapter.epilog_early_no_ebx();
        return Outcome::disabled_or_stale_frame;
    }
    const std::uint32_t player = memory.load32(Access::player_index_r, kActivePlayerIndexAddr);
    if (adapter.is_invalid_player(player)) {
        adapter.epilog_early_no_ebx();
        return Outcome::disabled_or_stale_frame;
    }
    const std::uint32_t frame = memory.load32(Access::frame_counter_r, kRenderFrameCounterAddr);
    adapter.push_ebx_save_player(player);
    const std::uint32_t last_frame = memory.load32(Access::player_last_frame_r, kPlayerLastFrameTableAddr + player * 4u);
    const bool frame_advanced = adapter.cmp_frame_gt(frame, last_frame);
    memory.store32(Access::local_frame_w, adapter.esp_off(0x18u), frame);
    memory.store32(Access::local_player_w, adapter.esp_off(0x10u), player);
    if (!frame_advanced) {
        adapter.epilog_stale_frame();
        return Outcome::disabled_or_stale_frame;
    }

    const std::uint32_t ring = adapter.compute_ring_slot_push_esi(frame);
    const std::uint32_t qcount = memory.load32(Access::query_count_init_r, kQueryCountAddr);
    const bool has_queries = adapter.push_edi_check_count(qcount);
    memory.store32(Access::local_ring_w, adapter.esp_off(0x1cu), ring);
    if (!has_queries) {
        adapter.pop_edi();
        memory.store32(Access::player_last_frame_w, kPlayerLastFrameTableAddr + player * 4u, frame);
        adapter.epilog_after_store();
        return Outcome::empty_query_list;
    }

    adapter.push_ebp_init_cursor(ring);
    memory.store32(Access::local_handle_init_w, adapter.esp_off(0x18u), ring);

    std::uint32_t cur_ring = ring;
    std::uint32_t cur_player = player;
    std::uint32_t idx = 0u;
    std::uint32_t cursor = kQueryVisCursorStartAddr;
    bool first = true;

    for (;;) {
        if (!first) {
            cur_ring = memory.load32(Access::local_ring_reload_r, adapter.esp_off(0x20u));
        }
        first = false;

        const std::uint32_t hdr = memory.load32(Access::entry_hdr_r, cursor - 3u);
        if (adapter.matches_player(hdr, cur_player)) {
            const std::uint8_t eflags = memory.load8(Access::entry_flags_r, cursor + 1u);
            if (!adapter.flag_bit1_set(eflags)) {
                adapter.call_release_query(idx);
            } else {
                const std::uint32_t mask_word_idx = adapter.compute_mask_index(cur_ring, idx);
                const std::uint32_t bit = adapter.compute_mask_bit(idx);
                const std::uint32_t mask_word = memory.load32(Access::issued_mask_r, kQueryIssuedBitmaskAddr + mask_word_idx * 4u);
                memory.store32(Access::local_passed_zero_w, adapter.esp_off(0x14u), 0u);
                if (adapter.bit_is_set(bit, mask_word)) {
                    if (adapter.call_read_visibility_ok()) {
                        const std::uint16_t tot_px = memory.load16(Access::entry_total_px_r, cursor + 3u);
                        if (!adapter.is_total_px_positive(tot_px)) {
                            memory.store8(Access::entry_vis_zero_w, cursor, 0u);
                        } else {
                            const std::uint32_t passed = memory.load32(Access::local_passed_r, adapter.esp_off(0x14u));
                            const bool clamp_lo1 = adapter.div_ratio_check_neg(passed, tot_px);
                            if (!clamp_lo1) {
                                const std::uint32_t one_b = memory.load32(Access::one_const_r, kOneFloatAddr);
                                adapter.clamp_ratio_one(one_b);
                            }
                            const std::uint32_t s255 = memory.load32(Access::scale_255_r, kScale255Addr);
                            if (adapter.mul_255_is_neg(s255)) {
                                memory.store32(Access::local_vis_zero_w, adapter.esp_off(0x10u), adapter.xmm1_bits());
                            } else {
                                const std::uint32_t m255 = memory.load32(Access::max_255_r, kMax255Addr);
                                const bool below_max = adapter.cmp_below_max255(m255);
                                memory.store32(Access::local_vis_max_w, adapter.esp_off(0x10u), adapter.xmm1_bits());
                                if (below_max) {
                                    memory.store32(Access::local_vis_val_w, adapter.esp_off(0x10u), adapter.xmm0_bits());
                                }
                            }
                            const std::uint32_t fvis = memory.load32(Access::local_vis_fp_r, adapter.esp_off(0x10u));
                            const std::uint32_t ivis = adapter.fp_push_and_ftol(fvis);
                            const std::uint32_t hdr2 = memory.load32(Access::entry_hdr_mode_r, cursor - 3u);
                            if (adapter.is_direct_write_mode(hdr2, ivis)) {
                                memory.store8(Access::entry_vis_direct_w, cursor, static_cast<std::uint8_t>(ivis));
                            } else {
                                const std::uint32_t fword = memory.load32(Access::entry_flags_fade_r, cursor + 1u);
                                adapter.init_fade_flags(fword);
                                if (adapter.fade_type_ge_60(fword)) {
                                    const std::uint32_t th = memory.load32(Access::entry_tag_handle_r, cursor + 5u);
                                    if (adapter.is_valid_tag(th)) {
                                        const std::uint32_t ttbl = memory.load32(Access::tag_table_ptr_r, kTagInstancesPtrAddr);
                                        const std::uint32_t toff = adapter.compute_tag_off(th);
                                        const std::uint32_t tdef = memory.load32(Access::tag_def_ptr_r, ttbl + toff + 8u);
                                        const std::uint16_t tf = memory.load16(Access::tag_fade_flags_r, tdef + 0x28u);
                                        adapter.extract_fade_bits(tf);
                                    }
                                }
                                const std::uint8_t cur_vis = memory.load8(Access::entry_vis_cur_r, cursor);
                                const int dir = adapter.compare_cur_vs_target(cur_vis, ivis);
                                if (dir > 0) {
                                    if (adapter.fast_fade_down()) {
                                        const std::uint8_t nv = adapter.blend_down_fast(cur_vis, ivis);
                                        memory.store8(Access::entry_vis_down_w, cursor, nv);
                                    } else {
                                        const std::uint8_t nv = adapter.blend_half(cur_vis, ivis);
                                        memory.store8(Access::entry_vis_blend_w, cursor, nv);
                                    }
                                } else if (dir < 0) {
                                    const std::uint8_t nv = adapter.fast_fade_up() ? adapter.blend_half(cur_vis, ivis) : adapter.blend_up_slow(cur_vis, ivis);
                                    memory.store8(Access::entry_vis_blend_w, cursor, nv);
                                }
                            }
                            if (adapter.passed_is_positive(passed)) {
                                const std::uint8_t vchk = memory.load8(Access::entry_vis_min_r, cursor);
                                if (adapter.is_below_one_u8(vchk)) {
                                    memory.store8(Access::entry_vis_min1_w, cursor, 1u);
                                } else {
                                    const std::uint8_t kept = adapter.zero_extend_al(vchk);
                                    memory.store8(Access::entry_vis_minkeep_w, cursor, kept);
                                }
                            }
                        }
                    }
                }
            }
        }

        const std::uint32_t h_cur = memory.load32(Access::local_handle_r, adapter.esp_off(0x18u));
        const std::uint32_t cnt_now = memory.load32(Access::query_count_loop_r, kQueryCountAddr);
        cur_player = memory.load32(Access::local_player_reload_r, adapter.esp_off(0x1cu));
        const std::uint32_t h_next = adapter.advance_loop(idx, h_cur, cursor, cnt_now);
        memory.store32(Access::local_handle_w, adapter.esp_off(0x18u), h_next);
        if (!adapter.loop_continues()) break;
    }

    const std::uint32_t frame_end = memory.load32(Access::local_frame_end_r, adapter.esp_off(0x24u));
    adapter.pop_ebp_edi();
    memory.store32(Access::player_last_frame_w, kPlayerLastFrameTableAddr + cur_player * 4u, frame_end);
    adapter.epilog_after_store();
    return Outcome::updated_queries;
}

} // namespace lens_query_update_occlusion_queries
} // namespace halo2::native_lens_query_update_occlusion_queries

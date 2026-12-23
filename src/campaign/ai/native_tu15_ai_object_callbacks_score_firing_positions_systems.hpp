#pragma once
// Pure native domain logic for AI firing-position visibility and direction scoring (268510).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_object_callbacks_score_firing_positions {

inline constexpr std::uint32_t kAreasTablePtrAddr = 0x50eef0u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kHalfFloatAddr = 0x46a0ccu;
inline constexpr std::uint32_t kDirScaleAddr = 0x46a51cu;
inline constexpr std::uint32_t kDirWeightAddr = 0x46a108u;
inline constexpr std::uint32_t kBaseScoreLowAddr = 0x46a100u;
inline constexpr std::uint32_t kRangeMaxAddr = 0x46a118u;
inline constexpr std::uint32_t kRangeScaleAddr = 0x46a130u;
inline constexpr std::uint32_t kLookupZoneTarget = 0x26c850u;
inline constexpr std::uint32_t kCheckAreaVisTarget = 0x1bec60u;

struct FiringEvalContext {
    std::uint32_t pad_00;
    std::uint8_t has_target_area;
    std::uint8_t pad_05[3];
    std::uint32_t target_area_handle;
    std::uint8_t pad_0c[5];
    std::uint8_t prefer_range;
    std::uint8_t pad_12[2];
    std::uint8_t keep_on_fail;
    std::uint8_t pad_15[3];
    std::uint32_t ideal_dist;
    std::uint8_t pad_1c[56];
    std::uint8_t check_dir0;
    std::uint8_t check_dir1;
    std::uint8_t pad_56[1474];
    std::uint8_t use_extra_scoring;
    std::uint8_t pad_619[79];
    std::uint8_t has_facing_vec;
    std::uint8_t pad_669[3];
    std::uint32_t facing_vec[3];
};
static_assert(offsetof(FiringEvalContext, has_target_area) == 0x4u);
static_assert(offsetof(FiringEvalContext, target_area_handle) == 0x8u);
static_assert(offsetof(FiringEvalContext, prefer_range) == 0x11u);
static_assert(offsetof(FiringEvalContext, keep_on_fail) == 0x14u);
static_assert(offsetof(FiringEvalContext, ideal_dist) == 0x18u);
static_assert(offsetof(FiringEvalContext, check_dir0) == 0x54u);
static_assert(offsetof(FiringEvalContext, check_dir1) == 0x55u);
static_assert(offsetof(FiringEvalContext, use_extra_scoring) == 0x618u);
static_assert(offsetof(FiringEvalContext, has_facing_vec) == 0x668u);
static_assert(offsetof(FiringEvalContext, facing_vec) == 0x66cu);

namespace ai_object_callbacks_score_firing_positions {

enum class Access : unsigned {
    arg_ctx_r,
    has_facing_r,
    init_area_w, init_c1_w, init_c2_w,
    init_vis_w, init_d1_w, init_d0_w,
    face_x_r, face_y_r, face_z_r,
    ctx_dir1_r, ctx_dir0_r,
    local_dir1_w, local_dir0_w,
    has_tgt_area_r, tgt_area_r, local_area_w,
    arg_count_r,
    c_one_r, c_half_r, c_dir_scale_r, c_dir_weight_r,
    arg_arr_r, loop_cnt_init_w,
    // loop
    check_area_r,
    item_area_idx_r,
    item_zone_arg_r,
    zone_area_id_r,
    cache1_r, cache2_r,
    area_handle_r, areas_tbl_r, areas_data_r, area_flags_r,
    vis_w, cache1_w, cache2_w,
    vis_reload_r,
    mark_rej_area_w, keep_area_r, clear_act_area_w,
    item_active_r,
    ctx_pref_range_r, c_base_low_r,
    ideal_dist_1_r, item_dist_1_r,
    ideal_dist_2_r, item_dist_2_r,
    ideal_dist_3_r, item_dist_3_r,
    score_1_r, score_1_w,
    use_extra_r,
    c_range_max_r, item_range_1_r, item_range_2_r, c_range_scale_r, score_2_w,
    alt_pref_range_r, mark_rej_range_w, keep_range_r, clear_act_range_w,
    local_dir0_r,
    d0_iz_r, d0_fz_r, d0_ix_r, d0_fx_r, d0_fy_r, d0_iy_r,
    mark_rej_d0_w, keep_d0_r, clear_act_d0_w,
    score_3_r, score_3_w,
    local_dir1_r,
    d1_iz_r, d1_fz_r, d1_iy_r, d1_fy_r, d1_ix_r, d1_fx_r,
    mark_rej_d1_w, keep_d1_r, clear_act_d1_w,
    score_4_r, score_4_w,
    loop_cnt_r, loop_cnt_w,
};

enum class Outcome : unsigned {
    empty_count,
    scored_positions,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter_prologue();
    const std::uint32_t ctx = memory.load32(Access::arg_ctx_r, adapter.esp_off(0x20u));
    const std::uint8_t hf = memory.load8(Access::has_facing_r, ctx + offsetof(FiringEvalContext, has_facing_vec));
    const bool has_facing = adapter.init_neg1_and_test(hf);
    memory.store32(Access::init_area_w, adapter.esp_off(0xcu), 0xffffffffu);
    memory.store32(Access::init_c1_w, adapter.esp_off(0x10u), 0xffffffffu);
    memory.store32(Access::init_c2_w, adapter.esp_off(0x14u), 0xffffffffu);
    memory.store8(Access::init_vis_w, adapter.esp_off(0x9u), 0u);
    memory.store8(Access::init_d1_w, adapter.esp_off(0xbu), 0u);
    memory.store8(Access::init_d0_w, adapter.esp_off(0xau), 0u);

    if (has_facing) {
        const std::uint32_t fx = memory.load32(Access::face_x_r, ctx + 0x66cu);
        const std::uint32_t fy = memory.load32(Access::face_y_r, ctx + 0x670u);
        const std::uint32_t fz = memory.load32(Access::face_z_r, ctx + 0x674u);
        if (adapter.facing_len2_gt_zero(fx, fy, fz)) {
            const std::uint8_t d1 = memory.load8(Access::ctx_dir1_r, ctx + 0x55u);
            const std::uint8_t d0 = memory.load8(Access::ctx_dir0_r, ctx + 0x54u);
            memory.store8(Access::local_dir1_w, adapter.esp_off(0xbu), d1);
            memory.store8(Access::local_dir0_w, adapter.esp_off(0xau), d0);
        }
    }

    const std::uint8_t hta = memory.load8(Access::has_tgt_area_r, ctx + 0x4u);
    if (adapter.test_u8_nz(hta)) {
        const std::uint32_t ta = memory.load32(Access::tgt_area_r, ctx + 0x8u);
        memory.store32(Access::local_area_w, adapter.esp_off(0xcu), ta);
    }

    const std::uint16_t cnt = memory.load16(Access::arg_count_r, adapter.esp_off(0x24u));
    if (adapter.count_le_zero(cnt)) {
        adapter.finish_empty();
        return Outcome::empty_count;
    }

    const std::uint32_t c_one = memory.load32(Access::c_one_r, kOneFloatAddr);
    const std::uint32_t c_half = memory.load32(Access::c_half_r, kHalfFloatAddr);
    const std::uint32_t c_dscale = memory.load32(Access::c_dir_scale_r, kDirScaleAddr);
    const std::uint32_t c_dw = memory.load32(Access::c_dir_weight_r, kDirWeightAddr);
    adapter.load_consts_and_push_loop_regs(c_one, c_half, c_dscale, c_dw);

    const std::uint32_t arr0 = memory.load32(Access::arg_arr_r, adapter.esp_off(0x30u));
    std::uint32_t item = adapter.init_loop_state(arr0, cnt);
    memory.store32(Access::loop_cnt_init_w, adapter.esp_off(0x2cu), std::uint32_t(cnt));

    bool first_iter = true;
    for (;;) {
        if (!first_iter) adapter.reset_ebp_neg1();
        first_iter = false;

        bool skip_item = false;
        const std::uint32_t area_h = memory.load32(Access::check_area_r, adapter.esp_off(0x14u));
        if (adapter.cmp_neq_ebp(area_h)) {
            const std::uint16_t aidx = memory.load16(Access::item_area_idx_r, item - 0x32u);
            bool reject = adapter.test_bh_sign(aidx);
            if (!reject) {
                const std::uint32_t zarg = memory.load32(Access::item_zone_arg_r, item - 0x34u);
                const std::uint32_t zptr = adapter.call_lookup_zone(zarg);
                if (adapter.test_eax_nz(zptr)) {
                    adapter.clear_ebp();
                    memory.load16(Access::zone_area_id_r, zptr + 0x10u);
                }
                const std::uint16_t c1 = memory.load16(Access::cache1_r, adapter.esp_off(0x18u));
                bool cache_hit = adapter.cmp_bx_eq(c1);
                if (cache_hit) {
                    const std::uint16_t c2 = memory.load16(Access::cache2_r, adapter.esp_off(0x1cu));
                    cache_hit = adapter.cmp_bp_eq(c2);
                }
                if (!cache_hit) {
                    const std::uint32_t ah = memory.load32(Access::area_handle_r, adapter.esp_off(0x14u));
                    const std::uint32_t tbl = memory.load32(Access::areas_tbl_r, kAreasTablePtrAddr);
                    const std::uint32_t data = memory.load32(Access::areas_data_r, tbl + 0x44u);
                    const std::uint32_t off = adapter.area_off(ah);
                    const std::uint32_t af = memory.load32(Access::area_flags_r, off + data + 8u);
                    const std::uint8_t vis = adapter.call_check_area_vis(af);
                    memory.store8(Access::vis_w, adapter.esp_off(0x11u), vis);
                    memory.store32(Access::cache1_w, adapter.esp_off(0x18u), adapter.ebx_val());
                    memory.store32(Access::cache2_w, adapter.esp_off(0x1cu), adapter.ebp_val());
                }
                const std::uint8_t vr = memory.load8(Access::vis_reload_r, adapter.esp_off(0x11u));
                reject = adapter.test_u8_nz(vr);
            }
            if (reject) {
                memory.store8(Access::mark_rej_area_w, item + 0x15u, 1u);
                const std::uint8_t kp = memory.load8(Access::keep_area_r, ctx + 0x14u);
                if (!adapter.test_u8_nz(kp)) {
                    memory.store8(Access::clear_act_area_w, item + 0x14u, 0u);
                    skip_item = true;
                }
            }
        }

        if (!skip_item) {
            const std::uint8_t act = memory.load8(Access::item_active_r, item + 0x14u);
            if (adapter.test_u8_nz(act)) {
                const std::uint8_t pr = memory.load8(Access::ctx_pref_range_r, ctx + 0x11u);
                const std::uint32_t blow = memory.load32(Access::c_base_low_r, kBaseScoreLowAddr);
                adapter.select_base_score(pr, blow);

                const std::uint32_t id1 = memory.load32(Access::ideal_dist_1_r, ctx + 0x18u);
                const std::uint32_t d1 = memory.load32(Access::item_dist_1_r, item - 0x20u);
                if (!adapter.half_ideal_gt_dist(id1, d1)) {
                    const std::uint32_t id2 = memory.load32(Access::ideal_dist_2_r, ctx + 0x18u);
                    const std::uint32_t d2 = memory.load32(Access::item_dist_2_r, item - 0x20u);
                    if (adapter.ideal_gt_dist(id2, d2)) {
                        const std::uint32_t id3 = memory.load32(Access::ideal_dist_3_r, ctx + 0x18u);
                        const std::uint32_t d3 = memory.load32(Access::item_dist_3_r, item - 0x20u);
                        adapter.lerp_dist_score(id3, d3);
                    } else {
                        adapter.zero_xmm1();
                    }
                }
                const std::uint32_t s1 = memory.load32(Access::score_1_r, item + 0x1cu);
                memory.store32(Access::score_1_w, item + 0x1cu, adapter.add_xmm1_to(s1));

                const std::uint8_t ue = memory.load8(Access::use_extra_r, ctx + 0x618u);
                if (adapter.test_u8_nz(ue)) {
                    const std::uint32_t rmax = memory.load32(Access::c_range_max_r, kRangeMaxAddr);
                    const std::uint32_t ir1 = memory.load32(Access::item_range_1_r, item - 0x10u);
                    bool cont_dirs = true;
                    if (adapter.gt_f32_load_xmm1(rmax, ir1)) {
                        const std::uint32_t ir2 = memory.load32(Access::item_range_2_r, item - 0x10u);
                        const std::uint32_t rsc = memory.load32(Access::c_range_scale_r, kRangeScaleAddr);
                        memory.store32(Access::score_2_w, item + 0x1cu, adapter.add_range_bonus(ir2, rsc));
                    } else {
                        const std::uint8_t apr = memory.load8(Access::alt_pref_range_r, ctx + 0x11u);
                        if (!adapter.test_u8_nz(apr)) {
                            memory.store8(Access::mark_rej_range_w, item + 0x15u, 1u);
                            const std::uint8_t kp = memory.load8(Access::keep_range_r, ctx + 0x14u);
                            if (!adapter.test_u8_nz(kp)) {
                                memory.store8(Access::clear_act_range_w, item + 0x14u, 0u);
                                cont_dirs = false;
                            }
                        }
                    }

                    if (cont_dirs) {
                        const std::uint8_t ld0 = memory.load8(Access::local_dir0_r, adapter.esp_off(0x12u));
                        bool cont_d1 = true;
                        if (adapter.test_u8_nz(ld0)) {
                            const std::uint32_t iz = memory.load32(Access::d0_iz_r, item + 0x4u);
                            const std::uint32_t fz = memory.load32(Access::d0_fz_r, ctx + 0x674u);
                            const std::uint32_t ix = memory.load32(Access::d0_ix_r, item - 0x4u);
                            const std::uint32_t fx = memory.load32(Access::d0_fx_r, ctx + 0x66cu);
                            const std::uint32_t fy = memory.load32(Access::d0_fy_r, ctx + 0x670u);
                            const std::uint32_t iy = memory.load32(Access::d0_iy_r, item + 0x0u);
                            bool add_s3 = true;
                            if (adapter.dot_d0_neg(iz, fz, ix, fx, fy, iy)) {
                                memory.store8(Access::mark_rej_d0_w, item + 0x15u, 1u);
                                const std::uint8_t kp = memory.load8(Access::keep_d0_r, ctx + 0x14u);
                                if (!adapter.test_u8_nz(kp)) {
                                    memory.store8(Access::clear_act_d0_w, item + 0x14u, 0u);
                                    add_s3 = false;
                                    cont_d1 = false;
                                }
                            } else {
                                adapter.scale_d0_bonus();
                            }
                            if (add_s3) {
                                const std::uint32_t s3 = memory.load32(Access::score_3_r, item + 0x1cu);
                                memory.store32(Access::score_3_w, item + 0x1cu, adapter.add_xmm1_to(s3));
                            }
                        }
                        if (cont_d1) {
                            const std::uint8_t ld1 = memory.load8(Access::local_dir1_r, adapter.esp_off(0x13u));
                            if (adapter.test_u8_nz(ld1)) {
                                const std::uint32_t iz = memory.load32(Access::d1_iz_r, item + 0x10u);
                                const std::uint32_t fz = memory.load32(Access::d1_fz_r, ctx + 0x674u);
                                const std::uint32_t iy = memory.load32(Access::d1_iy_r, item + 0xcu);
                                const std::uint32_t fy = memory.load32(Access::d1_fy_r, ctx + 0x670u);
                                const std::uint32_t ix = memory.load32(Access::d1_ix_r, item + 0x8u);
                                const std::uint32_t fx = memory.load32(Access::d1_fx_r, ctx + 0x66cu);
                                if (adapter.dot_d1_neg(iz, fz, iy, fy, ix, fx)) {
                                    memory.store8(Access::mark_rej_d1_w, item + 0x15u, 1u);
                                    const std::uint8_t kp = memory.load8(Access::keep_d1_r, ctx + 0x14u);
                                    if (!adapter.test_u8_nz(kp)) {
                                        memory.store8(Access::clear_act_d1_w, item + 0x14u, 0u);
                                    }
                                } else {
                                    adapter.scale_d1_bonus();
                                    const std::uint32_t s4 = memory.load32(Access::score_4_r, item + 0x1cu);
                                    memory.store32(Access::score_4_w, item + 0x1cu, adapter.add_xmm0_to(s4));
                                }
                            }
                        }
                    }
                }
            }
        }

        const std::uint32_t lc = memory.load32(Access::loop_cnt_r, adapter.esp_off(0x2cu));
        const std::uint32_t nxt = adapter.advance_loop(lc);
        item = adapter.esi_val();
        memory.store32(Access::loop_cnt_w, adapter.esp_off(0x2cu), nxt);
        if (adapter.loop_done()) break;
    }

    adapter.finish_loop();
    return Outcome::scored_positions;
}

} // namespace ai_object_callbacks_score_firing_positions
} // namespace halo2::native_ai_object_callbacks_score_firing_positions

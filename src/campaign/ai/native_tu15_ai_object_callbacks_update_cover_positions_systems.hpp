#pragma once
// Pure native domain logic for AI cover position projection and edge offset update (268140).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_object_callbacks_update_cover_positions {

inline constexpr std::uint32_t kBspGlobalsPtrAddr = 0x4ecc18u;
inline constexpr std::uint32_t kRayLenScaleAddr = 0x46a0dcu;
inline constexpr std::uint32_t kCoverPullbackAddr = 0x44a8a0u;
inline constexpr std::uint32_t kLateralShiftAddr = 0x46a130u;
inline constexpr std::uint32_t kScoreBonusAddr = 0x46a120u;
inline constexpr std::uint32_t kStaticDotMinAddr = 0x46a794u;

inline constexpr std::uint32_t kNavRaycastTarget = 0x2762a0u;
inline constexpr std::uint32_t kProjectToNavEdgeTarget = 0x2a74c0u;
inline constexpr std::uint32_t kGetStaticPosTarget = 0x218960u;
inline constexpr std::uint32_t kGetStaticFacingTarget = 0x218a40u;
inline constexpr std::uint32_t kApplyCoverOffsetTarget = 0x218780u;

struct CoverEvalContext {
    std::uint16_t mode;
    std::uint8_t pad_02[0x53];
    std::uint8_t enabled;
    std::uint8_t pad_56[0xe];
    std::uint32_t static_cover_array;
    std::uint8_t pad_68[0x5b0];
    std::uint8_t allow_peek_offset;
};
static_assert(offsetof(CoverEvalContext, mode) == 0x0u);
static_assert(offsetof(CoverEvalContext, enabled) == 0x55u);
static_assert(offsetof(CoverEvalContext, static_cover_array) == 0x64u);
static_assert(offsetof(CoverEvalContext, allow_peek_offset) == 0x618u);

namespace ai_object_callbacks_update_cover_positions {

enum class Access : unsigned {
    arg_ctx_init_r,
    ctx_enabled_r,
    arg_count_r,
    arg_arr_r,
    loop_cnt_init_w,
    // loop
    item_active_r,
    item_obj_r,
    obj_flags_r,
    item_kind_flags_r,
    // dynamic path (bit7 == 0)
    bsp_ptr_r, bsp_nav_cnt_r, bsp_nav_ptr_r,
    ray_scale_r, item_dir_x_r, obj_sector_r, ray_dx_w,
    item_dir_y_r, ray_dy_w,
    item_dir_z_r, ray_dz_w,
    ray_hit_flag_r, ray_edge_idx_r, nav_edges_ptr_r, nav_edge_flags_r,
    item_obj_reload_r, proj_clamp_kind_r,
    // static path (bit7 != 0)
    static_ctx_r, static_arr_r,
    item_static_idx_r, static_dir_z_r, static_dir_x_r,
    st_nx_r, st_nx_w, st_ny_r, st_nz_r, st_nx_reload_r,
    st_nz_w, st_nz_reload_r, st_ny_w, st_ny_reload_r, static_dir_y_r,
    static_dot_min_r,
    static_clear_kind_w,
    st_obj_tag1_r, st_obj_reload_r, st_obj_tag2_r, st_kind_r, st_kind_w,
    // commit cover (L268266)
    commit_kind_flags_r, item_score_r, score_bonus_r, item_clamp_kind_w,
    pos_x_r, out_pos_x_w, pos_y_r, out_pos_y_w, pos_z_r, out_pos_z_w,
    nrm_x_r, out_nrm_x_w, nrm_y_r, out_nrm_y_w, nrm_z_r, out_nrm_z_w,
    item_score_w,
    peek_ctx_r, ctx_allow_peek_r, ctx_mode_r,
    pullback_r, p_nx_r, p_ny_r, p_px_r, p_nz_r, p_py_r, p_pz_r,
    off_x_init_w, off_y_init_w, off_z_init_w,
    lat_shift_add_r, off_x_add_w, off_y_add_w,
    lat_shift_sub_r, off_x_sub_w, off_y_sub_w,
    off_z_final_w,
    apply_obj_r, apply_obj_tag_r,
    loop_cnt_r, loop_cnt_w,
};

enum class Outcome : unsigned {
    disabled_or_empty,
    processed_positions,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t ctx0 = memory.load32(Access::arg_ctx_init_r, adapter.esp_off(0x8u));
    const std::uint8_t en = memory.load8(Access::ctx_enabled_r, ctx0 + offsetof(CoverEvalContext, enabled));
    if (!adapter.enter_and_check_enabled(en)) {
        adapter.finish_early();
        return Outcome::disabled_or_empty;
    }
    const std::uint16_t cnt = memory.load16(Access::arg_count_r, adapter.esp_off(0x60u));
    if (adapter.count_le_zero(cnt)) {
        adapter.finish_early();
        return Outcome::disabled_or_empty;
    }

    adapter.push_ebx_ebp();
    const std::uint32_t arr0 = memory.load32(Access::arg_arr_r, adapter.esp_off(0x6cu));
    std::uint32_t item = adapter.init_loop_regs(arr0, cnt);
    memory.store32(Access::loop_cnt_init_w, adapter.esp_off(0x74u), std::uint32_t(cnt));

    for (;;) {
        const std::uint8_t act = memory.load8(Access::item_active_r, item + 0x8u);
        bool enter_commit = false;
        std::uint8_t clamp_kind = 0u;
        if (adapter.test_u8_nz(act)) {
            const std::uint32_t obj = memory.load32(Access::item_obj_r, item - 0x44u);
            const std::uint8_t ofl = memory.load8(Access::obj_flags_r, obj + 0xeu);
            if (adapter.test_u8_mask(ofl, 0x10u)) {
                const std::uint8_t kfl = memory.load8(Access::item_kind_flags_r, item - 0x3du);
                if (!adapter.test_u8_mask(kfl, 0x80u)) {
                    const std::uint32_t bsp = memory.load32(Access::bsp_ptr_r, kBspGlobalsPtrAddr);
                    const std::uint32_t ncnt = memory.load32(Access::bsp_nav_cnt_r, bsp + 0xc4u);
                    if (adapter.test_i32_gt_zero(ncnt)) {
                        const std::uint32_t nptr = memory.load32(Access::bsp_nav_ptr_r, bsp + 0xc8u);
                        if (adapter.test_edi_nz(nptr)) {
                            const std::uint32_t rsc = memory.load32(Access::ray_scale_r, kRayLenScaleAddr);
                            const std::uint32_t dx = memory.load32(Access::item_dir_x_r, item - 0x4u);
                            const std::uint32_t sec = memory.load32(Access::obj_sector_r, obj + 0x14u);
                            adapter.ray_prep_x(rsc, dx, sec);
                            memory.store32(Access::ray_dx_w, adapter.esp_off(0x3cu), adapter.xmm1_bits());
                            const std::uint32_t dy = memory.load32(Access::item_dir_y_r, item + 0x0u);
                            adapter.ray_prep_y(dy);
                            memory.store32(Access::ray_dy_w, adapter.esp_off(0x48u), adapter.xmm1_bits());
                            const std::uint32_t dz = memory.load32(Access::item_dir_z_r, item + 0x4u);
                            adapter.ray_prep_z(dz, obj, nptr);
                            memory.store32(Access::ray_dz_w, adapter.esp_off(0x54u), adapter.xmm1_bits());
                            if (adapter.call_nav_raycast()) {
                                const std::uint8_t hit = memory.load8(Access::ray_hit_flag_r, adapter.esp_off(0x40u));
                                if (adapter.test_u8_nz(hit)) {
                                    const std::uint32_t eidx = memory.load32(Access::ray_edge_idx_r, adapter.esp_off(0x54u));
                                    if (adapter.cmp_eax_neq_ffff(eidx)) {
                                        const std::uint32_t nedges = memory.load32(Access::nav_edges_ptr_r, nptr + 0xcu);
                                        const std::uint32_t eoff = adapter.shift_edge_idx(eidx);
                                        const std::uint8_t efl = memory.load8(Access::nav_edge_flags_r, nedges + eoff + 5u);
                                        if (adapter.test_u8_mask(efl, 0x8u)) {
                                            const std::uint32_t obj2 = memory.load32(Access::item_obj_reload_r, item - 0x44u);
                                            if (adapter.call_project_to_nav_edge(obj2, nptr)) {
                                                clamp_kind = memory.load8(Access::proj_clamp_kind_r, adapter.esp_off(0x70u));
                                                enter_commit = true;
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                } else {
                    const std::uint32_t sctx = memory.load32(Access::static_ctx_r, adapter.esp_off(0x6cu));
                    const std::uint32_t sarr = memory.load32(Access::static_arr_r, sctx + 0x64u);
                    if (adapter.test_eax_nz(sarr)) {
                        const std::uint16_t sidx = memory.load16(Access::item_static_idx_r, item - 0x40u);
                        const std::uint32_t sdz = memory.load32(Access::static_dir_z_r, item + 0x4u);
                        const std::uint32_t sdx = memory.load32(Access::static_dir_x_r, item - 0x4u);
                        const std::uint32_t entry = adapter.calc_static_entry(sarr, sidx, sdz, sdx);
                        const std::uint32_t nvec = adapter.set_ecx_off(entry, 0x54u);
                        const std::uint32_t snx = memory.load32(Access::st_nx_r, nvec + 0u);
                        memory.store32(Access::st_nx_w, adapter.esp_off(0x10u), snx);
                        const std::uint32_t sny = memory.load32(Access::st_ny_r, nvec + 4u);
                        const std::uint32_t snz = memory.load32(Access::st_nz_r, nvec + 8u);
                        const std::uint32_t snx_r = memory.load32(Access::st_nx_reload_r, adapter.esp_off(0x10u));
                        adapter.mul_xmm1_nx(snx_r);
                        memory.store32(Access::st_nz_w, adapter.esp_off(0x18u), snz);
                        const std::uint32_t snz_r = memory.load32(Access::st_nz_reload_r, adapter.esp_off(0x18u));
                        adapter.mul_add_xmm0_nz(snz_r);
                        memory.store32(Access::st_ny_w, adapter.esp_off(0x14u), sny);
                        const std::uint32_t sny_r = memory.load32(Access::st_ny_reload_r, adapter.esp_off(0x14u));
                        const std::uint32_t sdy = memory.load32(Access::static_dir_y_r, item + 0x0u);
                        const std::uint32_t dmin = memory.load32(Access::static_dot_min_r, kStaticDotMinAddr);
                        if (adapter.static_dot_le_min(sny_r, sdy, dmin)) {
                            memory.store16(Access::static_clear_kind_w, item + 0x18u, 0u);
                        } else {
                            adapter.set_ecx_off(entry, 0x60u);
                            const std::uint16_t t1 = memory.load16(Access::st_obj_tag1_r, obj + 0xcu);
                            if (adapter.call_get_static_pos(t1)) {
                                const std::uint32_t obj3 = memory.load32(Access::st_obj_reload_r, item - 0x44u);
                                const std::uint16_t t2 = memory.load16(Access::st_obj_tag2_r, obj3 + 0xcu);
                                if (adapter.call_get_static_facing(t2)) {
                                    clamp_kind = memory.load8(Access::st_kind_r, item + 0x18u);
                                    memory.store8(Access::st_kind_w, adapter.esp_off(0x70u), clamp_kind);
                                    enter_commit = true;
                                }
                            }
                        }
                    }
                }
            }
        }

        if (enter_commit && adapter.test_u8_nz(clamp_kind)) {
            const std::uint8_t kfl2 = memory.load8(Access::commit_kind_flags_r, item - 0x3du);
            const std::uint32_t cur_sc = memory.load32(Access::item_score_r, item + 0x10u);
            const std::uint32_t sbon = memory.load32(Access::score_bonus_r, kScoreBonusAddr);
            const std::uint16_t ck16 = adapter.prep_commit_cover(kfl2, cur_sc, sbon, clamp_kind);
            memory.store16(Access::item_clamp_kind_w, item + 0x18u, ck16);

            const std::uint32_t px = memory.load32(Access::pos_x_r, adapter.esp_off(0x28u));
            const std::uint32_t dst_p = adapter.set_edx_off(item, 0x1cu);
            memory.store32(Access::out_pos_x_w, dst_p + 0u, px);
            const std::uint32_t py = memory.load32(Access::pos_y_r, adapter.esp_off(0x2cu));
            memory.store32(Access::out_pos_y_w, dst_p + 4u, py);
            const std::uint32_t pz = memory.load32(Access::pos_z_r, adapter.esp_off(0x30u));
            memory.store32(Access::out_pos_z_w, dst_p + 8u, pz);

            const std::uint32_t nx = memory.load32(Access::nrm_x_r, adapter.esp_off(0x10u));
            const std::uint32_t dst_n = adapter.set_edx_off(item, 0x28u);
            memory.store32(Access::out_nrm_x_w, dst_n + 0u, nx);
            const std::uint32_t ny = memory.load32(Access::nrm_y_r, adapter.esp_off(0x14u));
            memory.store32(Access::out_nrm_y_w, dst_n + 4u, ny);
            const std::uint32_t nz = memory.load32(Access::nrm_z_r, adapter.esp_off(0x18u));
            memory.store32(Access::out_nrm_z_w, dst_n + 8u, nz);

            memory.store32(Access::item_score_w, item + 0x10u, adapter.xmm0_bits());
            if (!adapter.flags_nz_bit7()) {
                const std::uint32_t pctx = memory.load32(Access::peek_ctx_r, adapter.esp_off(0x6cu));
                const std::uint8_t ap = memory.load8(Access::ctx_allow_peek_r, pctx + 0x618u);
                if (adapter.test_u8_nz(ap)) {
                    const std::uint16_t md = memory.load16(Access::ctx_mode_r, pctx + 0x0u);
                    if (adapter.mode_is_0_or_3(md) && adapter.al_is_1_or_2()) {
                        const std::uint32_t pb = memory.load32(Access::pullback_r, kCoverPullbackAddr);
                        const std::uint32_t pnx = memory.load32(Access::p_nx_r, adapter.esp_off(0x10u));
                        const std::uint32_t pny = memory.load32(Access::p_ny_r, adapter.esp_off(0x14u));
                        const std::uint32_t ppx = memory.load32(Access::p_px_r, adapter.esp_off(0x28u));
                        const std::uint32_t pnz = memory.load32(Access::p_nz_r, adapter.esp_off(0x18u));
                        const std::uint32_t ppy = memory.load32(Access::p_py_r, adapter.esp_off(0x2cu));
                        const std::uint32_t ppz = memory.load32(Access::p_pz_r, adapter.esp_off(0x30u));
                        const bool is_kind1 = adapter.compute_pullback_and_dec1(pb, pnx, pny, ppx, pnz, ppy, ppz);
                        memory.store32(Access::off_x_init_w, adapter.esp_off(0x1cu), adapter.xmm2_bits());
                        memory.store32(Access::off_y_init_w, adapter.esp_off(0x20u), adapter.xmm3_bits());
                        memory.store32(Access::off_z_init_w, adapter.esp_off(0x24u), adapter.xmm4_bits());
                        if (is_kind1) {
                            const std::uint32_t ls = memory.load32(Access::lat_shift_sub_r, kLateralShiftAddr);
                            adapter.apply_lateral_sub(ls);
                            memory.store32(Access::off_x_sub_w, adapter.esp_off(0x1cu), adapter.xmm2_bits());
                            memory.store32(Access::off_y_sub_w, adapter.esp_off(0x20u), adapter.xmm3_bits());
                            memory.store32(Access::off_z_final_w, adapter.esp_off(0x24u), adapter.xmm4_bits());
                        } else if (adapter.dec2_is_zero()) {
                            const std::uint32_t ls = memory.load32(Access::lat_shift_add_r, kLateralShiftAddr);
                            adapter.apply_lateral_add(ls);
                            memory.store32(Access::off_x_add_w, adapter.esp_off(0x1cu), adapter.xmm0_bits());
                            memory.store32(Access::off_y_add_w, adapter.esp_off(0x20u), adapter.xmm1_bits());
                            memory.store32(Access::off_z_final_w, adapter.esp_off(0x24u), adapter.xmm4_bits());
                        }
                        const std::uint32_t aobj = memory.load32(Access::apply_obj_r, item - 0x44u);
                        const std::uint16_t atag = memory.load16(Access::apply_obj_tag_r, aobj + 0xcu);
                        adapter.call_apply_cover_offset(atag, item);
                    }
                }
            }
        }

        const std::uint32_t lc = memory.load32(Access::loop_cnt_r, adapter.esp_off(0x74u));
        const std::uint32_t nxt = adapter.advance_loop(lc);
        item = adapter.ebp_val();
        memory.store32(Access::loop_cnt_w, adapter.esp_off(0x74u), nxt);
        if (adapter.loop_done()) break;
    }

    adapter.finish_loop();
    return Outcome::processed_positions;
}

} // namespace ai_object_callbacks_update_cover_positions
} // namespace halo2::native_ai_object_callbacks_update_cover_positions

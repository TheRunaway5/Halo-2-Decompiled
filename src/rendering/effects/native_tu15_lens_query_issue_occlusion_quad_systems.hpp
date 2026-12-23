#pragma once
// Pure native domain logic for GPU occlusion-test lens flare quad submission (2E520).
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_query_issue_occlusion_quad {

inline constexpr std::uint32_t kNormalUnpackScaleAddr = 0x46a268u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kHalfFloatAddr = 0x46a0ccu;
inline constexpr std::uint32_t kScaleTbl2Addr = 0x46a130u;
inline constexpr std::uint32_t kScaleTbl3Addr = 0x46a1d8u;
inline constexpr std::uint32_t kScaleTbl4Addr = 0x46a4b0u;
inline constexpr std::uint32_t kScaleTbl5Addr = 0x46a388u;
inline constexpr std::uint32_t kScaleTbl6Addr = 0x46a384u;
inline constexpr std::uint32_t kBillboardOffsetScaleAddr = 0x46a51cu;
inline constexpr std::uint32_t kCameraFwdXAddr = 0x4c65ccu;
inline constexpr std::uint32_t kCameraFwdYAddr = 0x4c65d0u;
inline constexpr std::uint32_t kCameraFwdZAddr = 0x4c65d4u;
inline constexpr std::uint32_t kMinScreenRadiusAddr = 0x46a11cu;
inline constexpr std::uint32_t kMaxScreenRadiusAddr = 0x46a270u;
inline constexpr std::uint32_t kMaxQuadAreaAddr = 0x46a9b4u;
inline constexpr std::uint32_t kMaxDepthClampAddr = 0x46a250u;
inline constexpr std::uint32_t kD3dDeviceGlobalPtrAddr = 0x411568u;
inline constexpr std::uint32_t kPushBufferMinSpaceAddr = 0x412728u;

inline constexpr std::uint32_t kProjectViewportTarget = 0x48af0u;
inline constexpr std::uint32_t kFloorDoubleTarget = 0x32b199u;
inline constexpr std::uint32_t kFlushDirtyStatesTarget = 0x40b080u;
inline constexpr std::uint32_t kFlushPushBufferTarget = 0x404bc0u;
inline constexpr std::uint32_t kEndVisibilityQueryTarget = 0x405560u;

struct LensOcclusionQuadDesc {
    std::uint32_t tag_handle;
    std::uint32_t position_bits[3];
    std::uint8_t packed_normal[3];
    std::uint8_t pad_13;
    std::uint32_t radius_scale_bits;
};
static_assert(offsetof(LensOcclusionQuadDesc, position_bits) == 0x4u);
static_assert(offsetof(LensOcclusionQuadDesc, packed_normal) == 0x10u);
static_assert(offsetof(LensOcclusionQuadDesc, radius_scale_bits) == 0x14u);

namespace lens_query_issue_occlusion_quad {

enum class Access : unsigned {
    arg_desc_r,
    desc_tag_r,
    desc_pos_x_r,
    unpack_scale_r,
    one_const_r,
    local_pos_x_w,
    desc_pos_y_r,
    desc_pos_z_r,
    local_pos_z_w,
    desc_norm_x_r,
    desc_norm_y_r,
    desc_norm_z_r,
    local_pos_y_w,
    tag_table_ptr_r,
    tag_def_1_r,
    tag_flags_1_r,
    desc_rad_scale_r,
    tag_def_2_r,
    tag_flags_2_r,
    arg_cam_flags_r,
    cam_flags_val_r,
    tag_radius_r,
    tag_scale_idx_r,
    tbl_0_w,
    tbl_1_r, tbl_1_w,
    tbl_2_r, tbl_2_w,
    tbl_3_r, tbl_3_w,
    tbl_4_r, tbl_4_w,
    tbl_5_r, tbl_5_w,
    tbl_6_r, tbl_6_w,
    tbl_pick_r,
    tag_offset_mode_r,
    bb_scale_r,
    pos_x_bb_r,
    pos_z_bb_r,
    pos_x_bb_w,
    pos_z_bb_w,
    cam_fwd_x_r,
    pos_x_cam_r,
    pos_x_cam_w,
    cam_fwd_z_r,
    pos_z_cam_r,
    cam_fwd_y_r,
    pos_z_cam_w,
    pos_y_upd_r,
    pos_y_upd_w,
    min_rad_r,
    rad_x_r,
    max_rad_r,
    rad_x_min_w,
    rad_x_max_w,
    rad_y_r,
    rad_y_min_w,
    rad_y_max_w,
    scr_x_sub_r,
    rad_x_sub_r,
    floor_x0_arg_w,
    x0_spill_w,
    scr_y_sub_r,
    rad_y_sub_r,
    floor_y0_arg_w,
    y0_spill_w,
    scr_x_add_r,
    rad_x_add_r,
    floor_x1_arg_w,
    x1_spill_w,
    scr_y_add_r,
    rad_y_add_r,
    floor_y1_arg_w,
    x1_area_r,
    x0_area_r,
    y1_spill_w,
    y1_area_r,
    y0_area_r,
    area_out_w,
    max_area_r,
    scr_z_r,
    max_depth_r,
    scr_z_zero_w,
    scr_z_max_w,
    scr_w_r,
    scr_w_zero_w,
    scr_w_max_w,
    dev_ptr_0_r,
    pb_put_0_r,
    pb_lim_0_r,
    pb_min_0_r,
    pb_begin_cmd_w,
    pb_begin_arg_w,
    dev_flags_r,
    pb_put_0_w,
    dev_flags_w,
    dev_ptr_v0_r,
    pb_put_v0_r,
    pb_lim_v0_r,
    pb_min_v0_r,
    v0_x_r, v0_x_w,
    v0_y_r, v0_y_w,
    v0_z_r, v0_z_w,
    v0_w_r, v0_cmd_w, v0_w_w,
    pb_put_v0_w,
    dev_ptr_v1_r,
    pb_put_v1_r,
    pb_lim_v1_r,
    pb_min_v1_r,
    v1_x_r, v1_x_w,
    v1_y_r, v1_y_w,
    v1_z_r, v1_z_w,
    v1_w_r, v1_cmd_w, v1_w_w,
    pb_put_v1_w,
    dev_ptr_v2_r,
    pb_put_v2_r,
    pb_lim_v2_r,
    pb_min_v2_r,
    v2_x_r, v2_x_w,
    v2_y_r, v2_y_w,
    v2_z_r, v2_z_w,
    v2_w_r, v2_cmd_w, v2_w_w,
    pb_put_v2_w,
    dev_ptr_v3_r,
    pb_put_v3_r,
    pb_lim_v3_r,
    pb_min_v3_r,
    v3_x_r, v3_x_w,
    v3_y_r, v3_y_w,
    v3_z_r, v3_z_w,
    v3_w_r, v3_cmd_w, v3_w_w,
    pb_put_v3_w,
    area_final_r,
};

enum class Outcome : unsigned {
    rejected_invalid_or_culled,
    rejected_offscreen_or_area,
    submitted_quad,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter();
    const std::uint32_t desc = memory.load32(Access::arg_desc_r, adapter.esp_off(0x3cu));
    const std::uint32_t tag_h = memory.load32(Access::desc_tag_r, desc + 0u);
    const std::uint32_t pos_ptr = adapter.push_ebx_esi_pos_ptr(desc);
    const std::uint32_t px = memory.load32(Access::desc_pos_x_r, pos_ptr + 0u);
    const std::uint32_t unp = memory.load32(Access::unpack_scale_r, kNormalUnpackScaleAddr);
    const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatAddr);
    adapter.load_unpack_consts(unp, one);
    memory.store32(Access::local_pos_x_w, adapter.esp_off(0x10u), px);
    const std::uint32_t py = memory.load32(Access::desc_pos_y_r, pos_ptr + 4u);
    const std::uint32_t pz = memory.load32(Access::desc_pos_z_r, pos_ptr + 8u);
    memory.store32(Access::local_pos_z_w, adapter.esp_off(0x18u), pz);

    const std::uint8_t nx = memory.load8(Access::desc_norm_x_r, desc + 0x10u);
    adapter.cvtsi_xmm0(nx);
    const std::uint8_t ny = memory.load8(Access::desc_norm_y_r, desc + 0x11u);
    adapter.cvtsi_xmm1(ny);
    const std::uint8_t nz = memory.load8(Access::desc_norm_z_r, desc + 0x12u);
    const std::uint32_t tag_idx = adapter.cvtsi_xmm2_and_tag_idx(nz, tag_h);
    memory.store32(Access::local_pos_y_w, adapter.esp_off(0x14u), py);

    const std::uint32_t ttbl = memory.load32(Access::tag_table_ptr_r, kTagInstancesPtrAddr);
    const std::uint32_t tdef1 = memory.load32(Access::tag_def_1_r, ttbl + adapter.shift_tag_off(tag_idx) + 8u);
    adapter.push_edi_zero();
    const std::uint8_t tf1 = memory.load8(Access::tag_flags_1_r, tdef1 + 0x28u);
    if (adapter.unpack_normal_and_test_scaled(tf1)) {
        const std::uint32_t rs = memory.load32(Access::desc_rad_scale_r, desc + 0x14u);
        adapter.set_xmm4_bits(rs);
    } else {
        adapter.copy_xmm3_to_xmm4();
    }

    if (adapter.is_invalid_tag(tag_h)) {
        adapter.epilog_rejected();
        return Outcome::rejected_invalid_or_culled;
    }
    const std::uint32_t tdef2 = memory.load32(Access::tag_def_2_r, ttbl + adapter.shift_tag_off_ecx(tag_idx) + 8u);
    const std::uint8_t tf2 = memory.load8(Access::tag_flags_2_r, tdef2 + 0x28u);
    if (adapter.flag_bit1_set(tf2)) {
        adapter.epilog_rejected();
        return Outcome::rejected_invalid_or_culled;
    }

    const std::uint32_t cam_flags_ptr = memory.load32(Access::arg_cam_flags_r, adapter.esp_off(0x44u));
    const std::uint32_t cam_flags = memory.load32(Access::cam_flags_val_r, cam_flags_ptr);
    const std::uint32_t tag_rad = memory.load32(Access::tag_radius_r, tdef2 + 0x10u);
    if (adapter.apply_rad_scale_and_check_mode(cam_flags, tag_rad)) {
        const std::uint16_t sidx = memory.load16(Access::tag_scale_idx_r, tdef2 + 0x16u);
        memory.store32(Access::tbl_0_w, adapter.esp_off(0x24u), adapter.xmm3_bits());
        memory.store32(Access::tbl_1_w, adapter.esp_off(0x28u), adapter.load_xmm3(memory.load32(Access::tbl_1_r, kHalfFloatAddr)));
        memory.store32(Access::tbl_2_w, adapter.esp_off(0x2cu), adapter.load_xmm3(memory.load32(Access::tbl_2_r, kScaleTbl2Addr)));
        memory.store32(Access::tbl_3_w, adapter.esp_off(0x30u), adapter.load_xmm3(memory.load32(Access::tbl_3_r, kScaleTbl3Addr)));
        memory.store32(Access::tbl_4_w, adapter.esp_off(0x34u), adapter.load_xmm3(memory.load32(Access::tbl_4_r, kScaleTbl4Addr)));
        memory.store32(Access::tbl_5_w, adapter.esp_off(0x38u), adapter.load_xmm3(memory.load32(Access::tbl_5_r, kScaleTbl5Addr)));
        memory.store32(Access::tbl_6_w, adapter.esp_off(0x3cu), adapter.load_xmm3(memory.load32(Access::tbl_6_r, kScaleTbl6Addr)));
        const std::uint32_t sx_idx = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(sidx)));
        const std::uint32_t factor = memory.load32(Access::tbl_pick_r, adapter.esp_off(0x24u) + sx_idx * 4u);
        adapter.mul_xmm7_by_factor(factor);
    }

    const std::uint16_t omode = memory.load16(Access::tag_offset_mode_r, tdef2 + 0x14u);
    const int mode_sel = adapter.classify_offset_mode(omode);
    if (mode_sel == 0) {
        const std::uint32_t cfx = memory.load32(Access::cam_fwd_x_r, kCameraFwdXAddr);
        const std::uint32_t px0 = memory.load32(Access::pos_x_cam_r, adapter.esp_off(0x14u));
        memory.store32(Access::pos_x_cam_w, adapter.esp_off(0x14u), adapter.offset_cam_x(cfx, px0));
        const std::uint32_t cfz = memory.load32(Access::cam_fwd_z_r, kCameraFwdZAddr);
        const std::uint32_t pz0 = memory.load32(Access::pos_z_cam_r, adapter.esp_off(0x1cu));
        const std::uint32_t cfy = memory.load32(Access::cam_fwd_y_r, kCameraFwdYAddr);
        memory.store32(Access::pos_z_cam_w, adapter.esp_off(0x1cu), adapter.offset_cam_zy(cfz, pz0, cfy));
        const std::uint32_t py0 = memory.load32(Access::pos_y_upd_r, adapter.esp_off(0x18u));
        memory.store32(Access::pos_y_upd_w, adapter.esp_off(0x18u), adapter.add_xmm1_y(py0));
    } else if (mode_sel == 1) {
        const std::uint32_t bbs = memory.load32(Access::bb_scale_r, kBillboardOffsetScaleAddr);
        const std::uint32_t px0 = memory.load32(Access::pos_x_bb_r, adapter.esp_off(0x14u));
        const std::uint32_t pz0 = memory.load32(Access::pos_z_bb_r, adapter.esp_off(0x1cu));
        adapter.offset_bb_xz(bbs, px0, pz0);
        memory.store32(Access::pos_x_bb_w, adapter.esp_off(0x14u), adapter.xmm0_bits());
        adapter.offset_bb_y();
        memory.store32(Access::pos_z_bb_w, adapter.esp_off(0x1cu), adapter.xmm2_bits());
        const std::uint32_t py0 = memory.load32(Access::pos_y_upd_r, adapter.esp_off(0x18u));
        memory.store32(Access::pos_y_upd_w, adapter.esp_off(0x18u), adapter.add_xmm1_y(py0));
    }

    if (!adapter.call_project_viewport()) {
        adapter.epilog_rejected();
        return Outcome::rejected_offscreen_or_area;
    }

    const std::uint32_t minr = memory.load32(Access::min_rad_r, kMinScreenRadiusAddr);
    const std::uint32_t rx = memory.load32(Access::rad_x_r, adapter.esp_off(0xcu));
    const std::uint32_t maxr = memory.load32(Access::max_rad_r, kMaxScreenRadiusAddr);
    const int cx = adapter.clamp_rad_first(minr, rx, maxr);
    if (cx < 0) memory.store32(Access::rad_x_min_w, adapter.esp_off(0xcu), adapter.xmm0_bits());
    else if (cx > 0) memory.store32(Access::rad_x_max_w, adapter.esp_off(0xcu), adapter.xmm2_bits());

    const std::uint32_t ry = memory.load32(Access::rad_y_r, adapter.esp_off(0x10u));
    const int cy = adapter.clamp_rad_second(ry);
    if (cy < 0) memory.store32(Access::rad_y_min_w, adapter.esp_off(0x10u), adapter.xmm0_bits());
    else if (cy > 0) memory.store32(Access::rad_y_max_w, adapter.esp_off(0x10u), adapter.xmm2_bits());

    // Floor 4 screen corners via CRT 32b199
    const std::uint32_t sx1 = memory.load32(Access::scr_x_sub_r, adapter.esp_off(0x24u));
    adapter.fp_push_and_sub_esp8(sx1);
    const std::uint32_t rx1 = memory.load32(Access::rad_x_sub_r, adapter.esp_off(0x14u));
    memory.write64_bits(Access::floor_x0_arg_w, adapter.esp_off(0x0u), adapter.fp_sub_double_spill(rx1));
    memory.store32(Access::x0_spill_w, adapter.esp_off(0x1cu), adapter.call_floor_and_single_spill(0x2e740u, 0x2e745u));

    const std::uint32_t sy1 = memory.load32(Access::scr_y_sub_r, adapter.esp_off(0x30u));
    const std::uint32_t ry1 = memory.load32(Access::rad_y_sub_r, adapter.esp_off(0x18u));
    memory.write64_bits(Access::floor_y0_arg_w, adapter.esp_off(0x0u), adapter.fp_push_sub_double_spill(sy1, ry1));
    memory.store32(Access::y0_spill_w, adapter.esp_off(0x24u), adapter.call_floor_and_single_spill(0x2e754u, 0x2e759u));

    const std::uint32_t sx2 = memory.load32(Access::scr_x_add_r, adapter.esp_off(0x2cu));
    const std::uint32_t rx2 = memory.load32(Access::rad_x_add_r, adapter.esp_off(0x14u));
    memory.write64_bits(Access::floor_x1_arg_w, adapter.esp_off(0x0u), adapter.fp_push_add_double_spill(sx2, rx2));
    memory.store32(Access::x1_spill_w, adapter.esp_off(0x20u), adapter.call_floor_and_single_spill(0x2e768u, 0x2e76du));

    const std::uint32_t sy2 = memory.load32(Access::scr_y_add_r, adapter.esp_off(0x30u));
    const std::uint32_t ry2 = memory.load32(Access::rad_y_add_r, adapter.esp_off(0x18u));
    memory.write64_bits(Access::floor_y1_arg_w, adapter.esp_off(0x0u), adapter.fp_push_add_double_spill(sy2, ry2));
    adapter.call_floor_only(0x2e77cu, 0x2e781u);

    const std::uint32_t x1 = memory.load32(Access::x1_area_r, adapter.esp_off(0x20u));
    const std::uint32_t x0 = memory.load32(Access::x0_area_r, adapter.esp_off(0x1cu));
    adapter.sub_x_area(x1, x0);
    memory.store32(Access::y1_spill_w, adapter.esp_off(0x28u), adapter.fp_pop_single_spill());
    const std::uint32_t y1 = memory.load32(Access::y1_area_r, adapter.esp_off(0x28u));
    const std::uint32_t y0 = memory.load32(Access::y0_area_r, adapter.esp_off(0x24u));
    const bool area_pos = adapter.compute_area_add_esp8(y1, y0);
    memory.store32(Access::area_out_w, adapter.esp_off(0x48u), adapter.xmm0_bits());
    if (!area_pos) {
        adapter.epilog_rejected();
        return Outcome::rejected_offscreen_or_area;
    }
    const std::uint32_t max_a = memory.load32(Access::max_area_r, kMaxQuadAreaAddr);
    if (adapter.area_exceeds_max(max_a)) {
        adapter.epilog_rejected();
        return Outcome::rejected_offscreen_or_area;
    }

    const std::uint32_t sz = memory.load32(Access::scr_z_r, adapter.esp_off(0x2cu));
    const std::uint32_t max_d = memory.load32(Access::max_depth_r, kMaxDepthClampAddr);
    const int cz = adapter.clamp_depth_first(sz, max_d);
    if (cz < 0) memory.store32(Access::scr_z_zero_w, adapter.esp_off(0x2cu), adapter.xmm1_bits());
    else if (cz > 0) memory.store32(Access::scr_z_max_w, adapter.esp_off(0x2cu), adapter.xmm0_bits());

    const std::uint32_t sw = memory.load32(Access::scr_w_r, adapter.esp_off(0x30u));
    const int cw = adapter.clamp_depth_second(sw);
    if (cw < 0) memory.store32(Access::scr_w_zero_w, adapter.esp_off(0x30u), adapter.xmm1_bits());
    else if (cw > 0) memory.store32(Access::scr_w_max_w, adapter.esp_off(0x30u), adapter.xmm0_bits());

    // Begin GPU occlusion quad
    const std::uint32_t dev0 = memory.load32(Access::dev_ptr_0_r, kD3dDeviceGlobalPtrAddr);
    adapter.call_flush_dirty_states();
    std::uint32_t put0 = memory.load32(Access::pb_put_0_r, dev0 + 0u);
    const std::uint32_t lim0 = memory.load32(Access::pb_lim_0_r, dev0 + 4u);
    if (adapter.needs_flush(put0, lim0)) {
        put0 = adapter.flush_pb_ecx(memory.load32(Access::pb_min_0_r, kPushBufferMinSpaceAddr), 0x2e826u, 0x2e827u, 0x2e82cu);
    }
    memory.store32(Access::pb_begin_cmd_w, put0 + 0u, 0x417fcu);
    memory.store32(Access::pb_begin_arg_w, put0 + 4u, 7u);
    const std::uint32_t dflags = memory.load32(Access::dev_flags_r, dev0 + 8u);
    const std::uint32_t next_p0 = adapter.advance_put_and_or_flag(put0, dflags);
    memory.store32(Access::pb_put_0_w, dev0 + 0u, next_p0);
    memory.store32(Access::dev_flags_w, dev0 + 8u, adapter.edx_val());

    auto emit_vertex = [&](Access a_dev, Access a_put, Access a_lim, Access a_min, bool use_edx,
                           std::uint32_t push_site, std::uint32_t call_site, std::uint32_t ret_site,
                           Access a_xr, std::uint32_t x_off, Access a_xw,
                           Access a_yr, std::uint32_t y_off, Access a_yw,
                           Access a_zr, Access a_zw, Access a_wr, Access a_cmdw, Access a_ww, Access a_putw) {
        const std::uint32_t dv = memory.load32(a_dev, kD3dDeviceGlobalPtrAddr);
        std::uint32_t p = memory.load32(a_put, dv + 0u);
        const std::uint32_t l = memory.load32(a_lim, dv + 4u);
        if (adapter.needs_flush(p, l)) {
            const std::uint32_t ms = memory.load32(a_min, kPushBufferMinSpaceAddr);
            p = use_edx ? adapter.flush_pb_edx(ms, push_site, call_site, ret_site)
                        : adapter.flush_pb_ecx(ms, push_site, call_site, ret_site);
        }
        memory.store32(a_xw, p + 4u, adapter.load_xmm0(memory.load32(a_xr, adapter.esp_off(x_off))));
        memory.store32(a_yw, p + 8u, adapter.load_xmm0(memory.load32(a_yr, adapter.esp_off(y_off))));
        memory.store32(a_zw, p + 0xcu, adapter.load_xmm0(memory.load32(a_zr, adapter.esp_off(0x2cu))));
        const std::uint32_t wv = adapter.load_xmm0(memory.load32(a_wr, adapter.esp_off(0x30u)));
        memory.store32(a_cmdw, p + 0u, 0x101a00u);
        memory.store32(a_ww, p + 0x10u, wv);
        memory.store32(a_putw, dv + 0u, adapter.advance_put_20(p));
    };

    emit_vertex(Access::dev_ptr_v0_r, Access::pb_put_v0_r, Access::pb_lim_v0_r, Access::pb_min_v0_r, true,
                0x2e860u, 0x2e861u, 0x2e866u,
                Access::v0_x_r, 0x14u, Access::v0_x_w, Access::v0_y_r, 0x1cu, Access::v0_y_w,
                Access::v0_z_r, Access::v0_z_w, Access::v0_w_r, Access::v0_cmd_w, Access::v0_w_w, Access::pb_put_v0_w);
    emit_vertex(Access::dev_ptr_v1_r, Access::pb_put_v1_r, Access::pb_lim_v1_r, Access::pb_min_v1_r, false,
                0x2e8b3u, 0x2e8b4u, 0x2e8b9u,
                Access::v1_x_r, 0x18u, Access::v1_x_w, Access::v1_y_r, 0x1cu, Access::v1_y_w,
                Access::v1_z_r, Access::v1_z_w, Access::v1_w_r, Access::v1_cmd_w, Access::v1_w_w, Access::pb_put_v1_w);
    emit_vertex(Access::dev_ptr_v2_r, Access::pb_put_v2_r, Access::pb_lim_v2_r, Access::pb_min_v2_r, true,
                0x2e906u, 0x2e907u, 0x2e90cu,
                Access::v2_x_r, 0x18u, Access::v2_x_w, Access::v2_y_r, 0x20u, Access::v2_y_w,
                Access::v2_z_r, Access::v2_z_w, Access::v2_w_r, Access::v2_cmd_w, Access::v2_w_w, Access::pb_put_v2_w);
    emit_vertex(Access::dev_ptr_v3_r, Access::pb_put_v3_r, Access::pb_lim_v3_r, Access::pb_min_v3_r, false,
                0x2e959u, 0x2e95au, 0x2e95fu,
                Access::v3_x_r, 0x14u, Access::v3_x_w, Access::v3_y_r, 0x20u, Access::v3_y_w,
                Access::v3_z_r, Access::v3_z_w, Access::v3_w_r, Access::v3_cmd_w, Access::v3_w_w, Access::pb_put_v3_w);

    adapter.call_end_visibility_query();
    const std::uint32_t area_f = memory.load32(Access::area_final_r, adapter.esp_off(0x48u));
    adapter.epilog_submitted(area_f);
    return Outcome::submitted_quad;
}

} // namespace lens_query_issue_occlusion_quad
} // namespace halo2::native_lens_query_issue_occlusion_quad

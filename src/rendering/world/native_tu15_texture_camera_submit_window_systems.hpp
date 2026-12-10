#pragma once
// Pure TU1.5 render camera window visibility/BSP/frustum submission (2B770).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_submit_window {

struct CameraWindowInputLayout {
    std::uint32_t reserved_00;
    std::uint32_t window_slot;
    std::uint32_t object_index;
    std::uint32_t position_xyz[3];
    std::uint32_t forward_xyz[3];
    std::uint32_t pad_24[4];
    float fov_radians;
    std::uint8_t pad_38[0x14];
    float z_near;
    float z_far;
    std::uint8_t pad_54[0x2c];
    std::uint32_t camera_copy_base;
    std::uint8_t pad_84[0x70];
    std::uint32_t window_bounds_base;
};
static_assert(offsetof(CameraWindowInputLayout, window_slot) == 0x4u);
static_assert(offsetof(CameraWindowInputLayout, object_index) == 0x8u);
static_assert(offsetof(CameraWindowInputLayout, position_xyz) == 0xcu);
static_assert(offsetof(CameraWindowInputLayout, forward_xyz) == 0x18u);
static_assert(offsetof(CameraWindowInputLayout, fov_radians) == 0x34u);
static_assert(offsetof(CameraWindowInputLayout, z_near) == 0x4cu);
static_assert(offsetof(CameraWindowInputLayout, z_far) == 0x50u);
static_assert(offsetof(CameraWindowInputLayout, camera_copy_base) == 0x80u);
static_assert(offsetof(CameraWindowInputLayout, window_bounds_base) == 0xf4u);

inline constexpr std::uint32_t default_plane_ptr_addr = 0x474c34u;
inline constexpr std::uint32_t default_vec_ptr_addr = 0x474c2cu;
inline constexpr std::uint32_t active_slot_addr = 0x4c6870u;
inline constexpr std::uint32_t slot_cluster_table_addr = 0x4c6874u;
inline constexpr std::uint32_t slot_leaf_table_addr = 0x4c6884u;
inline constexpr std::uint32_t object_table_addr = 0x4f54f0u;
inline constexpr std::uint32_t unit_table_ptr_addr = 0x4f54f4u;
inline constexpr std::uint32_t min_fov_threshold_addr = 0x46a0ecu;
inline constexpr std::uint32_t resolve_cluster_target = 0x2b700u;
inline constexpr std::uint32_t query_portal_clip_target = 0x14de90u;
inline constexpr std::uint32_t query_sky_clip_target = 0x1310f0u;
inline constexpr std::uint32_t compute_frustum_target = 0x2f950u;
inline constexpr std::uint32_t apply_unit_vis_target = 0x156e40u;
inline constexpr std::uint32_t render_scene_target = 0x2b9f0u;
inline constexpr std::uint32_t frame_bytes = 0x16cu;

enum class Access : unsigned {
    default_plane_ptr_read,
    plane_w0_read,
    plane_w1_read,
    win_arg_read,
    plane_w0_write,
    plane_w2_read,
    plane_w1_write,
    plane_w3_read,
    win_slot_read,
    active_slot_write,
    win_slot_reload,
    plane_w3_write,
    slot_leaf_read,
    plane_w2_write,
    slot_cluster_read,
    local_leaf_init_write,
    local_neg1_write,
    local_zero_f_write,
    local_zero_i_write,
    local_cluster_init_write,
    resolved_cluster_read,
    win_slot_store_cluster_read,
    resolved_leaf_read,
    slot_cluster_write,
    win_slot_store_leaf_read,
    slot_leaf_write,
    cluster_fallback_clear_write,
    cluster_fallback_set_write,
    default_vec_ptr_read,
    vec_x_read,
    vec_y_read,
    vec_z_read,
    local_vec_x_write,
    local_vec_z_write,
    local_clip_flag_init_write,
    local_vec_y_write,
    portal_flag_write,
    portal_flag_dword_read,
    clip_flag_read,
    clip_x_read,
    clip_y_read,
    clip_z_read,
    clip_x_write,
    clip_y_write,
    clip_z_write,
    sky_valid_read,
    win_zfar_read,
    sky_zfar_read,
    win_znear_read,
    win_zfar_write,
    win_object_read,
    obj_table_read,
    obj_entry_read,
    unit_table_ptr_read,
    unit_table_data_read,
    unit_vis_read,
    local_unit_vis_write,
    win_fov_read,
    fov_thresh_read,
    arg_portal_read,
    arg_clip_z_read,
    arg_win_obj_read,
    arg_cluster_read,
    arg_leaf_read,
    arg_flags2_read,
    arg_win_slot_read,
    arg_extra_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.alloc_frame(frame_bytes);
        const auto plane_ptr = mem.template read<4>(Access::default_plane_ptr_read, default_plane_ptr_addr);
        const auto pw0 = mem.template read<4>(Access::plane_w0_read, plane_ptr);
        const auto pw1 = mem.template read<4>(Access::plane_w1_read, plane_ptr + 4u);
        mem.zero_xmm0_push_ebx_ebp();
        const auto win = mem.template read<4>(Access::win_arg_read, mem.esp_off(0x178u));
        mem.template write<4>(Access::plane_w0_write, mem.esp_off(0x40u), pw0);
        const auto pw2 = mem.template read<4>(Access::plane_w2_read, plane_ptr + 8u);
        mem.template write<4>(Access::plane_w1_write, mem.esp_off(0x44u), pw1);
        const auto pw3 = mem.template read<4>(Access::plane_w3_read, plane_ptr + 0xcu);
        const auto slot = mem.template read<4>(Access::win_slot_read, win + 4u);
        mem.template write<4>(Access::active_slot_write, active_slot_addr, slot);
        const auto slot2 = mem.template read<4>(Access::win_slot_reload, win + 4u);
        const auto slot_off = mem.shift_slot_and_push_esi(slot2);
        mem.template write<4>(Access::plane_w3_write, mem.esp_off(0x50u), pw3);
        const auto cached_leaf = mem.template read<4>(Access::slot_leaf_read, slot_leaf_table_addr + slot_off);
        mem.template write<4>(Access::plane_w2_write, mem.esp_off(0x4cu), pw2);
        const auto cached_cluster = mem.template read<4>(Access::slot_cluster_read, slot_cluster_table_addr + slot_off);
        mem.push_edi_prepare_cluster_call();
        mem.template write<4>(Access::local_leaf_init_write, mem.esp_off(0x1cu), cached_leaf);
        mem.prepare_cluster_args(win);
        mem.template write<4>(Access::local_neg1_write, mem.esp_off(0x28u), 0xffffffffu);
        mem.template write<4>(Access::local_zero_f_write, mem.esp_off(0x48u), mem.xmm0_bits());
        mem.template write<4>(Access::local_zero_i_write, mem.esp_off(0x44u), 0u);
        mem.template write<4>(Access::local_cluster_init_write, mem.esp_off(0x1cu), cached_cluster);
        const bool cluster_ok = mem.call_resolve_cluster();
        const auto resolved_cluster = mem.template read<4>(Access::resolved_cluster_read, mem.esp_off(0x18u));
        if (cluster_ok) {
            mem.mark_cluster_resolved();
            const auto s_c = mem.template read<4>(Access::win_slot_store_cluster_read, win + 4u);
            const auto resolved_leaf = mem.template read<4>(Access::resolved_leaf_read, mem.esp_off(0x1cu));
            mem.template write<4>(Access::slot_cluster_write, slot_cluster_table_addr + s_c * 4u, resolved_cluster);
            const auto s_l = mem.template read<4>(Access::win_slot_store_leaf_read, win + 4u);
            mem.template write<4>(Access::slot_leaf_write, slot_leaf_table_addr + s_l * 4u, resolved_leaf);
            mem.template write<1>(Access::cluster_fallback_clear_write, mem.esp_off(0x20u), 0u);
        } else {
            mem.mark_cluster_fallback();
            mem.template write<1>(Access::cluster_fallback_set_write, mem.esp_off(0x20u), 1u);
        }
        const auto dvec_raw = mem.template read<4>(Access::default_vec_ptr_read, default_vec_ptr_addr);
        const auto dvec = mem.add_four(dvec_raw);
        const auto vx = mem.template read<4>(Access::vec_x_read, dvec);
        const auto vy = mem.template read<4>(Access::vec_y_read, dvec + 4u);
        const auto vz = mem.template read<4>(Access::vec_z_read, dvec + 8u);
        mem.template write<4>(Access::local_vec_x_write, mem.esp_off(0x28u), vx);
        mem.template write<4>(Access::local_vec_z_write, mem.esp_off(0x30u), vz);
        mem.template write<1>(Access::local_clip_flag_init_write, mem.esp_off(0x17u), 0u);
        mem.setup_portal_clip_regs(resolved_cluster);
        mem.template write<4>(Access::local_vec_y_write, mem.esp_off(0x2cu), vy);
        const auto portal_res = mem.call_portal_clip();
        mem.template write<1>(Access::portal_flag_write, mem.esp_off(0x3cu), portal_res & 0xffu);
        const auto portal_dw = mem.template read<4>(Access::portal_flag_dword_read, mem.esp_off(0x3cu));
        mem.call_sky_clip(portal_dw, win, resolved_cluster);
        const auto clip_flag = mem.template read<1>(Access::clip_flag_read, mem.esp_off(0x17u));
        if (!mem.byte_is_zero(clip_flag)) {
            mem.mark_clip_copied();
            const auto cx = mem.template read<4>(Access::clip_x_read, mem.esp_off(0x28u));
            const auto cy = mem.template read<4>(Access::clip_y_read, mem.esp_off(0x2cu));
            const auto cz = mem.template read<4>(Access::clip_z_read, mem.esp_off(0x30u));
            mem.template write<4>(Access::clip_x_write, mem.esp_off(0x5cu), cx);
            mem.template write<4>(Access::clip_y_write, mem.esp_off(0x60u), cy);
            mem.template write<4>(Access::clip_z_write, mem.esp_off(0x64u), cz);
        } else {
            mem.mark_clip_skipped();
        }
        const auto sky_valid = mem.template read<1>(Access::sky_valid_read, mem.esp_off(0x70u));
        if (!mem.byte_is_zero(sky_valid)) {
            const auto win_zf = mem.template read<4>(Access::win_zfar_read, win + 0x50u);
            const auto sky_zf = mem.template read<4>(Access::sky_zfar_read, mem.esp_off(0x6cu));
            if (mem.zfar_gt_sky(win_zf, sky_zf)) {
                const auto win_zn = mem.template read<4>(Access::win_znear_read, win + 0x4cu);
                if (mem.sky_gt_znear(win_zn)) {
                    mem.mark_zfar_clamped();
                    mem.template write<4>(Access::win_zfar_write, win + 0x50u, mem.xmm0_bits());
                } else {
                    mem.mark_zfar_below_near();
                }
            } else {
                mem.mark_zfar_unchanged();
            }
        } else {
            mem.mark_sky_invalid();
        }
        mem.call_compute_frustum(win);
        const auto win_obj = mem.template read<4>(Access::win_object_read, win + 8u);
        if (!mem.is_invalid_datum(win_obj)) {
            mem.mark_unit_vis_applied();
            const auto otbl = mem.template read<4>(Access::obj_table_read, object_table_addr);
            const auto oent = mem.template read<4>(Access::obj_entry_read, otbl + win_obj * 4u + 0xcu);
            const auto utbl = mem.template read<4>(Access::unit_table_ptr_read, unit_table_ptr_addr);
            const auto udata = mem.template read<4>(Access::unit_table_data_read, utbl + 0x44u);
            const auto uoff = mem.unit_slot_offset(oent);
            const auto uvis = mem.template read<4>(Access::unit_vis_read, udata + uoff + 0x24u);
            mem.prepare_unit_vis();
            mem.template write<4>(Access::local_unit_vis_write, mem.esp_off(0x24u), uvis);
            mem.call_apply_unit_vis();
        } else {
            mem.mark_unit_vis_skipped();
        }
        const auto fov = mem.template read<4>(Access::win_fov_read, win + 0x34u);
        const auto thresh = mem.template read<4>(Access::fov_thresh_read, min_fov_threshold_addr);
        if (mem.fov_gt_threshold(fov, thresh)) {
            mem.mark_scene_submitted();
            mem.push_scene_arg0();
            const auto p_arg = mem.template read<4>(Access::arg_portal_read, mem.esp_off(0x3cu));
            mem.push_scene_args_1_2(win);
            const auto cz_arg = mem.template read<4>(Access::arg_clip_z_read, mem.esp_off(0x30u));
            mem.push_scene_args_3_4_5();
            const auto wobj_arg = mem.template read<4>(Access::arg_win_obj_read, win + 8u);
            mem.push_scene_args_6_7_8(p_arg, cz_arg);
            const auto cl_arg = mem.template read<4>(Access::arg_cluster_read, mem.esp_off(0x44u));
            mem.push_scene_arg_9(wobj_arg);
            const auto lf_arg = mem.template read<4>(Access::arg_leaf_read, mem.esp_off(0x44u));
            mem.push_scene_args_10_11();
            const auto f2_arg = mem.template read<4>(Access::arg_flags2_read, mem.esp_off(0x1b4u));
            mem.push_scene_args_12_13(cl_arg, lf_arg);
            const auto wslot_arg = mem.template read<4>(Access::arg_win_slot_read, win + 4u);
            mem.push_scene_arg_14(f2_arg);
            const auto extra_arg = mem.template read<4>(Access::arg_extra_read, mem.esp_off(0x54u));
            mem.push_scene_args_15_16_and_call(win, wslot_arg, extra_arg);
        } else {
            mem.mark_scene_skipped();
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_texture_camera_submit_window

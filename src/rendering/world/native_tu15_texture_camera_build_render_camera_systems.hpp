#pragma once
// Pure TU1.5 render camera viewport and projection assembly (229A90).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_build_render_camera {

struct RenderCameraOutputLayout {
    std::uint32_t camera_type;
    std::uint32_t window_index;
    std::uint32_t user_index;
    std::uint32_t camera_copy[0x1d];
    std::uint32_t built_camera[0x0c];
    std::uint32_t window_bounds[4];
};
static_assert(offsetof(RenderCameraOutputLayout, camera_type) == 0x0u);
static_assert(offsetof(RenderCameraOutputLayout, window_index) == 0x4u);
static_assert(offsetof(RenderCameraOutputLayout, user_index) == 0x8u);
static_assert(offsetof(RenderCameraOutputLayout, camera_copy) == 0xcu);
static_assert(offsetof(RenderCameraOutputLayout, built_camera) == 0x80u);
static_assert(offsetof(RenderCameraOutputLayout, window_bounds) == 0xb0u);

struct GameGlobalsOverrideLayout {
    std::uint32_t reserved_00[2];
    std::uint32_t game_mode;
    std::uint8_t pad_0c[0x1114];
    std::uint8_t ui_camera_override_enabled;
};
static_assert(offsetof(GameGlobalsOverrideLayout, game_mode) == 0x8u);
static_assert(offsetof(GameGlobalsOverrideLayout, ui_camera_override_enabled) == 0x1120u);

inline constexpr std::uint32_t game_globals_ptr_addr = 0x4f3218u;
inline constexpr std::uint32_t zero_vec_ptr_addr = 0x474ce8u;
inline constexpr std::uint32_t right_vec_ptr_addr = 0x474d1cu;
inline constexpr std::uint32_t forward_vec_ptr_addr = 0x474d08u;
inline constexpr std::uint32_t active_window_count_addr = 0x4f2d70u;
inline constexpr std::uint32_t cinematic_letterbox_addr = 0x4f2968u;
inline constexpr std::uint32_t fallback_bounds_addr = 0x4922aau;
inline constexpr std::uint32_t override_ready_target = 0x14cd8du;
inline constexpr std::uint32_t resolve_window_bounds_target = 0x2f5e0u;
inline constexpr std::uint32_t build_viewport_target = 0x2f620u;
inline constexpr std::uint32_t build_render_bounds_target = 0x2f690u;
inline constexpr std::uint32_t build_camera_target = 0x2f7e0u;
inline constexpr std::uint32_t update_screen_effects_target = 0x2c470u;
inline constexpr std::uint32_t apply_letterbox_target = 0x3f440u;
inline constexpr std::uint32_t frame_bytes = 0x5cu;

enum class Access : unsigned {
    out_arg_read,
    out_type_write,
    out_window_write,
    out_user_write,
    game_globals_read,
    src_cam_arg_read,
    local_cam_ptr_write,
    override_flag_read,
    game_mode_read,
    zero_vec_ptr_read,
    zero_x_read,
    zero_y_read,
    zero_z_read,
    local_pos_x_write,
    right_vec_ptr_read,
    local_pos_y_write,
    right_x_read,
    local_pos_z_write,
    right_y_read,
    right_z_read,
    local_fwd_x_write,
    fwd_vec_ptr_read,
    local_fwd_y_write,
    fwd_x_read,
    local_fwd_z_write,
    fwd_y_read,
    fwd_z_read,
    local_up_x_write,
    local_up_y_write,
    local_up_z_write,
    local_cam_override_write,
    arg_b_read,
    arg_a_read,
    arg_b_reload,
    local_cam_ptr_reload,
    arg_a_reload,
    window_count_read,
    letterbox_clear_write,
    letterbox_read,
    src_cam_letterbox_read,
    src_cam_user_read,
    fb_w0_read,
    fb_w0_write,
    fb_w1_read,
    fb_w1_write,
    fb_w2_read,
    fb_w2_write,
    fb_w3_read,
    fb_cam_arg_read,
    fb_w3_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto cam_type = mem.prologue_begin();
        const auto out = mem.template read<4>(Access::out_arg_read, mem.esp_off(0x68u));
        mem.prologue_finish();
        mem.template write<4>(Access::out_type_write, out + 0u, cam_type);
        mem.template write<4>(Access::out_window_write, out + 4u, mem.current_ebx());
        mem.template write<4>(Access::out_user_write, out + 8u, mem.current_ecx());
        if (cam_type != 0u) {
            mem.mark_fallback_camera();
            const auto w0 = mem.template read<4>(Access::fb_w0_read, fallback_bounds_addr);
            mem.template write<4>(Access::fb_w0_write, out + 0xb0u, w0);
            const auto w1 = mem.template read<4>(Access::fb_w1_read, fallback_bounds_addr + 4u);
            mem.template write<4>(Access::fb_w1_write, out + 0xb4u, w1);
            const auto w2 = mem.template read<4>(Access::fb_w2_read, fallback_bounds_addr + 8u);
            mem.template write<4>(Access::fb_w2_write, out + 0xb8u, w2);
            const auto w3 = mem.template read<4>(Access::fb_w3_read, fallback_bounds_addr + 0xcu);
            (void)mem.template read<4>(Access::fb_cam_arg_read, mem.esp_off(0x7cu));
            mem.template write<4>(Access::fb_w3_write, out + 0xbcu, w3);
            mem.call_fallback_build_camera(out);
            mem.copy_camera_and_exit_tail(out);
            return;
        }
        const auto gg = mem.template read<4>(Access::game_globals_read, game_globals_ptr_addr);
        mem.test_dword(gg);
        const auto src_cam = mem.template read<4>(Access::src_cam_arg_read, mem.esp_off(0x7cu));
        mem.template write<4>(Access::local_cam_ptr_write, mem.esp_off(0x10u), src_cam);
        if (gg != 0u) {
            const auto ov = mem.template read<1>(Access::override_flag_read, gg + 0x1120u);
            if (!mem.byte_is_zero(ov)) {
                const auto mode = mem.template read<4>(Access::game_mode_read, gg + 8u);
                if (mem.mode_eq_three(mode)) {
                    if (mem.call_override_ready()) {
                        mem.mark_override_applied();
                        const auto zp = mem.template read<4>(Access::zero_vec_ptr_read, zero_vec_ptr_addr);
                        const auto zx = mem.template read<4>(Access::zero_x_read, zp);
                        mem.copy_src_camera_to_local();
                        const auto zy = mem.template read<4>(Access::zero_y_read, zp + 4u);
                        const auto zz = mem.template read<4>(Access::zero_z_read, zp + 8u);
                        mem.template write<4>(Access::local_pos_x_write, mem.esp_off(0x18u), zx);
                        const auto rp = mem.template read<4>(Access::right_vec_ptr_read, right_vec_ptr_addr);
                        mem.template write<4>(Access::local_pos_y_write, mem.esp_off(0x1cu), zy);
                        const auto rx = mem.template read<4>(Access::right_x_read, rp);
                        mem.template write<4>(Access::local_pos_z_write, mem.esp_off(0x20u), zz);
                        const auto ry = mem.template read<4>(Access::right_y_read, rp + 4u);
                        const auto rz = mem.template read<4>(Access::right_z_read, rp + 8u);
                        mem.template write<4>(Access::local_fwd_x_write, mem.esp_off(0x38u), rx);
                        const auto fp = mem.template read<4>(Access::fwd_vec_ptr_read, forward_vec_ptr_addr);
                        mem.template write<4>(Access::local_fwd_y_write, mem.esp_off(0x3cu), ry);
                        const auto fx = mem.template read<4>(Access::fwd_x_read, fp);
                        mem.template write<4>(Access::local_fwd_z_write, mem.esp_off(0x40u), rz);
                        const auto fy = mem.template read<4>(Access::fwd_y_read, fp + 4u);
                        const auto fz = mem.template read<4>(Access::fwd_z_read, fp + 8u);
                        mem.template write<4>(Access::local_up_x_write, mem.esp_off(0x44u), fx);
                        const auto local_ptr = mem.compute_local_cam_ptr();
                        mem.template write<4>(Access::local_up_y_write, mem.esp_off(0x48u), fy);
                        mem.template write<4>(Access::local_up_z_write, mem.esp_off(0x4cu), fz);
                        mem.template write<4>(Access::local_cam_override_write, mem.esp_off(0x10u), local_ptr);
                    } else {
                        mem.mark_override_not_ready();
                    }
                } else {
                    mem.mark_override_wrong_mode();
                }
            } else {
                mem.mark_override_disabled();
            }
        } else {
            mem.mark_gg_null();
        }
        (void)mem.template read<4>(Access::arg_b_read, mem.esp_off(0x78u));
        (void)mem.template read<4>(Access::arg_a_read, mem.esp_off(0x74u));
        mem.call_resolve_window_bounds();
        const auto arg_b2 = mem.template read<4>(Access::arg_b_reload, mem.esp_off(0x78u));
        mem.call_build_viewport(arg_b2);
        mem.call_build_render_bounds(out);
        (void)mem.template read<4>(Access::local_cam_ptr_reload, mem.esp_off(0x10u));
        mem.call_build_camera(out);
        (void)mem.template read<4>(Access::arg_a_reload, mem.esp_off(0x74u));
        mem.call_update_screen_effects();
        const auto wcnt = mem.template read<4>(Access::window_count_read, active_window_count_addr);
        if (!mem.count_positive(wcnt)) {
            mem.mark_no_windows_clear_letterbox();
            mem.prepare_copy_camera(out);
            mem.template write<1>(Access::letterbox_clear_write, cinematic_letterbox_addr, 0u);
            mem.copy_camera_and_exit_a();
            return;
        }
        const auto lb = mem.template read<1>(Access::letterbox_read, cinematic_letterbox_addr);
        if (mem.byte_is_zero(lb)) {
            mem.mark_letterbox_inactive();
            mem.copy_camera_and_exit_tail(out);
            return;
        }
        mem.mark_letterbox_applied();
        const auto sc = mem.template read<4>(Access::src_cam_letterbox_read, mem.esp_off(0x7cu));
        const auto user_w = mem.template read<2>(Access::src_cam_user_read, sc + 0x10u);
        mem.call_apply_letterbox(user_w);
        mem.copy_camera_and_exit_b(out);
    }
};

} // namespace halo2::native_texture_camera_build_render_camera

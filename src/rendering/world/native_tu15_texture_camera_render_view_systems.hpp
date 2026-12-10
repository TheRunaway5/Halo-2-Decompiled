#pragma once
// Pure TU1.5 texture camera render view setup and submission (25800).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_render_view {

struct RenderCameraWindowLayout {
    std::uint32_t header_words[2];
    std::uint32_t cluster_or_bsp;
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
    std::uint32_t forward_x;
    std::uint32_t forward_y;
    std::uint32_t forward_z;
    std::uint32_t up_x;
    std::uint32_t up_y;
    std::uint32_t up_z;
    std::uint32_t reserved_30;
    float fov_radians;
    std::uint8_t pad_38[0x48];
    std::uint32_t shadow_camera_copy[0x1d];
    std::uint8_t pad_f4[0x24];
    std::uint32_t init_flags;
};
static_assert(offsetof(RenderCameraWindowLayout, cluster_or_bsp) == 0x8u);
static_assert(offsetof(RenderCameraWindowLayout, pos_x) == 0xcu);
static_assert(offsetof(RenderCameraWindowLayout, pos_y) == 0x10u);
static_assert(offsetof(RenderCameraWindowLayout, pos_z) == 0x14u);
static_assert(offsetof(RenderCameraWindowLayout, forward_x) == 0x18u);
static_assert(offsetof(RenderCameraWindowLayout, forward_y) == 0x1cu);
static_assert(offsetof(RenderCameraWindowLayout, forward_z) == 0x20u);
static_assert(offsetof(RenderCameraWindowLayout, up_x) == 0x24u);
static_assert(offsetof(RenderCameraWindowLayout, up_y) == 0x28u);
static_assert(offsetof(RenderCameraWindowLayout, up_z) == 0x2cu);
static_assert(offsetof(RenderCameraWindowLayout, fov_radians) == 0x34u);
static_assert(offsetof(RenderCameraWindowLayout, shadow_camera_copy) == 0x80u);
static_assert(offsetof(RenderCameraWindowLayout, init_flags) == 0x118u);

struct CameraDebugStateLayout {
    std::uint8_t pad_00[5];
    std::uint8_t keep_camera_flag;
};
static_assert(offsetof(CameraDebugStateLayout, keep_camera_flag) == 0x5u);

inline constexpr std::uint32_t window_base_addr = 0x56ebb0u;
inline constexpr std::uint32_t window_init_flags_addr = window_base_addr + offsetof(RenderCameraWindowLayout, init_flags);
inline constexpr std::uint32_t camera_fov_addr = 0x4c61b8u;
inline constexpr std::uint32_t fov_zero_cmp_addr = 0x46a0e8u;
inline constexpr std::uint32_t fov_scale_addr = 0x46a164u;
inline constexpr std::uint32_t camera_state_addr = 0x4c6190u;
inline constexpr std::uint32_t active_flag_addr = 0x515edcu;
inline constexpr std::uint32_t debug_state_ptr_addr = 0x51df50u;
inline constexpr std::uint32_t resolve_marker_target = 0x256d0u;
inline constexpr std::uint32_t submit_window_target = 0x2b770u;
inline constexpr std::uint32_t get_target_index_target = 0x25940u;
inline constexpr std::uint32_t copy_target_target = 0x352d0u;
inline constexpr std::uint32_t frame_bytes = 0x38u;

enum class Access : unsigned {
    view_flag_read,
    init_flag_byte_read,
    init_flag_dword_read,
    init_flag_dword_write,
    local_pos_z_read,
    local_pos_x_read,
    local_pos_y_read,
    camera_fov_read,
    fov_zero_cmp_read,
    win_pos_z_write,
    local_fwd_z_read,
    win_fwd_z_write,
    local_up_z_read,
    win_pos_x_write,
    local_fwd_x_read,
    win_pos_y_write,
    local_fwd_y_read,
    win_up_z_write,
    win_fwd_x_write,
    local_up_x_read,
    win_fwd_y_write,
    local_up_y_read,
    win_cluster_write,
    win_up_x_write,
    win_up_y_write,
    fov_scale_read,
    win_fov_write,
    active_flag_read,
    debug_ptr_read,
    debug_keep_flag_read,
    reset_object_write,
    reset_flag_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto view_ptr = mem.prologue();
        const auto flag_word = mem.template read<4>(Access::view_flag_read, view_ptr);
        mem.zero_bl_test_flag_push_edi(flag_word);
        if (flag_word == 0u) {
            if (mem.call_resolve_marker()) {
                const auto init_b = mem.template read<1>(Access::init_flag_byte_read, window_init_flags_addr);
                mem.set_ebx_one();
                if (mem.bit0_clear(init_b)) {
                    mem.mark_window_initialized();
                    const auto init_dw = mem.template read<4>(Access::init_flag_dword_read, window_init_flags_addr);
                    const auto new_dw = mem.or_ebx(init_dw);
                    mem.prepare_window_copy();
                    mem.template write<4>(Access::init_flag_dword_write, window_init_flags_addr, new_dw);
                    mem.copy_window_template();
                } else {
                    mem.mark_window_reused();
                }
                const auto pos_z = mem.template read<4>(Access::local_pos_z_read, mem.esp_off(0x40u));
                const auto pos_x = mem.template read<4>(Access::local_pos_x_read, mem.esp_off(0x38u));
                const auto pos_y = mem.template read<4>(Access::local_pos_y_read, mem.esp_off(0x3cu));
                const auto fov_bits = mem.template read<4>(Access::camera_fov_read, camera_fov_addr);
                mem.load_xmm0(fov_bits);
                const auto zero_cmp = mem.template read<4>(Access::fov_zero_cmp_read, fov_zero_cmp_addr);
                mem.compare_fov_zero(zero_cmp);
                mem.template write<4>(Access::win_pos_z_write, window_base_addr + offsetof(RenderCameraWindowLayout, pos_z), pos_z);
                const auto fwd_z = mem.template read<4>(Access::local_fwd_z_read, mem.esp_off(0x1cu));
                mem.template write<4>(Access::win_fwd_z_write, window_base_addr + offsetof(RenderCameraWindowLayout, forward_z), fwd_z);
                const auto up_z = mem.template read<4>(Access::local_up_z_read, mem.esp_off(0x34u));
                mem.template write<4>(Access::win_pos_x_write, window_base_addr + offsetof(RenderCameraWindowLayout, pos_x), pos_x);
                const auto fwd_x = mem.template read<4>(Access::local_fwd_x_read, mem.esp_off(0x14u));
                mem.template write<4>(Access::win_pos_y_write, window_base_addr + offsetof(RenderCameraWindowLayout, pos_y), pos_y);
                const auto fwd_y = mem.template read<4>(Access::local_fwd_y_read, mem.esp_off(0x18u));
                mem.template write<4>(Access::win_up_z_write, window_base_addr + offsetof(RenderCameraWindowLayout, up_z), up_z);
                mem.capture_fov_ah_test();
                mem.template write<4>(Access::win_fwd_x_write, window_base_addr + offsetof(RenderCameraWindowLayout, forward_x), fwd_x);
                const auto up_x = mem.template read<4>(Access::local_up_x_read, mem.esp_off(0x2cu));
                mem.template write<4>(Access::win_fwd_y_write, window_base_addr + offsetof(RenderCameraWindowLayout, forward_y), fwd_y);
                const auto up_y = mem.template read<4>(Access::local_up_y_read, mem.esp_off(0x30u));
                mem.template write<4>(Access::win_cluster_write, window_base_addr + offsetof(RenderCameraWindowLayout, cluster_or_bsp), 0xffffffffu);
                mem.template write<4>(Access::win_up_x_write, window_base_addr + offsetof(RenderCameraWindowLayout, up_x), up_x);
                mem.template write<4>(Access::win_up_y_write, window_base_addr + offsetof(RenderCameraWindowLayout, up_y), up_y);
                if (mem.fov_update_enabled()) {
                    mem.mark_fov_scaled();
                    const auto scale = mem.template read<4>(Access::fov_scale_read, fov_scale_addr);
                    const auto scaled = mem.mul_fov(scale);
                    mem.template write<4>(Access::win_fov_write, window_base_addr + offsetof(RenderCameraWindowLayout, fov_radians), scaled);
                } else {
                    mem.mark_fov_kept();
                }
                mem.copy_shadow_and_submit_window();
                const auto active = mem.template read<1>(Access::active_flag_read, active_flag_addr);
                if (mem.byte_is_zero(active)) {
                    const auto target_idx = mem.call_get_target_index();
                    if (!mem.is_invalid_datum(target_idx)) {
                        mem.mark_target_copied();
                        mem.call_copy_target(target_idx);
                    } else {
                        mem.mark_target_invalid();
                    }
                } else {
                    mem.mark_already_active();
                }
            } else {
                mem.mark_marker_unresolved();
            }
        } else {
            mem.mark_view_nonzero();
        }
        const auto dbg = mem.template read<4>(Access::debug_ptr_read, debug_state_ptr_addr);
        bool should_reset = true;
        if (mem.ptr_nonzero(dbg)) {
            const auto keep = mem.template read<1>(Access::debug_keep_flag_read, dbg + offsetof(CameraDebugStateLayout, keep_camera_flag));
            if (!mem.byte_is_zero(keep)) {
                should_reset = false;
            }
        }
        if (should_reset) {
            mem.mark_state_reset();
            mem.zero_camera_state();
            mem.template write<4>(Access::reset_object_write, camera_state_addr, 0xffffffffu);
            mem.template write<1>(Access::reset_flag_write, active_flag_addr, 0u);
        } else {
            mem.mark_state_kept();
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_texture_camera_render_view

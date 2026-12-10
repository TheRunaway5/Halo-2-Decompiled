#pragma once
// Native TU1.5 render target select and viewport configure (14BA0).
// Resolves target_id ([ESP+4]) through jump-index table 0x14F10 and target
// dispatch table 0x14EB0 to pick (color_surface, depth_surface, clear_flag),
// binds the render target via run_1cd10, computes the viewport rectangle
// (fixed 128x128 when 0x491E22 == 2, queried surface desc via 0x407C00,
// 640x480 fullscreen, or scaled window rect via x87 + 0x32CC0C), sets
// MinZ=0.0f / MaxZ=1.0f, and calls D3DDevice_SetViewport (0x4021E0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_target_select {

inline constexpr std::uint32_t jump_index_table_global = 0x14f10u;
inline constexpr std::uint32_t jump_target_table_global = 0x14eb0u;

inline constexpr std::uint32_t surface_primary_color_global = 0x515e3cu;
inline constexpr std::uint32_t surface_backbuffer_global = 0x515e40u;
inline constexpr std::uint32_t surface_primary_depth_global = 0x515e44u;
inline constexpr std::uint32_t surface_hdr_color_global = 0x515e50u;
inline constexpr std::uint32_t surface_bloom_a_global = 0x515e58u;
inline constexpr std::uint32_t surface_bloom_b_global = 0x515e60u;
inline constexpr std::uint32_t surface_shadow_global = 0x515e64u;
inline constexpr std::uint32_t surface_cube_0_global = 0x515e70u;
inline constexpr std::uint32_t surface_cube_1_global = 0x515e74u;
inline constexpr std::uint32_t surface_cube_2_global = 0x515e78u;
inline constexpr std::uint32_t surface_cube_3_global = 0x515e7cu;
inline constexpr std::uint32_t surface_cube_4_global = 0x515e80u;
inline constexpr std::uint32_t surface_cube_5_global = 0x515e84u;
inline constexpr std::uint32_t surface_cube_depth_global = 0x515e88u;

inline constexpr std::uint32_t viewport_mode_global = 0x491e22u;
inline constexpr std::uint32_t fullscreen_flag_global = 0x491e27u;
inline constexpr std::uint32_t scaled_bypass_flag_global = 0x515edcu;
inline constexpr std::uint32_t scale_min_global = 0x46a4b0u;
inline constexpr std::uint32_t scale_current_global = 0x473628u;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t rect_top_global = 0x491e68u;
inline constexpr std::uint32_t rect_left_global = 0x491e6au;
inline constexpr std::uint32_t rect_bottom_global = 0x491e6cu;
inline constexpr std::uint32_t rect_right_global = 0x491e6eu;

inline constexpr std::uint32_t surface_first_target = 0x1dcd0u;
inline constexpr std::uint32_t surface_at_target = 0x1dd00u;
inline constexpr std::uint32_t render_target_bind_target = 0x1cd10u;
inline constexpr std::uint32_t active_target_id_target = 0x25940u;
inline constexpr std::uint32_t get_surface_desc_target = 0x407c00u;
inline constexpr std::uint32_t ftol2_target = 0x32cc0cu;
inline constexpr std::uint32_t set_viewport_target = 0x4021e0u;

inline constexpr std::uint32_t stack_frame_bytes = 0x38u;
inline constexpr std::uint32_t stack_cleanup_bytes = 8u;
inline constexpr std::uint32_t fixed_viewport_extent = 0x80u;
inline constexpr std::uint32_t fullscreen_width = 0x280u;
inline constexpr std::uint32_t fullscreen_height = 0x1e0u;

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct render_target_select {
    enum class Access : unsigned {
        target_id_arg_read,
        jump_index_read,
        local_clear_init_write,
        jump_target_read,
        case_surface_read,
        case_depth_read,
        case_clear_set_write,
        shadow_src_field10_read,
        shadow_dst_field10_write,
        shadow_src_field04_read,
        shadow_dst_field04_write,
        slice_idx_arg_read,
        local_clear_arg_read,
        viewport_mode_read,
        vp_fixed_x_write,
        vp_fixed_y_write,
        vp_fixed_w_write,
        vp_fixed_h_write,
        target_id_vp_read,
        desc_w_read,
        desc_h_read,
        vp_desc_x_write,
        vp_desc_y_write,
        vp_desc_w_write,
        vp_desc_h_write,
        fullscreen_flag_read,
        vp_fs_x_write,
        vp_fs_y_write,
        vp_fs_w_write,
        vp_fs_h_write,
        scaled_bypass_read,
        scale_min_read,
        scale_cur_read,
        unit_one_clamp_read,
        local_scale_xmm1_write,
        unit_one_default_read,
        local_scale_xmm0_write,
        rect_left_read,
        local_int_left_write,
        local_int_left_fild,
        local_scale_left_read,
        rect_top_read,
        local_int_top_write,
        vp_scaled_x_write,
        local_int_top_fild,
        local_scale_top_read,
        vp_scaled_y_write,
        rect_right_read,
        local_int_w_write,
        local_int_w_fild,
        local_scale_w_read,
        rect_bottom_read,
        local_int_h_write,
        vp_scaled_w_write,
        local_int_h_fild,
        local_scale_h_read,
        vp_minz_write,
        unit_one_maxz_read,
        vp_maxz_write,
    };

    enum class Outcome : unsigned {
        required_zero_target,
        viewport_fixed_128,
        viewport_surface_desc,
        viewport_fullscreen_640x480,
        viewport_scaled_unclamped,
        viewport_scaled_clamped_min,
        viewport_scaled_clamped_max,
        viewport_scaled_default_one,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_begin();
        const std::uint32_t raw_target = memory.load16(target_id_arg_read, frame.esp_off(0x44u));
        const std::uint32_t target_id = frame.prologue_finish(raw_target);
        const std::uint32_t jidx = memory.load8(jump_index_read, jump_index_table_global + target_id);
        frame.zero_edi_esi();
        memory.store8(local_clear_init_write, frame.esp_off(0x10u), 0u);
        const std::uint32_t raw_branch = memory.load32(jump_target_read, jump_target_table_global + jidx * 4u);
        const std::uint32_t branch_pc = frame.canonicalize_branch(raw_branch);

        switch (branch_pc) {
        case 0u:
            frame.handle_required_zero();
            return Outcome::required_zero_target;
        case 0x14bc5u:
            (void)memory.load32(case_surface_read, surface_primary_color_global);
            (void)memory.load32(case_depth_read, surface_primary_depth_global);
            memory.store8(case_clear_set_write, frame.esp_off(0x10u), 1u);
            break;
        case 0x14bdbu:
            (void)memory.load32(case_surface_read, surface_backbuffer_global);
            memory.store8(case_clear_set_write, frame.esp_off(0x10u), 1u);
            break;
        case 0x14bebu:
            (void)memory.load32(case_surface_read, surface_bloom_a_global);
            break;
        case 0x14bf6u:
            (void)memory.load32(case_surface_read, surface_bloom_b_global);
            break;
        case 0x14c01u:
            (void)memory.load32(case_surface_read, surface_hdr_color_global);
            (void)memory.load32(case_depth_read, surface_primary_depth_global);
            memory.store8(case_clear_set_write, frame.esp_off(0x10u), 1u);
            break;
        case 0x14c17u:
            frame.call_surface_first_with_depth(1u, 0x14c1cu, 0x14c21u);
            (void)memory.load32(case_depth_read, surface_primary_depth_global);
            frame.move_eax_to_edi();
            break;
        case 0x14c2cu:
            frame.call_surface_first_with_depth(0x12u, 0x14c31u, 0x14c36u);
            (void)memory.load32(case_depth_read, surface_primary_depth_global);
            frame.move_eax_to_edi();
            break;
        case 0x14c41u: {
            const std::uint32_t shadow = memory.load32(case_surface_read, surface_shadow_global);
            const std::uint32_t src_a = frame.call_shadow_first(0x14c4cu, 0x14c51u);
            const std::uint32_t f10 = memory.load32(shadow_src_field10_read, src_a + 0x10u);
            frame.set_eax_nine();
            memory.store32(shadow_dst_field10_write, shadow + 0x10u, f10);
            const std::uint32_t src_b = frame.call_shadow_second(0x14c5eu, 0x14c63u);
            const std::uint32_t f04 = memory.load32(shadow_src_field04_read, src_b + 4u);
            memory.store32(shadow_dst_field04_write, shadow + 4u, f04);
            break;
        }
        case 0x14c6eu:
            frame.call_surface_first_clear_depth(target_id);
            break;
        case 0x14c75u: {
            const std::uint32_t slice = memory.load16(slice_idx_arg_read, frame.esp_off(0x50u));
            frame.call_surface_at_clear_depth(slice);
            break;
        }
        case 0x14c89u:
            frame.call_surface_first_clear_depth(0x13u);
            break;
        case 0x14c90u:
            frame.call_surface_first_clear_depth(0x14u);
            break;
        case 0x14c97u:
            frame.zero_esi();
            break;
        case 0x14c9bu:
            frame.call_surface_first_with_depth(target_id, 0x14c9du, 0x14ca2u);
            (void)memory.load32(case_depth_read, surface_primary_depth_global);
            frame.move_eax_to_edi();
            break;
        case 0x14caau:
            (void)memory.load32(case_surface_read, surface_cube_0_global);
            (void)memory.load32(case_depth_read, surface_cube_depth_global);
            break;
        case 0x14cb8u:
            (void)memory.load32(case_surface_read, surface_cube_1_global);
            (void)memory.load32(case_depth_read, surface_cube_depth_global);
            break;
        case 0x14cc6u:
            (void)memory.load32(case_surface_read, surface_cube_2_global);
            (void)memory.load32(case_depth_read, surface_cube_depth_global);
            break;
        case 0x14cd4u:
            (void)memory.load32(case_surface_read, surface_cube_3_global);
            (void)memory.load32(case_depth_read, surface_cube_depth_global);
            break;
        case 0x14ce2u:
            (void)memory.load32(case_surface_read, surface_cube_4_global);
            (void)memory.load32(case_depth_read, surface_cube_depth_global);
            break;
        case 0x14cf0u:
            (void)memory.load32(case_surface_read, surface_cube_5_global);
            (void)memory.load32(case_depth_read, surface_cube_depth_global);
            break;
        case 0x14cfeu:
            frame.call_surface_first_clear_depth(0x16u);
            break;
        case 0x14d05u:
            frame.call_surface_first_clear_depth(0x15u);
            break;
        case 0x14d13u:
            break;
        default:
            frame.throw_bad_branch();
        }

        const std::uint32_t clear_arg = memory.load32(local_clear_arg_read, frame.esp_off(0x10u));
        frame.bind_render_target(clear_arg);

        Outcome outcome = Outcome::viewport_scaled_default_one;
        const std::uint32_t vp_mode = memory.load16(viewport_mode_read, viewport_mode_global);
        if (frame.is_fixed_viewport_mode(vp_mode)) {
            frame.zero_eax();
            memory.store32(vp_fixed_x_write, frame.esp_off(0x14u), 0u);
            memory.store32(vp_fixed_y_write, frame.esp_off(0x18u), 0u);
            frame.set_eax_fixed_extent();
            memory.store32(vp_fixed_w_write, frame.esp_off(0x1cu), fixed_viewport_extent);
            memory.store32(vp_fixed_h_write, frame.esp_off(0x20u), fixed_viewport_extent);
            outcome = Outcome::viewport_fixed_128;
        } else {
            const std::uint32_t vp_id = memory.load16(target_id_vp_read, frame.esp_off(0x4cu));
            bool use_desc = false;
            if (!frame.is_standard_target_id(vp_id)) {
                if (!frame.matches_active_target_at_d67(target_id)) {
                    frame.call_get_surface_desc();
                    const std::uint32_t dw = memory.load32(desc_w_read, frame.esp_off(0x40u));
                    const std::uint32_t dh = memory.load32(desc_h_read, frame.esp_off(0x44u));
                    frame.zero_eax();
                    memory.store32(vp_desc_x_write, frame.esp_off(0x14u), 0u);
                    memory.store32(vp_desc_y_write, frame.esp_off(0x18u), 0u);
                    memory.store32(vp_desc_w_write, frame.esp_off(0x1cu), dw);
                    memory.store32(vp_desc_h_write, frame.esp_off(0x20u), dh);
                    use_desc = true;
                    outcome = Outcome::viewport_surface_desc;
                }
            }

            if (!use_desc) {
                const bool is_active = frame.call_active_target_at_d9a(target_id);
                const std::uint32_t fs_flag = memory.load8(fullscreen_flag_read, fullscreen_flag_global);
                if (is_active && frame.byte_nonzero(fs_flag)) {
                    const std::uint32_t edx_val = frame.current_edx();
                    memory.store32(vp_fs_x_write, frame.esp_off(0x14u), edx_val);
                    memory.store32(vp_fs_y_write, frame.esp_off(0x18u), edx_val);
                    memory.store32(vp_fs_w_write, frame.esp_off(0x1cu), fullscreen_width);
                    memory.store32(vp_fs_h_write, frame.esp_off(0x20u), fullscreen_height);
                    outcome = Outcome::viewport_fullscreen_640x480;
                } else {
                    bool use_default_one = true;
                    if (!is_active && frame.byte_nonzero(fs_flag)) {
                        const std::uint32_t bypass = memory.load8(scaled_bypass_read, scaled_bypass_flag_global);
                        if (!frame.byte_nonzero(bypass)) {
                            use_default_one = false;
                            const std::uint32_t min_bits = memory.load32(scale_min_read, scale_min_global);
                            const std::uint32_t cur_bits = memory.load32(scale_cur_read, scale_current_global);
                            if (frame.min_exceeds_cur(min_bits, cur_bits)) {
                                memory.store32(local_scale_xmm1_write, frame.esp_off(0x4cu), min_bits);
                                outcome = Outcome::viewport_scaled_clamped_min;
                            } else {
                                const std::uint32_t one_bits = memory.load32(unit_one_clamp_read, unit_one_global);
                                if (frame.cur_le_one(cur_bits, one_bits)) {
                                    memory.store32(local_scale_xmm0_write, frame.esp_off(0x4cu), cur_bits);
                                    outcome = Outcome::viewport_scaled_unclamped;
                                } else {
                                    memory.store32(local_scale_xmm1_write, frame.esp_off(0x4cu), one_bits);
                                    outcome = Outcome::viewport_scaled_clamped_max;
                                }
                            }
                        }
                    }
                    if (use_default_one) {
                        const std::uint32_t one_bits = memory.load32(unit_one_default_read, unit_one_global);
                        memory.store32(local_scale_xmm0_write, frame.esp_off(0x4cu), one_bits);
                        outcome = Outcome::viewport_scaled_default_one;
                    }

                    const std::uint32_t left_i = frame.widen_esi(memory.load16(rect_left_read, rect_left_global));
                    memory.store32(local_int_left_write, frame.esp_off(0x50u), left_i);
                    const std::uint32_t left_f = memory.load32(local_int_left_fild, frame.esp_off(0x50u));
                    const std::uint32_t sc0 = memory.load32(local_scale_left_read, frame.esp_off(0x4cu));
                    const std::uint32_t vp_x = frame.scale_int_via_ftol(left_f, sc0, 0x14e21u, 0x14e26u);

                    const std::uint32_t top_i = frame.widen_edi(memory.load16(rect_top_read, rect_top_global));
                    memory.store32(local_int_top_write, frame.esp_off(0x50u), top_i);
                    memory.store32(vp_scaled_x_write, frame.esp_off(0x14u), vp_x);
                    const std::uint32_t top_f = memory.load32(local_int_top_fild, frame.esp_off(0x50u));
                    const std::uint32_t sc1 = memory.load32(local_scale_top_read, frame.esp_off(0x4cu));
                    const std::uint32_t vp_y = frame.scale_int_via_ftol(top_f, sc1, 0x14e3du, 0x14e42u);
                    memory.store32(vp_scaled_y_write, frame.esp_off(0x18u), vp_y);

                    const std::uint32_t right_i = memory.load16(rect_right_read, rect_right_global);
                    const std::uint32_t raw_w = frame.sub_right_left(right_i, left_i);
                    memory.store32(local_int_w_write, frame.esp_off(0x50u), raw_w);
                    const std::uint32_t w_f = memory.load32(local_int_w_fild, frame.esp_off(0x50u));
                    const std::uint32_t sc2 = memory.load32(local_scale_w_read, frame.esp_off(0x4cu));
                    const std::uint32_t vp_w = frame.scale_int_via_ftol(w_f, sc2, 0x14e5bu, 0x14e60u);

                    const std::uint32_t bottom_i = memory.load16(rect_bottom_read, rect_bottom_global);
                    const std::uint32_t raw_h = frame.sub_bottom_top(bottom_i, top_i);
                    memory.store32(local_int_h_write, frame.esp_off(0x50u), raw_h);
                    memory.store32(vp_scaled_w_write, frame.esp_off(0x1cu), vp_w);
                    const std::uint32_t h_f = memory.load32(local_int_h_fild, frame.esp_off(0x50u));
                    const std::uint32_t sc3 = memory.load32(local_scale_h_read, frame.esp_off(0x4cu));
                    const std::uint32_t vp_h = frame.scale_int_via_ftol(h_f, sc3, 0x14e79u, 0x14e7eu);
                    memory.store32(vp_fixed_h_write, frame.esp_off(0x20u), vp_h);
                }
            }
        }

        frame.prepare_minz();
        memory.store32(vp_minz_write, frame.esp_off(0x24u), 0u);
        const std::uint32_t maxz_bits = memory.load32(unit_one_maxz_read, unit_one_global);
        frame.push_viewport_ptr();
        memory.store32(vp_maxz_write, frame.esp_off(0x2cu), maxz_bits);
        frame.call_set_viewport_and_finish();
        return outcome;
    }
};

} // namespace halo2::native_render_target_select

#pragma once
// Native TU1.5 campaign depth-of-field multi-pass blur driver (21180).
// Optionally applies the DOF pixel-shader combiner (20F10), computes per-pass
// decay (1 - t + t * decay_scale), configures 4 texture sampler stages via
// 0x14F40 and dirty mask 0x411570, ping-pongs render targets through 0x34A80
// for each blur pass, and optionally resolves the final surface via 0x35190.
#include <cstdint>

namespace halo2::native_campaign_dof_blur_passes {

inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t decay_scale_global = 0x46a11cu;
inline constexpr std::uint32_t dirty_sampler_mask_global = 0x411570u;

inline constexpr std::uint32_t sampler_stage_base = 0x40eec8u;
inline constexpr std::uint32_t sampler_stage_end = 0x40f0c8u;
inline constexpr std::uint32_t sampler_stage_stride = 0x80u;

inline constexpr std::uint32_t invalid_surface = 0xffffffffu;
inline constexpr std::uint32_t float_one_bits = 0x3f800000u;
inline constexpr std::uint32_t draw_quad_blend_flags = 0x1010101u;
inline constexpr std::uint32_t draw_quad_mode = 0xau;
inline constexpr std::uint32_t draw_quad_stage_count = 4u;

inline constexpr std::uint32_t sampler_bind_target = 0x14f40u;
inline constexpr std::uint32_t draw_blur_quad_target = 0x34a80u;
inline constexpr std::uint32_t resolve_surface_target = 0x35190u;

inline constexpr std::uint32_t stack_cleanup_bytes = 40u;

struct campaign_dof_blur_passes {
    enum class Access : unsigned {
        dst_surface_init_read,
        pass_index_init_write,
        dst_surface_default_write,
        apply_shader_flag_read,
        shader_focus_bias_read,
        shader_blur_weight_read,
        pass_count_entry_read,
        unit_one_setup_read,
        decay_t_read,
        decay_scale_read,
        step_decay_write,
        pass_index_loop_read,
        clamped_step_one_write,
        clamped_step_rem_write,
        dirty_mask_read,
        sampler_w_08,
        sampler_w_00,
        sampler_w_04,
        sampler_w_10,
        sampler_w_14,
        sampler_w_m18,
        sampler_w_m14,
        sampler_w_m10,
        sampler_w_m0c,
        sampler_w_m08,
        sampler_w_m04,
        blend_mode_read,
        clamped_step_draw_read,
        weight_draw_read,
        surface_src_read,
        pushed_weight_write,
        dirty_mask_write,
        surface_dst_reload,
        unit_one_reload,
        pass_count_reload,
        step_decay_reload,
        surface_src_swap_write,
        surface_dst_swap_write,
        weight_decay_read,
        weight_decay_write,
        pass_index_inc_read,
        pass_index_inc_write,
        final_target_read,
    };

    enum class Outcome : unsigned {
        no_passes_keep_source,
        shader_only_copy_final,
        single_fractional_pass,
        multi_pass_clamped,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t initial_surface = frame.prologue_push_and_save_edi();
        const std::uint32_t dst_init = memory.load32(dst_surface_init_read, frame.esp_off(0x20u));
        const bool dst_is_default = frame.cmp_invalid_surface(dst_init);
        memory.store32(pass_index_init_write, frame.esp_off(0x08u), frame.xmm4_bits());
        if (dst_is_default) {
            memory.store32(dst_surface_default_write, frame.esp_off(0x20u), initial_surface);
        }

        const std::uint32_t apply_flag = memory.load8(apply_shader_flag_read, frame.esp_off(0x28u));
        const bool did_shader = frame.test_nonzero_byte(apply_flag);
        if (did_shader) {
            (void)memory.load32(shader_focus_bias_read, frame.esp_off(0x34u));
            (void)memory.load32(shader_blur_weight_read, frame.esp_off(0x30u));
            frame.call_shader_apply_and_zero_xmm4();
        }

        (void)memory.load32(pass_count_entry_read, frame.esp_off(0x10u));
        bool any_clamped_one = false;
        bool any_drawn = false;

        if (frame.cmp_pass_count_positive()) {
            (void)memory.load32(unit_one_setup_read, unit_one_global);
            (void)memory.load32(decay_t_read, frame.esp_off(0x18u));
            frame.sub_one_minus_decay_t();
            const std::uint32_t decay_sc = memory.load32(decay_scale_read, decay_scale_global);
            const std::uint32_t step_decay_bits = frame.finish_step_decay_and_push_ebx(decay_sc);
            memory.store32(step_decay_write, frame.esp_off(0x38u), step_decay_bits);
            frame.push_ebp_loop_entry();

            for (;;) {
                const std::uint32_t cur_pass = memory.load32(pass_index_loop_read, frame.esp_off(0x10u));
                const int clamp_kind = frame.sub_remaining_and_classify(cur_pass);
                if (clamp_kind >= 0) {
                    bool draw_this_pass = true;
                    if (clamp_kind > 0) {
                        any_clamped_one = true;
                        memory.store32(clamped_step_one_write, frame.esp_off(0x30u), frame.xmm3_bits());
                    } else {
                        const bool rem_pos = frame.cmp_rem_positive();
                        memory.store32(clamped_step_rem_write, frame.esp_off(0x30u), frame.xmm0_bits());
                        draw_this_pass = rem_pos;
                    }

                    if (draw_this_pass) {
                        any_drawn = true;
                        std::uint32_t dirty = memory.load32(dirty_mask_read, dirty_sampler_mask_global);
                        std::uint32_t stage_ptr = frame.init_sampler_loop();
                        std::uint32_t stage_idx = 0u;
                        for (;;) {
                            frame.call_sampler_bind();
                            const std::uint32_t bit = frame.compute_stage_bit_and_zero_ecx(stage_idx);
                            memory.store32(sampler_w_08, stage_ptr + 0x08u, 0u);
                            memory.store32(sampler_w_00, stage_ptr + 0x00u, 0u);
                            dirty = frame.or_dirty_mask(dirty, bit);
                            memory.store32(sampler_w_04, stage_ptr + 0x04u, 0u);
                            memory.store32(sampler_w_10, stage_ptr + 0x10u, 0u);
                            memory.store32(sampler_w_14, stage_ptr + 0x14u, 0u);
                            frame.set_edx_const(3u);
                            memory.store32(sampler_w_m18, stage_ptr + 0xffffffe8u, 3u);
                            memory.store32(sampler_w_m14, stage_ptr + 0xffffffecu, 3u);
                            memory.store32(sampler_w_m10, stage_ptr + 0xfffffff0u, 3u);
                            frame.set_edx_const(2u);
                            memory.store32(sampler_w_m0c, stage_ptr + 0xfffffff4u, 2u);
                            memory.store32(sampler_w_m08, stage_ptr + 0xfffffff8u, 2u);
                            memory.store32(sampler_w_m04, stage_ptr + 0xfffffffcu, 0u);
                            stage_ptr = frame.advance_sampler_stage(stage_ptr, stage_idx);
                            ++stage_idx;
                            if (!frame.more_sampler_stages(stage_ptr)) {
                                break;
                            }
                        }

                        const std::uint32_t blend_mode = memory.load32(blend_mode_read, frame.esp_off(0x34u));
                        (void)memory.load32(clamped_step_draw_read, frame.esp_off(0x30u));
                        const std::uint32_t weight_cur = memory.load32(weight_draw_read, frame.esp_off(0x1cu));
                        const std::uint32_t scaled_w = frame.mul_clamped_by_weight(weight_cur);
                        const std::uint32_t src_surf = memory.load32(surface_src_read, frame.esp_off(0x24u));
                        frame.push_draw_args_before_weight(blend_mode);
                        memory.store32(pushed_weight_write, frame.esp_off(0x00u), scaled_w);
                        frame.push_draw_args_after_weight(src_surf);
                        memory.store32(dirty_mask_write, dirty_sampler_mask_global, dirty);
                        frame.call_draw_blur_quad();

                        const std::uint32_t dst_surf = memory.load32(surface_dst_reload, frame.esp_off(0x28u));
                        frame.zero_xmm4();
                        (void)memory.load32(unit_one_reload, unit_one_global);
                        (void)memory.load32(pass_count_reload, frame.esp_off(0x18u));
                        (void)memory.load32(step_decay_reload, frame.esp_off(0x3cu));
                        memory.store32(surface_src_swap_write, frame.esp_off(0x24u), dst_surf);
                        memory.store32(surface_dst_swap_write, frame.esp_off(0x28u), src_surf);
                    }
                }

                const std::uint32_t prev_w = memory.load32(weight_decay_read, frame.esp_off(0x1cu));
                const std::uint32_t next_w = frame.decay_weight(prev_w);
                memory.store32(weight_decay_write, frame.esp_off(0x1cu), next_w);

                const std::uint32_t prev_p = memory.load32(pass_index_inc_read, frame.esp_off(0x10u));
                const std::uint32_t next_p = frame.increment_pass_index(prev_p);
                const bool more_passes = frame.cmp_more_passes();
                memory.store32(pass_index_inc_write, frame.esp_off(0x10u), next_p);
                if (!more_passes) {
                    break;
                }
            }

            frame.pop_ebp_ebx();
        }

        const std::uint32_t final_target = memory.load32(final_target_read, frame.esp_off(0x24u));
        const bool need_resolve = frame.check_need_resolve(final_target);
        if (need_resolve) {
            frame.call_resolve_and_finish(final_target);
        } else {
            frame.finish_keep_edi();
        }

        if (any_clamped_one) return Outcome::multi_pass_clamped;
        if (any_drawn) return Outcome::single_fractional_pass;
        if (did_shader && need_resolve) return Outcome::shader_only_copy_final;
        return Outcome::no_passes_keep_source;
    }
};

} // namespace halo2::native_campaign_dof_blur_passes

#pragma once
// Native TU1.5 campaign depth-of-field pixel-shader combiner builder (20F10).
// Zeroes the 60-dword D3DPIXELSHADERDEF at 0x491788, clamps blur weight (XMM3)
// and focus bias (XMM0) to [0, 1], configures stage 0/1/2 combiner constants
// (via x87 alpha packing when focus_bias > 0 and 0x1349E0 RGB packing when
// blur_weight > 0), publishes the shader definition into [0x411568]+0x924, and
// invokes D3DDevice_SetPixelShader (0x4044B0).
#include <cstdint>

namespace halo2::native_campaign_dof_shader_apply {

inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t focus_half_scale_global = 0x46a0ccu;
inline constexpr std::uint32_t alpha_scale_global = 0x46a148u;
inline constexpr std::uint32_t d3d_device_ptr_global = 0x411568u;
inline constexpr std::uint32_t shader_def_base = 0x491788u;
inline constexpr std::uint32_t shader_def_dwords = 0x3cu;

inline constexpr std::uint32_t pack_rgb_target = 0x1349e0u;
inline constexpr std::uint32_t set_pixel_shader_target = 0x4044b0u;

inline constexpr std::uint32_t stack_frame_bytes = 0x18u;
inline constexpr std::uint32_t shader_stage_flags_or = 0x11000u;

struct campaign_dof_shader_apply {
    enum class Access : unsigned {
        unit_one_read,
        shader_zero_write,
        shader_tail_flag_write,
        focus_half_scale_read,
        local_clamped_zero_write,
        local_clamped_one_write,
        local_clamped_val_write,
        alpha_scale_read,
        local_scale_write,
        local_alpha_zero_write,
        local_clamped_fld,
        local_scale_fld,
        local_alpha_fistp,
        local_alpha_shift_read,
        local_alpha_shift_write,
        local_alpha_read,
        c0_alpha_write,
        alpha_in_pos_write,
        alpha_out_pos_write,
        alpha_in_neg_write,
        alpha_out_neg_write,
        stage0_in_write,
        stage0_out_write,
        stage1_in_write,
        stage1_out_write,
        stage_misc_write,
        local_rgb_r_write,
        local_rgb_g_write,
        local_rgb_b_write,
        c_blur_0_write,
        c_blur_1_write,
        c_blur_2_write,
        blur_comb_write,
        plain_comb_write,
        d3d_device_read,
        shader_count_write,
        dev_flag_924_write,
        dev_flag_928_write,
        dev_def_ptr_92c_write,
    };

    enum class Outcome : unsigned {
        focus_pos_with_blur,
        focus_pos_no_blur,
        focus_nonpos_with_blur,
        focus_nonpos_no_blur,
        backward_zero_fill,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.zero_xmm2();
        (void)memory.load32(unit_one_read, unit_one_global);
        frame.prologue_and_cmp_blur_zero();

        const bool backward = frame.direction_backward();
        const std::uint32_t step = backward ? 0xfffffffcu : 4u;
        std::uint32_t dst = frame.begin_shader_zero();
        for (std::uint32_t left = shader_def_dwords; left > 0u; --left) {
            memory.store32(shader_zero_write, dst, 0u);
            dst += step;
            frame.step_stosd(dst, left - 1u);
        }
        memory.store32(shader_tail_flag_write, 0x491860u, 0x8421u);

        frame.clamp_blur_weight();
        const bool focus_positive = frame.check_focus_positive();

        if (focus_positive) {
            const std::uint32_t half_sc = memory.load32(focus_half_scale_read, focus_half_scale_global);
            const int clamp_kind = frame.scale_focus_and_classify(half_sc);
            if (clamp_kind < 0) {
                memory.store32(local_clamped_zero_write, frame.esp_off(4u), frame.xmm2_bits());
            } else {
                memory.store32(local_clamped_one_write, frame.esp_off(4u), frame.xmm1_bits());
                if (clamp_kind == 0) {
                    memory.store32(local_clamped_val_write, frame.esp_off(4u), frame.xmm0_bits());
                }
            }
            const std::uint32_t a_sc = memory.load32(alpha_scale_read, alpha_scale_global);
            memory.store32(local_scale_write, frame.esp_off(0x0cu), a_sc);
            memory.store32(local_alpha_zero_write, frame.esp_off(8u), 0u);
            const std::uint32_t c_bits = memory.load32(local_clamped_fld, frame.esp_off(4u));
            frame.x87_push(c_bits);
            const std::uint32_t s_bits = memory.load32(local_scale_fld, frame.esp_off(0x0cu));
            const std::uint32_t spilled = frame.x87_mul_spill(s_bits);
            memory.store32(local_alpha_fistp, frame.esp_off(8u), spilled);
            const std::uint32_t raw_a = memory.load32(local_alpha_shift_read, frame.esp_off(8u));
            const std::uint32_t shifted = frame.shift_alpha24(raw_a);
            memory.store32(local_alpha_shift_write, frame.esp_off(8u), shifted);
            const std::uint32_t packed_a = memory.load32(local_alpha_read, frame.esp_off(8u));
            memory.store32(c0_alpha_write, 0x4917d8u, packed_a);
            frame.set_ecx_30c00();
            memory.store32(alpha_in_pos_write, 0x491790u, 0x1c121d12u);
            memory.store32(alpha_out_pos_write, 0x4917f8u, 0xc00u);
        } else {
            frame.set_ecx_30c00();
            memory.store32(alpha_in_neg_write, 0x491790u, 0x1c201d20u);
            memory.store32(alpha_out_neg_write, 0x4917f8u, 0x30c00u);
        }

        const bool has_blur = frame.cmp_blur_positive();
        memory.store32(stage0_in_write, 0x491788u, 0x18201920u);
        memory.store32(stage0_out_write, 0x4917f0u, 0x30c00u);
        memory.store32(stage1_in_write, 0x49178cu, 0x1a201b20u);
        memory.store32(stage1_out_write, 0x4917f4u, 0x30d00u);
        memory.store32(stage_misc_write, 0x4917acu, 0x1c00u);
        frame.set_eax_3();

        if (has_blur) {
            frame.push_rgb_ptr();
            const std::uint32_t bw = frame.xmm3_bits();
            memory.store32(local_rgb_r_write, frame.esp_off(0x14u), bw);
            memory.store32(local_rgb_g_write, frame.esp_off(0x18u), bw);
            memory.store32(local_rgb_b_write, frame.esp_off(0x1cu), bw);
            const std::uint32_t packed_rgb = frame.call_pack_rgb();
            memory.store32(c_blur_0_write, 0x4917b4u, packed_rgb);
            memory.store32(c_blur_1_write, 0x4917c0u, packed_rgb);
            memory.store32(c_blur_2_write, 0x4917ccu, packed_rgb);
            frame.clean_pack_rgb_arg();

            const std::uint32_t post_ecx = frame.ecx_val();
            const std::uint32_t post_edi = frame.edi_val();
            const struct { std::uint32_t pc; std::uint32_t addr; std::uint32_t val; } blur_writes[]{
                {0x21058u, 0x491810u, 0x08200940u}, {0x21062u, 0x49183cu, 0x00020c00u},
                {0x2106cu, 0x491814u, 0xcc012020u}, {0x21076u, 0x491840u, post_ecx},
                {0x2107cu, 0x491818u, 0x0c082c09u}, {0x21086u, 0x491844u, post_edi},
                {0x2108cu, 0x49181cu, 0x0a200b40u}, {0x21096u, 0x491848u, 0x00020d00u},
                {0x210a0u, 0x491820u, 0xcd012020u}, {0x210aau, 0x49184cu, 0x00030d00u},
                {0x210b4u, 0x491824u, 0x0d0a2d0bu}, {0x210beu, 0x491850u, 0x00000d00u},
                {0x210c8u, 0x491828u, 0x0c200d40u}, {0x210d2u, 0x491854u, 0x00020400u},
                {0x210dcu, 0x49182cu, 0xc4012020u}, {0x210e6u, 0x491858u, 0x00030400u},
                {0x210f0u, 0x4917a8u, 0x040c0d00u},
            };
            for (const auto &w : blur_writes) {
                frame.set_dynamic_pc(w.pc);
                memory.store32(blur_comb_write, w.addr, w.val);
            }
            frame.set_eax_8();
        } else {
            const std::uint32_t cur_ecx = frame.ecx_val();
            const struct { std::uint32_t pc; std::uint32_t addr; std::uint32_t val; } plain_writes[]{
                {0x21101u, 0x491810u, 0x08200920u}, {0x2110bu, 0x49183cu, cur_ecx},
                {0x21111u, 0x491814u, 0x0a200b20u}, {0x2111bu, 0x491840u, 0x00030d00u},
                {0x21125u, 0x491818u, 0x0c200d20u}, {0x2112fu, 0x491844u, cur_ecx},
                {0x21135u, 0x4917a8u, 0x0000000cu},
            };
            for (const auto &w : plain_writes) {
                frame.set_dynamic_pc(w.pc);
                memory.store32(plain_comb_write, w.addr, w.val);
            }
        }

        const std::uint32_t dev = memory.load32(d3d_device_read, d3d_device_ptr_global);
        const std::uint32_t stage_cfg = frame.or_stage_flags();
        memory.store32(shader_count_write, 0x49185cu, stage_cfg);
        const std::uint32_t slot = frame.set_eax_dev_slot(dev);
        memory.store32(dev_flag_924_write, slot, 1u);
        memory.store32(dev_flag_928_write, dev + 0x928u, 0u);
        memory.store32(dev_def_ptr_92c_write, dev + 0x92cu, shader_def_base);
        frame.call_set_pixel_shader_and_finish();

        if (backward) return Outcome::backward_zero_fill;
        if (focus_positive) {
            return has_blur ? Outcome::focus_pos_with_blur : Outcome::focus_pos_no_blur;
        }
        return has_blur ? Outcome::focus_nonpos_with_blur : Outcome::focus_nonpos_no_blur;
    }
};

} // namespace halo2::native_campaign_dof_shader_apply

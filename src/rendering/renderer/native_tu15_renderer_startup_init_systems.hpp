#pragma once
// Native TU1.5 renderer full startup initialization (12560).
// Guards on initialized flag 0x4922A8; initializes display defaults (run_169d0),
// display bounds (run_16a10), D3D device (run_128a0), render target / shader /
// state defaults (0x16AF0, 0x1C190, 0x1C7F0, 0x1D3D0, 4x 0x4025B0, 0x4915F0
// zero fill, 10 D3D render-state register pushes via 0x3FFDD0, 4x 0x3FFE00),
// subsystem initializers (0x1D640, 0x145E0, 0x14830, 0x1D750, 0x1D0C0, 0x1E0F0,
// 0x1EFD0), default view-palette copy (0x474CE8 -> 0x4C3AD4..0x4C3AE0), and the
// tail storage setup (0x1FB90, 0x1303C0, 0x12EBE0, 0x1030-dword zero of
// 0x52DFD8, 511x 0x20E30, bump alloc + CRC 0x166A80 + 0x20E90, 0x4922A8 = 1).
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_startup_init {

inline constexpr std::uint32_t initialized_flag_global = 0x4922a8u;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t default_mode_request_addr = 0x448e40u;
inline constexpr std::uint32_t push_buffer_size_global = 0x41272cu;
inline constexpr std::uint32_t push_buffer_limit_global = 0x412728u;
inline constexpr std::uint32_t renderer_active_flag_global = 0x47361cu;
inline constexpr std::uint32_t gamma_table_addr = 0x492368u;
inline constexpr std::uint32_t fallback_tex_out_global = 0x4915dcu;
inline constexpr std::uint32_t fallback_tex_spec_addr = 0x474da8u;
inline constexpr std::uint32_t stage_state_table_base = 0x4915f0u;
inline constexpr std::uint32_t stage_state_dwords = 0x60u;

inline constexpr std::uint32_t d3d_flags_global = 0x411570u;
inline constexpr std::uint32_t d3d_flags_or_mask = 0x3200u;
inline constexpr std::uint32_t d3d_rs_cache_65c = 0x41165cu;
inline constexpr std::uint32_t d3d_rs_cache_660 = 0x411660u;
inline constexpr std::uint32_t d3d_rs_cache_664 = 0x411664u;
inline constexpr std::uint32_t d3d_rs_cache_668 = 0x411668u;
inline constexpr std::uint32_t d3d_rs_cache_66c = 0x41166cu;
inline constexpr std::uint32_t d3d_rs_cache_670 = 0x411670u;
inline constexpr std::uint32_t d3d_rs_cache_674 = 0x411674u;
inline constexpr std::uint32_t d3d_rs_cache_678 = 0x411678u;
inline constexpr std::uint32_t d3d_rs_cache_6a0 = 0x4116a0u;
inline constexpr std::uint32_t d3d_rs_cache_6bc = 0x4116bcu;
inline constexpr std::uint32_t d3d_rs_cache_6e8 = 0x4116e8u;
inline constexpr std::uint32_t d3d_rs_cache_710 = 0x411710u;
inline constexpr std::uint32_t d3d_rs_cache_714 = 0x411714u;

inline constexpr std::uint32_t render_layer_limit_global = 0x473658u;
inline constexpr std::uint32_t render_layer_limit_val = 0x24u;
inline constexpr std::uint32_t default_palette_ptr_global = 0x474ce8u;
inline constexpr std::uint32_t active_palette_base = 0x4c3ad4u;

inline constexpr std::uint32_t tail_table_base = 0x52dfd8u;
inline constexpr std::uint32_t tail_table_dwords = 0x1030u;
inline constexpr std::uint32_t lens_slot_count = 0x1ffu;
inline constexpr std::uint32_t bump_base_global = 0x4f2950u;
inline constexpr std::uint32_t bump_offset_global = 0x4f2954u;
inline constexpr std::uint32_t bump_crc_global = 0x4f295cu;
inline constexpr std::uint32_t tail_block_ptr_global = 0x515e2cu;
inline constexpr std::uint32_t tail_block_size_bytes = 0x34u;
inline constexpr std::uint32_t stack_frame_bytes = 8u;

inline constexpr std::uint32_t display_defaults_target = 0x169d0u;
inline constexpr std::uint32_t display_bounds_target = 0x16a10u;
inline constexpr std::uint32_t device_request_target = 0x128a0u;

struct ActivePaletteLayout {
    std::uint32_t word_0; // +0x00 (0x4C3AD4)
    std::uint32_t word_1; // +0x04 (0x4C3AD8)
    std::uint32_t word_2; // +0x08 (0x4C3ADC)
    std::uint32_t handle; // +0x0C (0x4C3AE0)
};
static_assert(offsetof(ActivePaletteLayout, handle) == 0x0cu);
static_assert(sizeof(ActivePaletteLayout) == 0x10u);

struct renderer_startup_init {
    enum class Access : unsigned {
        init_flag_read,
        unit_one_read,
        push_buf_size_write,
        push_buf_limit_write,
        local_ok_device_fail_write,
        active_flag_write,
        local_ok_fallback_write,
        fallback_tex_0_read,
        fallback_tex_1_read,
        fallback_tex_2_read,
        fallback_tex_3_read,
        local_ok_reload,
        stage_table_zero_write,
        rs_678_write,
        rs_65c_write,
        rs_6bc_write,
        rs_668_write,
        rs_660_write,
        rs_66c_write,
        rs_664_write,
        rs_670_write,
        rs_674_write,
        d3d_flags_read,
        rs_6a0_write,
        rs_6e8_write,
        rs_710_write,
        d3d_flags_write,
        rs_714_write,
        local_ok_subsystem_read,
        layer_limit_write,
        default_palette_ptr_read,
        palette_src_0_read,
        palette_dst_0_write,
        palette_src_1_read,
        palette_dst_1_write,
        palette_src_2_read,
        palette_dst_2_write,
        palette_handle_write,
        local_ok_true_write,
        local_ok_false_write,
        tail_table_zero_write,
        bump_offset_read,
        bump_base_read,
        bump_offset_write,
        local_size_write,
        tail_block_ptr_write,
        local_ok_final_read,
        init_flag_write,
    };

    enum class Outcome : unsigned {
        already_initialized,
        device_request_failed,
        fallback_texture_failed,
        subsystem_init_failed,
        initialized_forward,
        initialized_backward,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t already = memory.load8(init_flag_read, initialized_flag_global);
        if (frame.prologue_already_initialized(already)) {
            frame.finish_already();
            return Outcome::already_initialized;
        }

        frame.push_esi_edi_and_call_defaults();
        (void)memory.load32(unit_one_read, unit_one_global);
        frame.call_display_bounds();
        memory.store32(push_buf_size_write, push_buffer_size_global, 0x100000u);
        memory.store32(push_buf_limit_write, push_buffer_limit_global, 0x8000u);

        bool dev_failed = false;
        bool fb_failed = false;
        bool sub_failed = false;

        if (!frame.call_device_request()) {
            memory.store8(local_ok_device_fail_write, frame.local_ok_addr(), 0u);
            dev_failed = true;
        } else {
            frame.set_esi_gamma();
            memory.store8(active_flag_write, renderer_active_flag_global, 1u);
            frame.call_early_render_setup();
            const std::uint32_t tex_ok = frame.call_fallback_texture_init();
            const bool tex_good = frame.test_fallback_ok(tex_ok);
            memory.store8(local_ok_fallback_write, frame.local_ok_addr(), tex_ok & 0xffu);
            std::uint32_t ok_dl = tex_ok & 0xffu;
            if (tex_good) {
                const std::uint32_t t0 = memory.load32(fallback_tex_0_read, fallback_tex_out_global);
                frame.call_bind_fallback_stage(0u, t0);
                const std::uint32_t t1 = memory.load32(fallback_tex_1_read, fallback_tex_out_global);
                frame.call_bind_fallback_stage(1u, t1);
                const std::uint32_t t2 = memory.load32(fallback_tex_2_read, fallback_tex_out_global);
                frame.call_bind_fallback_stage(2u, t2);
                const std::uint32_t t3 = memory.load32(fallback_tex_3_read, fallback_tex_out_global);
                frame.call_bind_fallback_stage(3u, t3);
                ok_dl = memory.load8(local_ok_reload, frame.local_ok_addr());
            } else {
                fb_failed = true;
            }

            const bool stage_ok = frame.begin_stage_table_zero(ok_dl);
            const bool stage_back = frame.direction_backward();
            std::uint32_t st_dst = stage_state_table_base;
            const std::uint32_t st_step = stage_back ? 0xfffffffcu : 4u;
            for (std::uint32_t left = stage_state_dwords; left > 0u; --left) {
                memory.store32(stage_table_zero_write, st_dst, 0u);
                st_dst += st_step;
                frame.step_stosd(st_dst, left - 1u);
            }

            if (stage_ok) {
                frame.call_d3d_rs_batch_head();
                memory.store32(rs_678_write, d3d_rs_cache_678, 1u);
                frame.call_d3d_rs_0x3ffdd0(0x12682u, 0x12687u);
                frame.push_ebx_for_3ffa90();
                memory.store32(rs_65c_write, d3d_rs_cache_65c, 0x203u);
                frame.call_d3d_rs_after_65c();
                memory.store32(rs_6bc_write, d3d_rs_cache_6bc, 0u);
                frame.call_d3d_rs_0x3ffdd0(0x126b0u, 0x126b5u);
                frame.prep_rs_reg(0x204u, 0x4033cu);
                memory.store32(rs_668_write, d3d_rs_cache_668, 0u);
                frame.call_d3d_rs_0x3ffdd0(0x126c5u, 0x126cau);
                frame.prep_rs_zero_edx(0x40340u);
                memory.store32(rs_660_write, d3d_rs_cache_660, 0x204u);
                frame.call_d3d_rs_0x3ffdd0(0x126dbu, 0x126e0u);
                frame.prep_rs_zero_edx(0x40304u);
                memory.store32(rs_66c_write, d3d_rs_cache_66c, 0u);
                frame.call_d3d_rs_0x3ffdd0(0x126edu, 0x126f2u);
                frame.prep_rs_reg(1u, 0x40344u);
                memory.store32(rs_664_write, d3d_rs_cache_664, 0u);
                frame.call_d3d_rs_0x3ffdd0(0x12702u, 0x12707u);
                frame.prep_rs_zero_edx(0x40348u);
                memory.store32(rs_670_write, d3d_rs_cache_670, 1u);
                frame.call_d3d_rs_0x3ffdd0(0x12718u, 0x1271du);
                frame.prep_rs_reg(0x8006u, 0x40350u);
                memory.store32(rs_674_write, d3d_rs_cache_674, 0u);
                frame.call_d3d_rs_0x3ffdd0(0x1272du, 0x12732u);

                const std::uint32_t d3d_fl = memory.load32(d3d_flags_read, d3d_flags_global);
                const std::uint32_t next_fl = frame.or_d3d_flags_and_prep_stage0(d3d_fl);
                memory.store32(rs_6a0_write, d3d_rs_cache_6a0, 0x8006u);
                memory.store32(rs_6e8_write, d3d_rs_cache_6e8, 1u);
                memory.store32(rs_710_write, d3d_rs_cache_710, 0u);
                memory.store32(d3d_flags_write, d3d_flags_global, next_fl);
                memory.store32(rs_714_write, d3d_rs_cache_714, 1u);
                frame.call_four_stage_resets();
            }
        }

        frame.call_resource_storage_init();
        const std::uint32_t ok_before_sub = memory.load8(local_ok_subsystem_read, frame.local_ok_addr());
        bool all_sub_ok = false;
        if (frame.test_byte_nonzero_ebx(ok_before_sub)) {
            if (frame.call_sub_bool(0x145e0u, 0x1279fu, 0x127a4u) &&
                frame.call_sub_bool(0x14830u, 0x127a8u, 0x127adu) &&
                frame.call_sub_bool(0x1d750u, 0x127b1u, 0x127b6u) &&
                frame.call_sub_bool(0x1d0c0u, 0x127bau, 0x127bfu) &&
                frame.call_sub_bool(0x1e0f0u, 0x127c3u, 0x127c8u)) {
                memory.store32(layer_limit_write, render_layer_limit_global, render_layer_limit_val);
                if (frame.call_sub_bool(0x1efd0u, 0x127d6u, 0x127dbu)) {
                    const std::uint32_t pal = memory.load32(default_palette_ptr_read, default_palette_ptr_global);
                    const std::uint32_t w0 = memory.load32(palette_src_0_read, pal + 0u);
                    memory.store32(palette_dst_0_write, active_palette_base + 0u, w0);
                    const std::uint32_t w1 = memory.load32(palette_src_1_read, pal + 4u);
                    memory.store32(palette_dst_1_write, active_palette_base + 4u, w1);
                    const std::uint32_t w2 = memory.load32(palette_src_2_read, pal + 8u);
                    memory.store32(palette_dst_2_write, active_palette_base + 8u, w2);
                    memory.store32(palette_handle_write, active_palette_base + 0x0cu, 0xffffffffu);
                    memory.store8(local_ok_true_write, frame.local_ok_addr(), 1u);
                    all_sub_ok = true;
                }
            }
            if (!all_sub_ok) {
                sub_failed = true;
            }
        }
        if (!all_sub_ok) {
            memory.store8(local_ok_false_write, frame.local_ok_addr(), 0u);
        }

        frame.call_tail_pre_inits();
        const bool tail_back = frame.direction_backward();
        std::uint32_t t_dst = frame.begin_tail_table_zero();
        const std::uint32_t t_step = tail_back ? 0xfffffffcu : 4u;
        for (std::uint32_t left = tail_table_dwords; left > 0u; --left) {
            memory.store32(tail_table_zero_write, t_dst, 0u);
            t_dst += t_step;
            frame.step_stosd(t_dst, left - 1u);
        }

        frame.init_lens_slots();

        const std::uint32_t bump_off = memory.load32(bump_offset_read, bump_offset_global);
        const std::uint32_t bump_base = memory.load32(bump_base_read, bump_base_global);
        const std::uint32_t block = frame.compute_tail_block(bump_off, bump_base);
        const std::uint32_t next_off = frame.advance_bump_offset(bump_off);
        memory.store32(bump_offset_write, bump_offset_global, next_off);
        frame.prepare_tail_crc();
        memory.store32(local_size_write, frame.local_crc_size_addr(), tail_block_size_bytes);
        frame.call_tail_crc();
        memory.store32(tail_block_ptr_write, tail_block_ptr_global, block);
        frame.call_tail_state_init();

        const std::uint32_t final_ok = memory.load8(local_ok_final_read, frame.local_ok_addr());
        if (frame.test_final_ok_and_pop_esi_edi(final_ok)) {
            memory.store8(init_flag_write, initialized_flag_global, 1u);
        }
        frame.finish_already();

        if (dev_failed) return Outcome::device_request_failed;
        if (fb_failed) return Outcome::fallback_texture_failed;
        if (sub_failed) return Outcome::subsystem_init_failed;
        return tail_back ? Outcome::initialized_backward : Outcome::initialized_forward;
    }
};

} // namespace halo2::native_renderer_startup_init

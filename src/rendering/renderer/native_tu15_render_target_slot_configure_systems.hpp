#pragma once
// Native TU1.5 render target slot descriptor configurator (1DF00).
// Configures RenderTargetSlotLayout[slot] at 0x4C1378 + slot*0x98: builds the
// primary D3DTexture header (+0x04..+0x14) via run_1d6d0, populates 0..4
// mip-level D3DSurface headers (+0x18..+0x74, stride 0x18) via run_1d6d0,
// tracks total surface byte size (+0x7C), and handles null-surface logging
// into [0x56E190] (capped at 10). Returns AL = 1/0 (stdcall RET 28).
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_target_slot_configure {

inline constexpr std::uint32_t render_target_table_base = 0x4c1378u;
inline constexpr std::uint32_t render_target_slot_stride = 0x98u;
inline constexpr std::uint32_t null_surface_counter_global = 0x56e190u;
inline constexpr std::uint32_t max_null_surface_logs = 10u;
inline constexpr std::uint32_t max_mip_levels = 4u;

inline constexpr std::uint32_t format_pack_target = 0x1d6d0u;

inline constexpr std::uint32_t d3d_common_texture = 0x40001u;
inline constexpr std::uint32_t d3d_common_surface = 0x50001u;
inline constexpr std::uint32_t d3d_type_mask = 0x70000u;
inline constexpr std::uint32_t d3d_type_pushbuffer = 0x20000u;
inline constexpr std::uint32_t d3d_data_addr_mask = 0x0fffffffu;
inline constexpr std::uint32_t mip_surface_stride = 0x18u;
inline constexpr std::uint32_t stack_cleanup_bytes = 28u;

struct RenderTargetSlotLayout {
    std::uint32_t format_type;    // +0x00
    std::uint32_t tex_common;     // +0x04
    std::uint32_t tex_data;       // +0x08
    std::uint32_t tex_lock;       // +0x0C
    std::uint32_t tex_format;     // +0x10
    std::uint32_t tex_size;       // +0x14
    std::byte mips[0x60u];        // +0x18..+0x77 (4 x 0x18)
    std::uint32_t mip_count;      // +0x78
    std::uint32_t total_bytes;    // +0x7C
    std::uint32_t width;          // +0x80
    std::uint32_t height;         // +0x84
    std::uint32_t backing_ptr;    // +0x88
    std::uint32_t reserved_8c;    // +0x8C
    std::uint32_t pad_90;         // +0x90
    std::uint8_t is_linear;       // +0x94
    std::uint8_t locked_flag;     // +0x95
};
static_assert(offsetof(RenderTargetSlotLayout, tex_common) == 0x04u);
static_assert(offsetof(RenderTargetSlotLayout, tex_format) == 0x10u);
static_assert(offsetof(RenderTargetSlotLayout, tex_size) == 0x14u);
static_assert(offsetof(RenderTargetSlotLayout, mip_count) == 0x78u);
static_assert(offsetof(RenderTargetSlotLayout, backing_ptr) == 0x88u);
static_assert(offsetof(RenderTargetSlotLayout, is_linear) == 0x94u);
static_assert(offsetof(RenderTargetSlotLayout, locked_flag) == 0x95u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct render_target_slot_configure {
    enum class Access : unsigned {
        arg_surface_read,
        slot_backing_chk_read,
        slot_locked_chk_read,
        arg_type_read,
        arg_mips_read,
        arg_width_read,
        slot_type_write,
        arg_height_read,
        local_offset_zero_write,
        slot_width_write,
        slot_height_write,
        slot_backing_write,
        slot_reserved_write,
        slot_total_zero_write,
        slot_tex_data_zero_write,
        slot_tex_lock_zero_write,
        slot_mip_count_write,
        arg_linear_byte_read,
        slot_linear_byte_write,
        slot_tex_common_write,
        arg_height_tex_read,
        arg_fmt_variant_tex_read,
        slot_tex_size_write,
        arg_mips_tex_read,
        slot_tex_format_write,
        tex_common_rel_read,
        tex_data_rel_read,
        tex_data_rel_write,
        slot_mip_count_loop_read,
        local_iter_zero_write,
        arg_width_base_read,
        arg_height_base_read,
        local_base_bytes_write,
        local_shift_zero_write,
        local_base_bytes_reload,
        local_iter_reload,
        local_shift_read,
        local_offset_read,
        mip_common_write,
        slot_tex_data_mip_read,
        mip_data_write,
        slot_tex_lock_mip_read,
        mip_lock_write,
        slot_tex_size_mip_read,
        arg_height_mip_read,
        mip_size_write,
        arg_width_mip_read,
        arg_fmt_variant_mip_read,
        arg_linear_mip_read,
        mip_format_write,
        local_offset_upd_read,
        mip_parent_write,
        tex_common_inc_read,
        slot_total_bytes_read,
        local_shift_upd_read,
        local_offset_upd_write,
        local_iter_upd_read,
        tex_common_inc_write,
        slot_total_bytes_write,
        slot_mip_count_cmp_read,
        local_iter_upd_write,
        local_shift_upd_write,
        null_counter_read,
        null_counter_write,
    };

    enum class Outcome : unsigned {
        null_surface_logged,
        null_surface_capped,
        slot_already_occupied,
        configured_zero_mips,
        configured_with_mips,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t slot_index) {
        using enum Access;

        frame.prologue_push_ecx_ebp();
        const std::uint32_t surf_ptr = memory.load32(arg_surface_read, frame.esp_off(0x24u));
        if (frame.test_null_surface_and_push_esi(surf_ptr, slot_index)) {
            const std::uint32_t cnt = memory.load32(null_counter_read, null_surface_counter_global);
            if (frame.null_counter_below_cap(cnt)) {
                const std::uint32_t next_cnt = frame.inc_counter_and_pop_esi(cnt);
                memory.store32(null_counter_write, null_surface_counter_global, next_cnt);
                frame.finish_after_esi_popped();
                return Outcome::null_surface_logged;
            }
            frame.finish_from_1e0bd();
            return Outcome::null_surface_capped;
        }

        const std::uint32_t slot = frame.compute_slot_ptr(slot_index);
        const std::uint32_t cur_back = memory.load32(
            slot_backing_chk_read, at(slot, offsetof(RenderTargetSlotLayout, backing_ptr)));
        if (!frame.is_zero_ecx(cur_back)) {
            frame.finish_occupied();
            return Outcome::slot_already_occupied;
        }
        const std::uint32_t cur_lock = memory.load8(
            slot_locked_chk_read, at(slot, offsetof(RenderTargetSlotLayout, locked_flag)));
        if (frame.test_byte_nonzero(cur_lock)) {
            frame.finish_occupied();
            return Outcome::slot_already_occupied;
        }

        const std::uint32_t fmt_type = memory.load32(arg_type_read, frame.esp_off(0x10u));
        const std::uint32_t raw_mips = memory.load32(arg_mips_read, frame.esp_off(0x24u));
        frame.cmp_mips_zero_and_push_edi(raw_mips);
        const std::uint32_t width = memory.load32(arg_width_read, frame.esp_off(0x18u));
        memory.store32(slot_type_write, at(slot, offsetof(RenderTargetSlotLayout, format_type)), fmt_type);
        const std::uint32_t height = memory.load32(arg_height_read, frame.esp_off(0x1cu));
        memory.store32(local_offset_zero_write, frame.esp_off(0x2cu), 0u);
        memory.store32(slot_width_write, at(slot, offsetof(RenderTargetSlotLayout, width)), width);
        memory.store32(slot_height_write, at(slot, offsetof(RenderTargetSlotLayout, height)), height);
        memory.store32(slot_backing_write, at(slot, offsetof(RenderTargetSlotLayout, backing_ptr)), surf_ptr);
        memory.store32(slot_reserved_write, at(slot, offsetof(RenderTargetSlotLayout, reserved_8c)), 0u);

        const std::uint32_t clamped_mips = frame.clamp_mip_count(raw_mips);
        memory.store32(slot_total_zero_write, at(slot, offsetof(RenderTargetSlotLayout, total_bytes)), 0u);
        memory.store32(slot_tex_data_zero_write, at(slot, offsetof(RenderTargetSlotLayout, tex_data)), 0u);
        memory.store32(slot_tex_lock_zero_write, at(slot, offsetof(RenderTargetSlotLayout, tex_lock)), 0u);
        const std::uint32_t packed_size = frame.pack_linear_size(width, height);
        memory.store32(slot_mip_count_write, at(slot, offsetof(RenderTargetSlotLayout, mip_count)), clamped_mips);

        const std::uint32_t lin_byte = memory.load8(arg_linear_byte_read, frame.esp_off(0x24u));
        const std::uint32_t tex_ptr = frame.prepare_linear_mask_and_push_ebx(lin_byte, slot);
        memory.store8(slot_linear_byte_write, at(slot, offsetof(RenderTargetSlotLayout, is_linear)), lin_byte & 0xffu);
        memory.store32(slot_tex_common_write, tex_ptr, d3d_common_texture);
        const std::uint32_t tex_size_val = frame.select_linear_size(packed_size);
        const std::uint32_t h_tex = memory.load32(arg_height_tex_read, frame.esp_off(0x20u));
        frame.push_tex_height(h_tex);
        (void)memory.load8(arg_fmt_variant_tex_read, frame.esp_off(0x28u));
        memory.store32(slot_tex_size_write, at(slot, offsetof(RenderTargetSlotLayout, tex_size)), tex_size_val);
        (void)memory.load32(arg_mips_tex_read, frame.esp_off(0x30u));
        const std::uint32_t tex_fmt = frame.call_format_pack_tex(width);
        memory.store32(slot_tex_format_write, at(slot, offsetof(RenderTargetSlotLayout, tex_format)), tex_fmt);

        const std::uint32_t tc = memory.load32(tex_common_rel_read, tex_ptr);
        const std::uint32_t td = memory.load32(tex_data_rel_read, at(tex_ptr, 4u));
        const std::uint32_t new_td = frame.relocate_tex_data(tc, td, surf_ptr);
        memory.store32(tex_data_rel_write, at(tex_ptr, 4u), new_td);

        const std::uint32_t loop_mips = memory.load32(
            slot_mip_count_loop_read, at(slot, offsetof(RenderTargetSlotLayout, mip_count)));
        const bool has_mips = frame.zero_eax_and_check_positive(loop_mips);
        memory.store32(local_iter_zero_write, frame.esp_off(0x2cu), 0u);

        if (!has_mips) {
            frame.finish_success();
            return Outcome::configured_zero_mips;
        }

        const std::uint32_t bw = memory.load32(arg_width_base_read, frame.esp_off(0x1cu));
        const std::uint32_t bh = memory.load32(arg_height_base_read, frame.esp_off(0x20u));
        const std::uint32_t base_bytes = frame.compute_base_bytes(bw, bh);
        memory.store32(local_base_bytes_write, frame.esp_off(0x10u), base_bytes);
        memory.store32(local_shift_zero_write, frame.esp_off(0x18u), 0u);
        std::uint32_t mip_ptr = frame.init_mip_ptr(slot);

        std::uint32_t cur_base = base_bytes;
        std::uint32_t iter = 0u;
        for (;;) {
            if (iter > 0u) {
                cur_base = memory.load32(local_base_bytes_reload, frame.esp_off(0x10u));
                iter = memory.load32(local_iter_reload, frame.esp_off(0x2cu));
            }
            const std::uint32_t shift_amt = memory.load32(local_shift_read, frame.esp_off(0x18u));
            const std::uint32_t cur_off = memory.load32(local_offset_read, frame.esp_off(0x30u));
            const std::uint32_t mip_bytes = frame.shr_mip_bytes(cur_base, shift_amt);
            memory.store32(mip_common_write, mip_ptr - 4u, d3d_common_surface);
            const std::uint32_t base_td = memory.load32(
                slot_tex_data_mip_read, at(slot, offsetof(RenderTargetSlotLayout, tex_data)));
            memory.store32(mip_data_write, mip_ptr, frame.add_mip_data(base_td, cur_off));
            const std::uint32_t base_tl = memory.load32(
                slot_tex_lock_mip_read, at(slot, offsetof(RenderTargetSlotLayout, tex_lock)));
            memory.store32(mip_lock_write, mip_ptr + 4u, base_tl);
            const std::uint32_t base_ts = memory.load32(
                slot_tex_size_mip_read, at(slot, offsetof(RenderTargetSlotLayout, tex_size)));
            const std::uint32_t h_m = memory.load32(arg_height_mip_read, frame.esp_off(0x20u));
            memory.store32(mip_size_write, mip_ptr + 0x0cu, base_ts);
            frame.push_mip_height(h_m, iter);
            const std::uint32_t w_m = memory.load32(arg_width_mip_read, frame.esp_off(0x20u));
            const std::uint32_t w_shifted = frame.shift_mip_width(w_m, iter);
            (void)memory.load8(arg_fmt_variant_mip_read, frame.esp_off(0x28u));
            frame.push_mip_width(w_shifted);
            (void)memory.load8(arg_linear_mip_read, frame.esp_off(0x30u));
            const std::uint32_t m_fmt = frame.call_format_pack_mip();
            memory.store32(mip_format_write, mip_ptr + 8u, m_fmt);

            const std::uint32_t off_prev = memory.load32(local_offset_upd_read, frame.esp_off(0x30u));
            memory.store32(mip_parent_write, mip_ptr + 0x10u, tex_ptr);
            const std::uint32_t tc_prev = memory.load32(tex_common_inc_read, tex_ptr);
            const std::uint32_t tot_prev = memory.load32(
                slot_total_bytes_read, at(slot, offsetof(RenderTargetSlotLayout, total_bytes)));
            const std::uint32_t next_off = frame.add_off(off_prev, mip_bytes);
            const std::uint32_t next_tot = frame.add_tot(tot_prev, mip_bytes);
            const std::uint32_t sh_prev = memory.load32(local_shift_upd_read, frame.esp_off(0x18u));
            const std::uint32_t next_tc = frame.inc_tex_common(tc_prev);
            memory.store32(local_offset_upd_write, frame.esp_off(0x30u), next_off);
            const std::uint32_t iter_prev = memory.load32(local_iter_upd_read, frame.esp_off(0x2cu));
            memory.store32(tex_common_inc_write, tex_ptr, next_tc);
            memory.store32(slot_total_bytes_write, at(slot, offsetof(RenderTargetSlotLayout, total_bytes)), next_tot);
            const std::uint32_t mips_lim = memory.load32(
                slot_mip_count_cmp_read, at(slot, offsetof(RenderTargetSlotLayout, mip_count)));

            std::uint32_t next_iter = 0u;
            std::uint32_t next_sh = 0u;
            const bool more = frame.step_mip_loop(iter_prev, sh_prev, mip_ptr, mips_lim, next_iter, next_sh);
            memory.store32(local_iter_upd_write, frame.esp_off(0x2cu), next_iter);
            memory.store32(local_shift_upd_write, frame.esp_off(0x18u), next_sh);
            iter = next_iter;
            if (!more) break;
        }

        frame.finish_success();
        return Outcome::configured_with_mips;
    }
};

} // namespace halo2::native_render_target_slot_configure

#pragma once
// Native TU1.5 cloth spring constraint relaxation step (119E70).
// Pure logic: syncs live attachments (11A160), computes clamped relaxation
// iterations [1, 15] from tag iterations + cloth speed * [0x46A0E4], solves
// distance constraints across cloth_def->links respecting pinned vertex bits,
// resets cloth (11AB10) if a link correction exceeds [0x46A11C], and re-syncs
// attachments after each outer pass.
#include <cstddef>
#include <cstdint>

namespace halo2::native_cloth_relax_constraints {

inline constexpr std::uint32_t cloth_table_global = 0x4ecc08u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t speed_iter_scale_global = 0x46a0e4u;
inline constexpr std::uint32_t epsilon_float_global = 0x46a0ecu;
inline constexpr std::uint32_t one_float_global = 0x46a0d0u;
inline constexpr std::uint32_t half_float_global = 0x46a0ccu;
inline constexpr std::uint32_t reset_limit_global = 0x46a11cu;

inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t cloth_stride = 0x1258u;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t min_iterations = 1u;
inline constexpr std::uint32_t max_iterations = 15u;
inline constexpr std::uint32_t fast_sqrt_magic = 0x1fc00000u;
inline constexpr std::uint32_t link_stride = 0x10u;
inline constexpr std::uint32_t frame_bytes = 0x1cu;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct ClothTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ClothTable, data_ptr) == 0x44u);

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct ClothDefinition {
    std::uint8_t reserved[0x1e];
    std::int16_t base_iterations;
    std::uint8_t reserved2[0x44];
    std::int32_t link_count;
    std::uint32_t links_ptr;
};
static_assert(offsetof(ClothDefinition, base_iterations) == 0x1eu);
static_assert(offsetof(ClothDefinition, link_count) == 0x64u);
static_assert(offsetof(ClothDefinition, links_ptr) == 0x68u);

struct ClothLink {
    std::uint32_t pad;
    std::int16_t vert0;
    std::int16_t vert1;
    std::uint32_t rest_length_bits;
    std::uint32_t pad2;
};
static_assert(sizeof(ClothLink) == 0x10u);
static_assert(offsetof(ClothLink, vert0) == 0x4u);
static_assert(offsetof(ClothLink, vert1) == 0x6u);
static_assert(offsetof(ClothLink, rest_length_bits) == 0x8u);

struct ClothInstance {
    std::uint32_t header_word;
    std::uint32_t tag_datum;
    std::uint8_t reserved[0x14];
    std::uint32_t speed_bits;
    std::uint32_t first_vertex_pos[3];
    std::uint8_t reserved2[0x11f4];
    std::uint32_t pinned_bitset[4];
};
static_assert(offsetof(ClothInstance, tag_datum) == 0x4u);
static_assert(offsetof(ClothInstance, speed_bits) == 0x1cu);
static_assert(offsetof(ClothInstance, first_vertex_pos) == 0x20u);
static_assert(offsetof(ClothInstance, pinned_bitset) == 0x1220u);

namespace cloth_relax_constraints {

enum class Access : unsigned {
    cloth_table_read,
    tag_instances_read,
    cloth_data_read,
    arg_cloth_handle_read,
    cloth_tag_read,
    cloth_def_read,
    local_cdef_write,
    base_iters_read,
    cloth_speed_read,
    speed_scale_read,
    local_iters_write,
    local_iters_clamp_write,
    local_outer_init_write,
    link_count_check_read,
    local_link_idx_init_write,
    local_link_off_init_write,
    links_ptr_read, local_link_off_read,
    link_v0_read, link_v1_read, link_rest_read,
    v1_y_read, v0_y_read,
    v1_z_read, v0_z_read,
    v1_x_read, v0_x_read,
    local_dsq_write, local_dsq_read,
    epsilon_read,
    local_approx_write, local_approx_read,
    link_v0_pin_read, one_float_read, v0_pin_word_read,
    half_float_read, local_scale_write,
    v0_pos_y_read, v0_pos_x_read, v0_pos_z_read,
    v0_pos_x_write1, v0_pos_y_write1, v0_pos_z_write1,
    link_v1_pin_for_v0_read, v1_pin_word_for_v0_read,
    v0_pos_x_write2, v0_pos_y_write2, v0_pos_z_write2,
    link_v1_pin_read, v1_pin_word_read,
    v1_pos_x_read, v1_pos_y_read, v1_pos_z_read,
    v1_pos_x_write1, v1_pos_y_write1, v1_pos_z_write1,
    link_v0_pin_for_v1_read, v0_pin_word_for_v1_read,
    v1_pos_x_write2, v1_pos_y_write2, v1_pos_z_write2,
    local_scale_x87_read, reset_limit_read,
    arg_cloth_handle_reset_read,
    local_outer_dec_read, local_outer_dec_write,
    local_link_idx_reload_read, local_link_off_reload_read,
    local_cdef_reload_read, link_count_loop_read,
    local_link_idx_write, local_link_off_write,
    local_iters_reload_read, arg_cloth_handle_sync_read,
    local_outer_reload_read, local_outer_write,
};

enum class Outcome : unsigned {
    empty_links,
    relaxed_no_reset,
    relaxed_with_reset,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.alloc_frame(frame_bytes);
    const std::uint32_t ctbl = memory.load32(cloth_table_read, cloth_table_global);
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    frame.push_ebx();
    const std::uint32_t cdata = memory.load32(cloth_data_read, ctbl + offsetof(ClothTable, data_ptr));
    frame.push_ebp();
    const std::uint32_t ch = memory.load32(arg_cloth_handle_read, frame.esp_off(0x28u));
    frame.push_esi_edi();
    const std::uint32_t coff = frame.compute_cloth_offset(ch, handle_index_mask, cloth_stride);
    const std::uint32_t ctag = memory.load32(cloth_tag_read, cdata + coff + offsetof(ClothInstance, tag_datum));
    const std::uint32_t inst = frame.finish_inst_and_tag_off(coff, cdata, ctag, handle_index_mask, tag_entry_shift);
    const std::uint32_t cdef = memory.load32(cloth_def_read, tags + frame.ecx_val() + offsetof(TagInstance, definition_ptr));
    frame.set_eax_handle(ch);
    memory.store32(local_cdef_write, frame.esp_off(0x28u), cdef);
    frame.call_sync_entry();

    const std::uint16_t base_it = memory.load16(base_iters_read, cdef + offsetof(ClothDefinition, base_iterations));
    const std::uint32_t spd = memory.load32(cloth_speed_read, inst + offsetof(ClothInstance, speed_bits));
    const std::uint32_t sp_sc = memory.load32(speed_scale_read, speed_iter_scale_global);
    const auto [raw_iters, clamped, clamped_val] = frame.compute_clamped_iters(base_it, spd, sp_sc, min_iterations, max_iterations);
    memory.store32(local_iters_write, frame.esp_off(0x1cu), raw_iters);
    if (clamped) {
        memory.store32(local_iters_clamp_write, frame.esp_off(0x1cu), clamped_val);
    }

    const bool has_iters = frame.zero_eax_and_cmp_iters_gt_zero();
    memory.store32(local_outer_init_write, frame.esp_off(0x10u), 0u);
    bool any_links = false;
    bool any_reset = false;
    if (has_iters) {
        bool first_outer = true;
        do {
            if (!first_outer) frame.zero_eax();
            first_outer = false;

            const std::uint32_t lcnt = memory.load32(link_count_check_read, frame.esi_val() + offsetof(ClothDefinition, link_count));
            const bool has_links = frame.cmp_lcnt_gt_zero(lcnt);
            memory.store32(local_link_idx_init_write, frame.esp_off(0x20u), 0u);
            if (has_links) {
                any_links = true;
                memory.store32(local_link_off_init_write, frame.esp_off(0x18u), 0u);
                do {
                    const std::uint32_t lbase = memory.load32(links_ptr_read, frame.esi_val() + offsetof(ClothDefinition, links_ptr));
                    const std::uint32_t loff = memory.load32(local_link_off_read, frame.esp_off(0x18u));
                    const std::uint32_t link = frame.add_lbase_loff(lbase, loff);

                    const std::uint16_t v0 = memory.load16(link_v0_read, link + offsetof(ClothLink, vert0));
                    const std::uint32_t v0_ptr = frame.compute_v0_ptr(v0, inst + offsetof(ClothInstance, first_vertex_pos));
                    const std::uint16_t v1 = memory.load16(link_v1_read, link + offsetof(ClothLink, vert1));
                    const std::uint32_t rest_b = memory.load32(link_rest_read, link + offsetof(ClothLink, rest_length_bits));
                    const std::uint32_t v1_off = frame.compute_v1_off(v1, rest_b);
                    const std::uint32_t v1_ptr_base = inst + offsetof(ClothInstance, first_vertex_pos) + v1_off;

                    const std::uint32_t v1y = memory.load32(v1_y_read, v1_ptr_base + 4u);
                    const std::uint32_t v0y = memory.load32(v0_y_read, v0_ptr + 4u);
                    const std::uint32_t v1z = memory.load32(v1_z_read, v1_ptr_base + 8u);
                    const std::uint32_t v0z = memory.load32(v0_z_read, v0_ptr + 8u);
                    const std::uint32_t v1x = memory.load32(v1_x_read, v1_ptr_base + 0u);
                    const std::uint32_t v0x = memory.load32(v0_x_read, v0_ptr + 0u);
                    frame.compute_delta_and_dsq(v1y, v0y, v1z, v0z, v1x, v0x, v1_ptr_base);
                    memory.store32(local_dsq_write, frame.esp_off(0x24u), frame.xmm1_bits());
                    const std::uint32_t dsq_bits = memory.load32(local_dsq_read, frame.esp_off(0x24u));
                    const std::uint32_t eps_b = memory.load32(epsilon_read, epsilon_float_global);
                    const std::uint32_t approx_bits = frame.fast_sqrt_bits(dsq_bits, eps_b, fast_sqrt_magic);
                    memory.store32(local_approx_write, frame.esp_off(0x14u), approx_bits);
                    const std::uint32_t approx_r = memory.load32(local_approx_read, frame.esp_off(0x14u));
                    frame.clamp_approx_and_sq_rest(approx_r);

                    const std::uint16_t v0_p = memory.load16(link_v0_pin_read, link + offsetof(ClothLink, vert0));
                    const std::uint32_t one_b = memory.load32(one_float_read, one_float_global);
                    const std::uint32_t v0_pw_addr = frame.prep_dir_and_v0_pin(v0_p, one_b, inst + offsetof(ClothInstance, pinned_bitset));
                    const std::uint32_t v0_pw = memory.load32(v0_pin_word_read, v0_pw_addr);
                    const bool v0_free = frame.test_v0_free(v0_pw);
                    const std::uint32_t half_b = memory.load32(half_float_read, half_float_global);
                    frame.compute_scale_pre(half_b);
                    memory.store32(local_scale_write, frame.esp_off(0x14u), frame.xmm0_bits());
                    frame.scale_corr_vec();

                    if (v0_free) {
                        const std::uint32_t p0y = memory.load32(v0_pos_y_read, v0_ptr + 4u);
                        const std::uint32_t p0x = memory.load32(v0_pos_x_read, v0_ptr + 0u);
                        frame.sub_v0_xy(p0y, p0x);
                        const std::uint32_t p0z = memory.load32(v0_pos_z_read, v0_ptr + 8u);
                        frame.sub_v0_x_finish(p0z);
                        memory.store32(v0_pos_x_write1, v0_ptr + 0u, frame.xmm0_bits());
                        memory.store32(v0_pos_y_write1, v0_ptr + 4u, frame.xmm1_bits());
                        frame.sub_v0_z();
                        memory.store32(v0_pos_z_write1, v0_ptr + 8u, frame.xmm5_bits());

                        const std::uint16_t v1_p = memory.load16(link_v1_pin_for_v0_read, link + offsetof(ClothLink, vert1));
                        const std::uint32_t v1_pw_addr = frame.prep_pin_addr_ebx(v1_p, inst + offsetof(ClothInstance, pinned_bitset));
                        const std::uint32_t v1_pw = memory.load32(v1_pin_word_for_v0_read, v1_pw_addr);
                        if (frame.test_pinned_ebp(v1_pw)) {
                            frame.sub_v0_second_x();
                            memory.store32(v0_pos_x_write2, v0_ptr + 0u, frame.xmm0_bits());
                            frame.sub_v0_second_yz();
                            memory.store32(v0_pos_y_write2, v0_ptr + 4u, frame.xmm1_bits());
                            memory.store32(v0_pos_z_write2, v0_ptr + 8u, frame.xmm5_bits());
                        }
                    }

                    const std::uint16_t v1_p2 = memory.load16(link_v1_pin_read, link + offsetof(ClothLink, vert1));
                    const std::uint32_t v1_pw_addr2 = frame.prep_pin_addr_edx(v1_p2, inst + offsetof(ClothInstance, pinned_bitset));
                    const std::uint32_t v1_pw2 = memory.load32(v1_pin_word_read, v1_pw_addr2);
                    if (frame.test_free_ebx(v1_pw2)) {
                        const std::uint32_t p1x = memory.load32(v1_pos_x_read, v1_ptr_base + 0u);
                        const std::uint32_t p1y = memory.load32(v1_pos_y_read, v1_ptr_base + 4u);
                        const std::uint32_t p1z = memory.load32(v1_pos_z_read, v1_ptr_base + 8u);
                        frame.add_v1_xz(p1x, p1y, p1z);
                        memory.store32(v1_pos_x_write1, v1_ptr_base + 0u, frame.xmm0_bits());
                        frame.add_v1_y();
                        memory.store32(v1_pos_y_write1, v1_ptr_base + 4u, frame.xmm1_bits());
                        memory.store32(v1_pos_z_write1, v1_ptr_base + 8u, frame.xmm5_bits());

                        const std::uint16_t v0_p2 = memory.load16(link_v0_pin_for_v1_read, link + offsetof(ClothLink, vert0));
                        const std::uint32_t v0_pw_addr2 = frame.prep_pin_addr_eax(v0_p2, inst + offsetof(ClothInstance, pinned_bitset));
                        const std::uint32_t v0_pw2 = memory.load32(v0_pin_word_for_v1_read, v0_pw_addr2);
                        if (frame.test_pinned_edx(v0_pw2)) {
                            frame.add_v1_second();
                            memory.store32(v1_pos_x_write2, v1_ptr_base + 0u, frame.xmm0_bits());
                            memory.store32(v1_pos_y_write2, v1_ptr_base + 4u, frame.xmm1_bits());
                            memory.store32(v1_pos_z_write2, v1_ptr_base + 8u, frame.xmm5_bits());
                        }
                    }

                    const std::uint32_t sc_b = memory.load32(local_scale_x87_read, frame.esp_off(0x14u));
                    const std::uint32_t lim_b = memory.load32(reset_limit_read, reset_limit_global);
                    if (frame.x87_abs_scale_gt_limit(sc_b, lim_b)) {
                        any_reset = true;
                        const std::uint32_t ch_r = memory.load32(arg_cloth_handle_reset_read, frame.esp_off(0x30u));
                        frame.call_reset(ch_r);
                        const std::uint32_t out_cur = memory.load32(local_outer_dec_read, frame.esp_off(0x10u));
                        const std::uint32_t out_dec = frame.dec32(out_cur);
                        memory.store32(local_outer_dec_write, frame.esp_off(0x10u), out_dec);
                    }

                    const std::uint32_t lidx = memory.load32(local_link_idx_reload_read, frame.esp_off(0x20u));
                    const std::uint32_t loff_r = memory.load32(local_link_off_reload_read, frame.esp_off(0x18u));
                    const std::uint32_t cdef_r = memory.load32(local_cdef_reload_read, frame.esp_off(0x28u));
                    const std::uint32_t llim = memory.load32(link_count_loop_read, cdef_r + offsetof(ClothDefinition, link_count));
                    const auto [next_li, next_lo, more_l] = frame.advance_link_loop(lidx, loff_r, llim, link_stride);
                    memory.store32(local_link_idx_write, frame.esp_off(0x20u), next_li);
                    memory.store32(local_link_off_write, frame.esp_off(0x18u), next_lo);
                    if (!more_l) break;
                } while (true);
                (void)memory.load32(local_iters_reload_read, frame.esp_off(0x1cu));
                (void)memory.load32(arg_cloth_handle_sync_read, frame.esp_off(0x30u));
            }

            frame.call_sync_iter();
            const std::uint32_t out_i = memory.load32(local_outer_reload_read, frame.esp_off(0x10u));
            const auto [next_out, more_o] = frame.advance_outer_loop(out_i);
            memory.store32(local_outer_write, frame.esp_off(0x10u), next_out);
            if (!more_o) break;
        } while (true);
    }

    frame.finish(frame_bytes, ret_pop_bytes);
    if (!any_links) return Outcome::empty_links;
    return any_reset ? Outcome::relaxed_with_reset : Outcome::relaxed_no_reset;
}

} // namespace cloth_relax_constraints
} // namespace halo2::native_cloth_relax_constraints

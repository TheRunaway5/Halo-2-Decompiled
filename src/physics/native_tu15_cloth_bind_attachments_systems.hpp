#pragma once
// Native TU1.5 cloth attachment marker sorter and binder (119880).
// Pure logic: queries up to 6 object markers (0xBAD60), selection-sorts their
// 0x70-byte transforms along X or Z according to cloth_def->flags bit 1, maps
// each sorted marker to a cloth grid vertex index (using 0x32B0C6 + 0x32CC0C
// for interior attachments), and returns whether any attachments were bound.
#include <cstddef>
#include <cstdint>

namespace halo2::native_cloth_bind_attachments {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t cloth_table_global = 0x4ecc08u;

inline constexpr std::uint32_t get_markers_target = 0xbad60u;
inline constexpr std::uint32_t double_round_target = 0x32b0c6u;
inline constexpr std::uint32_t ftol2_target = 0x32cc0cu;

inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t cloth_stride = 0x1258u;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t max_markers = 6u;
inline constexpr std::uint32_t marker_transform_bytes = 0x70u;
inline constexpr std::uint32_t marker_transform_dwords = 0x1cu;
inline constexpr std::uint8_t sort_axis_x_flag = 0x2u;
inline constexpr std::uint32_t frame_bytes = 0x344u;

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
    std::uint8_t flags;
    std::uint8_t pad[3];
    std::uint32_t marker_name;
    std::uint8_t reserved[0x8];
    std::int16_t grid_width;
    std::int16_t grid_height;
};
static_assert(offsetof(ClothDefinition, flags) == 0x0u);
static_assert(offsetof(ClothDefinition, marker_name) == 0x4u);
static_assert(offsetof(ClothDefinition, grid_width) == 0x10u);
static_assert(offsetof(ClothDefinition, grid_height) == 0x12u);

struct ClothAttachment {
    std::int16_t vertex_index;
    std::int16_t marker_index;
    std::int16_t pad;
};
static_assert(sizeof(ClothAttachment) == 0x6u);

struct ClothInstance {
    std::uint32_t header_word;
    std::uint32_t tag_datum;
    std::uint32_t object_handle;
    std::uint8_t reserved[0x1224];
    ClothAttachment attachments[6];
    std::int16_t attachment_count;
};
static_assert(offsetof(ClothInstance, tag_datum) == 0x4u);
static_assert(offsetof(ClothInstance, object_handle) == 0x8u);
static_assert(offsetof(ClothInstance, attachments) == 0x1230u);
static_assert(offsetof(ClothInstance, attachment_count) == 0x1254u);

namespace cloth_bind_attachments {

enum class Access : unsigned {
    tag_instances_read,
    cloth_table_read,
    cloth_data_read,
    cloth_tag_read,
    cloth_def_read,
    cloth_obj_read,
    idx4_zero_write, idx5_zero_write,
    marker_name_read,
    local_inst_write, local_cdef_write,
    idx0_write, idx1_write, idx2_write, idx3_write,
    attach_count_write,
    def_flags_read,
    sort_i_next_write, sort_idx_ptr_write, sort_key_i_ptr_write,
    sort_outer_count_read,
    sort_key_i_ptr_j_read, sort_key_j_ptr_write,
    sort_key_i_ptr_cmp_read, sort_key_i_val_read,
    sort_key_j_ptr_cmp_read, sort_key_j_val_read,
    swap_idx_i_ptr_read, swap_idx_i_val_read, swap_idx_j_val_read,
    swap_idx_i_write, swap_i_next_reload_read, swap_idx_j_write,
    swap_inst_reload_read,
    sort_key_j_ptr_inc_read, sort_key_j_ptr_inc_write,
    sort_inner_count_read,
    sort_cdef_reload_read,
    sort_key_i_ptr_inc_read, sort_key_i_ptr_inc_write,
    sort_idx_ptr_reload_read, sort_idx_ptr_inc_write,
    sort_outer_count2_read, sort_i_next_write2,
    bind_count_read,
    grid_height_read,
    local_step_write, local_k_init_write,
    local_attach_ptr_write,
    bind_count_last_read,
    grid_height_last_read, grid_width_last_read,
    local_k_fild_read, local_step_fmul_read,
    grid_width_mid_read, local_grid_w_write,
    local_grid_w_fimul_read, local_attach_ptr_reload_read,
    sorted_marker_idx_read,
    attach_marker_write, attach_vertex_write,
    bind_count_loop_read, local_k_write,
    final_count_read,
};

enum class Outcome : unsigned {
    no_attachments,
    single_attachment,
    two_attachments_sorted,
    three_plus_attachments_interior,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.prologue(frame_bytes);
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    frame.push_ebx_esi_save_handle();
    const std::uint32_t ctbl = memory.load32(cloth_table_read, cloth_table_global);
    const std::uint32_t cdata = memory.load32(cloth_data_read, ctbl + offsetof(ClothTable, data_ptr));
    const std::uint32_t inst = frame.compute_inst_ptr(cdata, handle_index_mask, cloth_stride);
    const std::uint32_t ctag = memory.load32(cloth_tag_read, inst + offsetof(ClothInstance, tag_datum));
    const std::uint32_t toff = frame.push_edi_and_tag_off(ctag, handle_index_mask, tag_entry_shift);
    const std::uint32_t cdef = memory.load32(cloth_def_read, tags + toff + offsetof(TagInstance, definition_ptr));
    const std::uint32_t obj_h = memory.load32(cloth_obj_read, inst + offsetof(ClothInstance, object_handle));
    frame.zero_eax();
    memory.store32(idx4_zero_write, frame.esp_off(0x38u), 0u);
    memory.store32(idx5_zero_write, frame.esp_off(0x3cu), 0u);
    const std::uint32_t mname = memory.load32(marker_name_read, cdef + offsetof(ClothDefinition, marker_name));
    frame.push_marker_args(max_markers, mname, obj_h);
    memory.store32(local_inst_write, frame.esp_off(0x28u), inst);
    memory.store32(local_cdef_write, frame.esp_off(0x30u), cdef);
    memory.store32(idx0_write, frame.esp_off(0x34u), 0u);
    memory.store32(idx1_write, frame.esp_off(0x38u), 1u);
    memory.store32(idx2_write, frame.esp_off(0x3cu), 2u);
    memory.store32(idx3_write, frame.esp_off(0x40u), 3u);

    const std::uint16_t raw_cnt = frame.call_get_markers(get_markers_target);
    memory.store16(attach_count_write, inst + offsetof(ClothInstance, attachment_count), raw_cnt);
    const std::uint8_t dflags = memory.load8(def_flags_read, cdef + offsetof(ClothDefinition, flags));
    const bool has_sort = frame.select_sort_axis_and_test_count(dflags, sort_axis_x_flag, raw_cnt);

    if (has_sort) {
        frame.init_sort_outer();
        memory.store32(sort_i_next_write, frame.esp_off(0x14u), 1u);
        memory.store32(sort_idx_ptr_write, frame.esp_off(0x10u), frame.eax_val());
        frame.set_ebx_markers();
        memory.store32(sort_key_i_ptr_write, frame.esp_off(0x18u), frame.edx_val());

        do {
            const std::uint16_t cnt_o = memory.load16(sort_outer_count_read, inst + offsetof(ClothInstance, attachment_count));
            if (frame.has_inner_sort(cnt_o)) {
                const std::uint32_t ki_p = memory.load32(sort_key_i_ptr_j_read, frame.esp_off(0x18u));
                const std::uint32_t kj_init = frame.init_inner_sort(ki_p, marker_transform_bytes);
                memory.store32(sort_key_j_ptr_write, frame.esp_off(0x20u), kj_init);
                do {
                    const std::uint32_t pki = memory.load32(sort_key_i_ptr_cmp_read, frame.esp_off(0x18u));
                    const std::uint32_t vi = memory.load32(sort_key_i_val_read, pki);
                    const std::uint32_t pkj = memory.load32(sort_key_j_ptr_cmp_read, frame.esp_off(0x20u));
                    const std::uint32_t vj = memory.load32(sort_key_j_val_read, pkj);
                    if (frame.is_gt_float(vi, vj)) {
                        frame.swap_marker_transforms(marker_transform_dwords);
                        const std::uint32_t idx_i_ptr = memory.load32(swap_idx_i_ptr_read, frame.esp_off(0x10u));
                        const std::uint32_t idx_i = memory.load32(swap_idx_i_val_read, idx_i_ptr);
                        const std::uint32_t idx_j = memory.load32(swap_idx_j_val_read, frame.esp_off(0x28u) + frame.edx_val() * 4u);
                        memory.store32(swap_idx_i_write, idx_i_ptr, idx_j);
                        (void)memory.load32(swap_i_next_reload_read, frame.esp_off(0x14u));
                        memory.store32(swap_idx_j_write, frame.esp_off(0x28u) + frame.edx_val() * 4u, idx_i);
                        (void)memory.load32(swap_inst_reload_read, frame.esp_off(0x1cu));
                    }
                    const std::uint32_t kj_cur = memory.load32(sort_key_j_ptr_inc_read, frame.esp_off(0x20u));
                    const std::uint32_t kj_next = frame.plus32(kj_cur, marker_transform_bytes);
                    memory.store32(sort_key_j_ptr_inc_write, frame.esp_off(0x20u), kj_next);
                    const std::uint16_t cnt_i = memory.load16(sort_inner_count_read, inst + offsetof(ClothInstance, attachment_count));
                    if (!frame.advance_inner_sort(cnt_i, marker_transform_bytes)) break;
                } while (true);
                (void)memory.load32(sort_cdef_reload_read, frame.esp_off(0x24u));
            }
            const std::uint32_t ki_cur = memory.load32(sort_key_i_ptr_inc_read, frame.esp_off(0x18u));
            const std::uint32_t ki_next = frame.plus32(ki_cur, marker_transform_bytes);
            memory.store32(sort_key_i_ptr_inc_write, frame.esp_off(0x18u), ki_next);
            const std::uint32_t ip_cur = memory.load32(sort_idx_ptr_reload_read, frame.esp_off(0x10u));
            const std::uint32_t ip_next = frame.advance_outer_idx_ptr(ip_cur);
            memory.store32(sort_idx_ptr_inc_write, frame.esp_off(0x10u), ip_next);
            const std::uint16_t cnt_o2 = memory.load16(sort_outer_count2_read, inst + offsetof(ClothInstance, attachment_count));
            const auto [i_next, more_o] = frame.advance_outer_sort(cnt_o2, marker_transform_bytes);
            memory.store32(sort_i_next_write2, frame.esp_off(0x14u), i_next);
            if (!more_o) break;
        } while (true);
    }

    const std::uint16_t bcnt = memory.load16(bind_count_read, inst + offsetof(ClothInstance, attachment_count));
    bool used_interior = false;
    if (frame.test_bind_count_gt_zero(bcnt)) {
        const std::uint16_t gh = memory.load16(grid_height_read, cdef + offsetof(ClothDefinition, grid_height));
        const bool enter_bind = frame.compute_grid_step(gh, bcnt);
        memory.store32(local_step_write, frame.esp_off(0x24u), frame.xmm0_bits());
        memory.store32(local_k_init_write, frame.esp_off(0x14u), 0u);
        if (enter_bind) {
            do {
                const std::uint32_t att_ptr = frame.compute_attach_ptr(inst + offsetof(ClothInstance, attachments));
                memory.store32(local_attach_ptr_write, frame.esp_off(0x10u), att_ptr);
                std::uint32_t vert_idx = 0u;
                if (frame.is_k_zero()) {
                    vert_idx = frame.zero_eax_val();
                } else {
                    const std::uint16_t cnt_l = memory.load16(bind_count_last_read, inst + offsetof(ClothInstance, attachment_count));
                    if (frame.is_k_last(cnt_l)) {
                        const std::uint16_t gh_l = memory.load16(grid_height_last_read, cdef + offsetof(ClothDefinition, grid_height));
                        const std::uint16_t gw_l = memory.load16(grid_width_last_read, cdef + offsetof(ClothDefinition, grid_width));
                        vert_idx = frame.compute_last_vert(gh_l, gw_l);
                    } else {
                        used_interior = true;
                        const std::uint32_t k_val = memory.load32(local_k_fild_read, frame.esp_off(0x14u));
                        frame.fild_and_alloc_double(k_val);
                        const std::uint32_t step_b = memory.load32(local_step_fmul_read, frame.esp_off(0x2cu));
                        frame.fmul_spill_and_call_round(step_b, double_round_target);
                        const std::uint16_t gw_m = memory.load16(grid_width_mid_read, cdef + offsetof(ClothDefinition, grid_width));
                        const std::uint32_t gw_s = frame.sext16_eax(gw_m);
                        memory.store32(local_grid_w_write, frame.esp_off(0x24u), gw_s);
                        frame.pop_double_arg();
                        const std::uint32_t gw_r = memory.load32(local_grid_w_fimul_read, frame.esp_off(0x1cu));
                        vert_idx = frame.fimul_and_ftol2(gw_r, ftol2_target);
                        (void)memory.load32(local_attach_ptr_reload_read, frame.esp_off(0x10u));
                    }
                }
                const std::uint16_t midx = memory.load16(sorted_marker_idx_read, frame.esp_off(0x28u) + frame.ebx_val() * 4u);
                memory.store16(attach_marker_write, att_ptr + 2u, midx);
                memory.store16(attach_vertex_write, att_ptr + 0u, std::uint16_t(vert_idx & 0xffffu));
                const std::uint16_t cnt_n = memory.load16(bind_count_loop_read, inst + offsetof(ClothInstance, attachment_count));
                const auto [next_k, more_b] = frame.advance_bind_loop(cnt_n);
                memory.store32(local_k_write, frame.esp_off(0x14u), next_k);
                if (!more_b) break;
            } while (true);
        }
    }

    frame.zero_eax();
    const std::uint16_t final_cnt = memory.load16(final_count_read, inst + offsetof(ClothInstance, attachment_count));
    frame.finish(final_cnt);
    if (static_cast<std::int16_t>(final_cnt) <= 0) return Outcome::no_attachments;
    if (used_interior) return Outcome::three_plus_attachments_interior;
    if (final_cnt == 1u) return Outcome::single_attachment;
    return Outcome::two_attachments_sorted;
}

} // namespace cloth_bind_attachments
} // namespace halo2::native_cloth_bind_attachments

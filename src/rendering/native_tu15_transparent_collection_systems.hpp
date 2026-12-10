#pragma once
// Native TU1.5 transparent geometry collector, entered at 44C80
// (source_transparent_collection_tu15_generated.cpp): iterates visible
// transparent geometry slots (0..[0x4CD39C] for pass 0 or [0x4CD39C]..[0x4CD398]
// for pass != 0) in the table at 0x4C6958 (stride 0x20), filters by layer mask,
// render layer, active bit 0, and byte +0x1A, resolves mesh parts from render
// model tags ([0x4F0414]), BSP clusters ([0x4ECC18]+0xA0), or instanced BSP
// geometry ([0x4ECC18]+0x144/+0x13C), applies fallback shader args when
// material[+0x76] == 0xFF, tests each part via 45CD0, and submits accepted
// parts via 41030.
//
//   transparent_collection::collect   44C80(8 stack args, RET 32) -> void
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_transparent_collection {
using native_object_update::at;
using native_object_update::widen16;

inline constexpr std::uint32_t transparent_entry_table_addr = 0x4c6958u;
inline constexpr std::uint32_t transparent_total_count_addr = 0x4cd398u;
inline constexpr std::uint32_t transparent_split_count_addr = 0x4cd39cu;
inline constexpr std::uint32_t transparent_sub_flags_table_addr = 0x4cd3a4u;
inline constexpr std::uint32_t transparent_sort_idx_table_addr = 0x4cd6f6u;
inline constexpr std::uint32_t transparent_sort_key_table_addr = 0x4cda48u;
inline constexpr std::uint32_t structure_bsp_global = 0x4ecc18u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t tag_instance_def_offset = 0x8u;

inline constexpr std::uint32_t part_filter_target = 0x45cd0u;
inline constexpr std::uint32_t part_submit_target = 0x41030u;

inline constexpr std::uint32_t stack_frame_bytes = 0x40u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t layer_mask_bits = 0x1fffffu;
inline constexpr std::uint32_t render_layer_mask = 0x1fu;
inline constexpr std::uint32_t shader_index_mask = 0xfu;
inline constexpr std::uint32_t section_index_mask = 0x1ffu;
inline constexpr std::uint32_t instance_index_mask = 0x7ffu;
inline constexpr std::uint32_t model_section_stride = 0x5cu;
inline constexpr std::uint32_t bsp_cluster_stride = 0xb0u;
inline constexpr std::uint32_t bsp_instance_stride = 0x58u;
inline constexpr std::uint32_t bsp_instance_def_stride = 0xc8u;
inline constexpr std::uint32_t special_render_layer = 0x1fu;

struct TransparentEntryLayout {
    std::uint32_t flags_dword;
    std::uint32_t model_tag_datum;
    std::uint32_t pad0;
    std::uint32_t packed_meta;
    std::uint32_t material_ptr;
    std::uint8_t pad1[0x6u];
    std::uint8_t visible_flag_byte;
    std::uint8_t pad2[0x5u];
};
static_assert(sizeof(TransparentEntryLayout) == 0x20u);
static_assert(offsetof(TransparentEntryLayout, flags_dword) == 0x0u);
static_assert(offsetof(TransparentEntryLayout, model_tag_datum) == 0x4u);
static_assert(offsetof(TransparentEntryLayout, packed_meta) == 0xcu);
static_assert(offsetof(TransparentEntryLayout, material_ptr) == 0x10u);
static_assert(offsetof(TransparentEntryLayout, visible_flag_byte) == 0x1au);

struct RenderModelLayout {
    std::uint8_t pad0[0x28u];
    std::uint32_t sections_ptr;
};
static_assert(offsetof(RenderModelLayout, sections_ptr) == 0x28u);

struct StructureBspLayout {
    std::uint8_t pad0[0xa0u];
    std::uint32_t clusters_ptr;
    std::uint8_t pad1[0x98u];
    std::uint32_t instanced_defs_ptr;
    std::uint32_t pad2;
    std::uint32_t instanced_instances_ptr;
};
static_assert(offsetof(StructureBspLayout, clusters_ptr) == 0xa0u);
static_assert(offsetof(StructureBspLayout, instanced_defs_ptr) == 0x13cu);
static_assert(offsetof(StructureBspLayout, instanced_instances_ptr) == 0x144u);

namespace transparent_collection {
enum class Access {
    arg0_pass_selector,
    split_count_load,
    total_count_cmov_load,
    save_limit_count,
    arg1_layer_mask,
    entry_flags_load,
    entry_packed_meta_layer,
    arg2_target_layer,
    entry_visible_byte,
    sub_flags_byte,
    save_shader_idx,
    sort_idx_byte,
    save_sub_flags_byte,
    save_sort_key_default,
    sort_key_table_load,
    save_sort_key_value,
    entry_model_datum,
    tag_instances_ptr,
    render_model_def_ptr,
    entry_packed_meta_model,
    model_sections_ptr,
    model_parts_ptr,
    save_parts_model,
    entry_packed_meta_cluster,
    bsp_ptr_cluster,
    bsp_clusters_ptr,
    cluster_parts_ptr,
    entry_packed_meta_inst,
    bsp_ptr_inst,
    bsp_instances_ptr,
    bsp_instance_def_idx,
    bsp_inst_defs_ptr,
    inst_parts_ptr,
    save_parts_bsp,
    reload_parts_ptr,
    entry_material_ptr,
    material_override_byte,
    arg5_fallback_a,
    arg6_fallback_b,
    overwrite_arg3,
    overwrite_arg4,
    parts_count_init,
    load_sub_flags_dword,
    load_shader_idx_inner,
    arg7_force_sort_byte,
    entry_flags_ah_check,
    load_sort_key_inner,
    load_arg4_for_submit,
    load_arg3_for_submit,
    cmp_arg2_special_layer,
    load_arg0_for_submit,
    reload_parts_inner,
    parts_count_inner,
    reload_limit_outer,
};

template<class Memory, class Frame>
void collect(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    const std::uint32_t pass_sel = memory.load32(arg0_pass_selector, frame.arg0_init_addr());
    const std::uint32_t split_cnt = memory.load32(split_count_load, transparent_split_count_addr);
    const bool nonzero_pass = frame.test_pass_selector_first(pass_sel, split_cnt);
    const std::uint32_t total_cnt = memory.load32(total_count_cmov_load, transparent_total_count_addr);
    const std::uint32_t limit = frame.select_limit(pass_sel, split_cnt, total_cnt, nonzero_pass);
    frame.push_edi();
    memory.store32(save_limit_count, frame.limit_init_slot(), limit);

    std::uint32_t idx;
    if (!nonzero_pass) {
        frame.mark_pass_zero();
        idx = frame.start_index_zero();
    } else {
        frame.mark_pass_nonzero();
        idx = frame.start_index_split(split_cnt);
    }

    if (!frame.cmp_idx_lt_limit(idx, limit)) {
        frame.mark_empty_range();
        frame.epilogue_no_loop();
        return;
    }

    frame.push_ebx_ebp_esi();
    for (;;) {
        const std::uint32_t layer_mask = memory.load32(arg1_layer_mask, frame.arg1_loop_addr());
        const std::uint32_t signed_idx = frame.sign_extend_idx(idx);
        const std::uint32_t entry_off = frame.entry_byte_offset(signed_idx);
        const std::uint32_t entry_flags = memory.load32(entry_flags_load, transparent_entry_table_addr + entry_off);
        const std::uint32_t entry_ptr = frame.set_entry_ptr(transparent_entry_table_addr + entry_off);

        bool skip = false;
        if (!frame.test_layer_mask(entry_flags, layer_mask)) {
            frame.mark_skip_layer_mask();
            skip = true;
        }
        std::uint32_t packed_meta = 0u;
        if (!skip) {
            packed_meta = memory.load32(entry_packed_meta_layer, at(entry_ptr, offsetof(TransparentEntryLayout, packed_meta)));
            const std::uint32_t target_layer = memory.load32(arg2_target_layer, frame.arg2_loop_addr());
            if (!frame.match_render_layer(packed_meta, target_layer)) {
                frame.mark_skip_render_layer();
                skip = true;
            }
        }
        if (!skip && !frame.test_entry_active_bit(entry_flags)) {
            frame.mark_skip_bit0_clear();
            skip = true;
        }
        if (!skip) {
            const std::uint32_t vis = memory.load8(entry_visible_byte, at(entry_ptr, offsetof(TransparentEntryLayout, visible_flag_byte)));
            if (!frame.test_visible_byte(vis)) {
                frame.mark_skip_zero_byte_1a();
                skip = true;
            }
        }

        if (!skip) {
            const std::uint32_t sub_f = memory.load8(sub_flags_byte, transparent_sub_flags_table_addr + idx);
            const std::uint32_t shader_idx = frame.extract_shader_idx(packed_meta);
            memory.store32(save_shader_idx, frame.shader_idx_slot(), shader_idx);
            const std::uint32_t sort_idx = memory.load8(sort_idx_byte, transparent_sort_idx_table_addr + signed_idx);
            const bool sort_is_ff = frame.cmp_sort_idx_ff(sort_idx);
            memory.store8(save_sub_flags_byte, frame.sub_flags_slot(), sub_f);
            memory.store32(save_sort_key_default, frame.sort_key_slot(), invalid_datum);
            if (!sort_is_ff) {
                frame.mark_sort_key_table();
                const std::uint32_t table_off = frame.sort_key_offset(sort_idx);
                const std::uint32_t sort_key = memory.load32(sort_key_table_load, transparent_sort_key_table_addr + table_off);
                memory.store32(save_sort_key_value, frame.sort_key_slot(), sort_key);
            } else {
                frame.mark_sort_key_invalid();
            }

            const std::uint32_t model_datum = memory.load32(entry_model_datum, at(entry_ptr, offsetof(TransparentEntryLayout, model_tag_datum)));
            if (!frame.is_invalid_datum(model_datum)) {
                frame.mark_source_render_model();
                const std::uint32_t instances = memory.load32(tag_instances_ptr, tag_instances_global);
                const std::uint32_t tag_off = frame.model_tag_offset(model_datum);
                const std::uint32_t model_def = memory.load32(render_model_def_ptr, tag_off + instances + tag_instance_def_offset);
                const std::uint32_t meta2 = memory.load32(entry_packed_meta_model, at(entry_ptr, offsetof(TransparentEntryLayout, packed_meta)));
                const std::uint32_t sections = memory.load32(model_sections_ptr, at(model_def, offsetof(RenderModelLayout, sections_ptr)));
                const std::uint32_t sec_off = frame.model_section_offset(meta2);
                const std::uint32_t parts = memory.load32(model_parts_ptr, sections + sec_off + 0x34u);
                memory.store32(save_parts_model, frame.parts_slot(), parts);
            } else {
                std::uint32_t parts;
                if (!frame.test_instanced_bit(entry_flags)) {
                    frame.mark_source_bsp_cluster();
                    const std::uint32_t meta2 = memory.load32(entry_packed_meta_cluster, at(entry_ptr, offsetof(TransparentEntryLayout, packed_meta)));
                    const std::uint32_t bsp = memory.load32(bsp_ptr_cluster, structure_bsp_global);
                    const std::uint32_t clusters = memory.load32(bsp_clusters_ptr, at(bsp, offsetof(StructureBspLayout, clusters_ptr)));
                    const std::uint32_t cl_off = frame.bsp_cluster_offset(meta2);
                    parts = memory.load32(cluster_parts_ptr, cl_off + clusters + 0x50u);
                } else {
                    frame.mark_source_bsp_instanced();
                    const std::uint32_t meta2 = memory.load32(entry_packed_meta_inst, at(entry_ptr, offsetof(TransparentEntryLayout, packed_meta)));
                    const std::uint32_t bsp = memory.load32(bsp_ptr_inst, structure_bsp_global);
                    const std::uint32_t insts = memory.load32(bsp_instances_ptr, at(bsp, offsetof(StructureBspLayout, instanced_instances_ptr)));
                    const std::uint32_t inst_off = frame.bsp_instance_offset(meta2);
                    const std::uint32_t def_idx = widen16(memory.load16(bsp_instance_def_idx, inst_off + insts + 0x34u));
                    const std::uint32_t defs = memory.load32(bsp_inst_defs_ptr, at(bsp, offsetof(StructureBspLayout, instanced_defs_ptr)));
                    const std::uint32_t def_off = frame.bsp_instance_def_offset(def_idx);
                    parts = memory.load32(inst_parts_ptr, def_off + defs + 0x50u);
                }
                memory.store32(save_parts_bsp, frame.parts_slot(), parts);
            }

            const std::uint32_t parts_ptr = memory.load32(reload_parts_ptr, frame.parts_slot());
            if (!frame.test_non_null(parts_ptr)) {
                frame.mark_skip_null_parts();
            } else {
                const std::uint32_t mat = memory.load32(entry_material_ptr, at(entry_ptr, offsetof(TransparentEntryLayout, material_ptr)));
                const std::uint32_t mat_b = memory.load8(material_override_byte, at(mat, 0x76u));
                if (frame.cmp_byte_ff(mat_b)) {
                    frame.mark_material_override_ff();
                    const std::uint32_t fb_a = memory.load32(arg5_fallback_a, frame.arg5_loop_addr());
                    const std::uint32_t fb_b = memory.load32(arg6_fallback_b, frame.arg6_loop_addr());
                    memory.store32(overwrite_arg3, frame.arg3_loop_addr(), fb_a);
                    memory.store32(overwrite_arg4, frame.arg4_loop_addr(), fb_b);
                } else {
                    frame.mark_material_keep_args();
                }

                const std::uint32_t pcnt = memory.load32(parts_count_init, parts_ptr);
                std::uint32_t pidx = frame.init_part_index();
                if (!frame.test_positive(pcnt)) {
                    frame.mark_skip_nonpositive_parts();
                } else {
                    const std::uint32_t sub_dword = memory.load32(load_sub_flags_dword, frame.sub_flags_slot());
                    for (;;) {
                        const std::uint32_t sidx = memory.load32(load_shader_idx_inner, frame.shader_idx_slot());
                        if (frame.call_part_filter(sidx, pidx, idx)) {
                            const std::uint32_t force_sort = memory.load8(arg7_force_sort_byte, frame.arg7_loop_addr());
                            std::uint32_t submit_sort;
                            if (frame.test_force_sort(force_sort)) {
                                frame.mark_part_submit_arg7_nonzero();
                                submit_sort = memory.load32(load_sort_key_inner, frame.sort_key_slot());
                            } else {
                                const std::uint32_t fdw = memory.load32(entry_flags_ah_check, entry_ptr);
                                if (frame.test_entry_ah_sign(fdw)) {
                                    frame.mark_part_submit_ah_sign();
                                    submit_sort = memory.load32(load_sort_key_inner, frame.sort_key_slot());
                                } else {
                                    frame.mark_part_submit_force_none();
                                    submit_sort = frame.force_sort_invalid();
                                }
                            }
                            const std::uint32_t arg4 = memory.load32(load_arg4_for_submit, frame.arg4_loop_addr());
                            const std::uint32_t arg3 = memory.load32(load_arg3_for_submit, frame.arg3_loop_addr());
                            frame.push_submit_arg4(arg4);
                            const std::uint32_t arg2 = memory.load32(cmp_arg2_special_layer, frame.arg2_after_1push_addr());
                            frame.prepare_submit_middle(arg2, arg3, submit_sort);
                            const std::uint32_t arg0_val = memory.load32(load_arg0_for_submit, frame.arg0_after_4push_addr());
                            frame.call_part_submit(arg0_val, sub_dword, pidx, idx);
                        } else {
                            frame.mark_part_filter_reject();
                        }
                        const std::uint32_t p2 = memory.load32(reload_parts_inner, frame.parts_slot());
                        const std::uint32_t pcnt2 = memory.load32(parts_count_inner, p2);
                        pidx = frame.inc_part_index(pidx);
                        if (!frame.cmp_part_lt_count(pidx, pcnt2)) {
                            break;
                        }
                        frame.mark_inner_loop_continue();
                    }
                }
            }
        }

        const std::uint32_t lim2 = memory.load32(reload_limit_outer, frame.limit_loop_slot());
        idx = frame.inc_outer_index(idx);
        if (!frame.cmp_idx_lt_limit(idx, lim2)) {
            break;
        }
        frame.mark_outer_loop_continue();
    }

    frame.epilogue_after_loop();
}
} // namespace transparent_collection
} // namespace halo2::native_transparent_collection

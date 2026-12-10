#pragma once
// Native TU1.5 sandbox/first-person object attachment update (16B4E8).
// Validates slot flags and unit/parent handles (CFB40, B87B0), evaluates the
// attachment weight (1E1620), iterates candidate marker pairs (1E5A50, 1D3F90,
// 11E060, 1E11B0), builds orientation matrices (144CB0, 145560), and publishes
// the interpolated attachment transform via 1E1390.
#include <cstdint>

namespace halo2::native_sandbox_object_attachment {

inline constexpr std::uint32_t slot_table_global = 0x4f6498u;
inline constexpr std::uint32_t objects_global = 0x4ecbd0u;
inline constexpr std::uint32_t scenario_global = 0x4ecc1cu;
inline constexpr std::uint32_t tags_global = 0x4f0414u;
inline constexpr std::uint32_t weight_epsilon_addr = 0x46a0ecu;
inline constexpr std::uint32_t slot_stride = 0x20ccu;
inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr std::uint32_t handle_mask = 0xffffu;

namespace slot_field {
inline constexpr std::uint32_t unit_handle = 0x04u;
inline constexpr std::uint32_t variant_index = 0x08u;
inline constexpr std::uint32_t active_flags = 0x0cu;
inline constexpr std::uint32_t parent_handle = 0x10u;
inline constexpr std::uint32_t marker_source = 0x14u;
inline constexpr std::uint32_t suppress_flags = 0x101cu;
} // namespace slot_field

enum class Access {
    slot_table_ptr,
    slot_unit_handle,
    save_slot_ptr,
    slot_active_flags,
    slot_suppress_flags,
    slot_parent_handle,
    objects_table_1,
    objects_data_1,
    unit_entry_1,
    unit_sub_offset,
    save_marker_source,
    sub_flag_81,
    store_weight,
    load_weight_x87,
    load_weight_eps,
    iter_check_neg1,
    iter_check_zero,
    slot_variant_index,
    scenario_table,
    scenario_variant_count,
    scenario_variants_ptr,
    tags_table,
    variant_tag_a,
    objects_table_2,
    objects_data_2,
    save_tag_a,
    slot_parent_handle_2,
    parent_entry,
    parent_tag_handle,
    parent_tag_def,
    lookup_tag_b,
    check_tag_a_none,
    reload_tag_a_1,
    reload_tag_a_2,
    load_iter_marker_a,
    tag_a_def,
    save_tag_a_def,
    load_iter_marker_b,
    save_marker_a_idx,
    reload_marker_a_idx,
    reload_tag_a_def_1,
    tag_a_markers_ptr,
    marker_a_count,
    tag_b_def,
    tag_b_markers_ptr,
    marker_b_count,
    marker_a_ptr,
    marker_b_ptr,
    arg_parent_nodes,
    marker_b_node_index,
    reload_tag_a_def_2,
    tag_a_field_48,
    load_weight_for_push,
    arg_out_nodes,
    marker_a_node_index,
    store_pushed_weight,
    reload_tag_a_3,
    reload_slot_ptr,
    reload_marker_source,
    count,
};

struct Kept {
    std::uint32_t slot_ptr{};
    std::uint32_t unit_or_sub{};
    std::uint32_t mask_or_marker{};
};

template<class Memory, class Frame>
void update_attachment(Memory &memory, Frame &frame, std::uint32_t slot_index) {
    using enum Access;
    frame.open_frame();
    const auto table_base = memory.load32(slot_table_ptr, slot_table_global);
    Kept kept{};
    kept.slot_ptr = frame.compute_slot_ptr(slot_index, table_base);
    kept.unit_or_sub = memory.load32(slot_unit_handle, kept.slot_ptr + slot_field::unit_handle);
    const bool no_unit = frame.equals_none(kept.unit_or_sub);
    memory.store32(save_slot_ptr, frame.ebp_slot(-0x08), kept.slot_ptr);
    if (no_unit) { frame.finish_early_no_edi(); return; }

    const auto active = memory.load8(slot_active_flags, kept.slot_ptr + slot_field::active_flags);
    if (!frame.bit0_set(active, false)) { frame.finish_early_no_edi(); return; }

    const auto suppressed = memory.load8(slot_suppress_flags, kept.slot_ptr + slot_field::suppress_flags);
    if (frame.bit0_set(suppressed, true)) { frame.finish_early_no_edi(); return; }

    const auto parent = memory.load32(slot_parent_handle, kept.slot_ptr + slot_field::parent_handle);
    if (frame.parent_is_none(parent)) { frame.finish_early_no_edi(); return; }

    if (frame.check_cfb40_blocked(kept)) { frame.finish_early_no_edi(); return; }

    const auto objs1 = memory.load32(objects_table_1, objects_global);
    const auto obj_data1 = memory.load32(objects_data_1, objs1 + 0x44u);
    frame.save_edi_and_init_mask(kept);
    const auto unit_off = frame.unit_header_offset(kept.unit_or_sub, kept.mask_or_marker);
    const auto unit1 = memory.load32(unit_entry_1, obj_data1 + unit_off * 4u + 8u);
    const auto sub_off = memory.load16(unit_sub_offset, unit1 + 0x33eu);
    kept.unit_or_sub = frame.compute_sub_ptr(unit1, sub_off);

    const auto src_addr = frame.marker_source_addr(kept.slot_ptr);
    memory.store32(save_marker_source, frame.ebp_slot(-0x0c), src_addr);
    if (!frame.check_b87b0_ok(kept)) { frame.finish_with_edi(); return; }

    const auto flag81 = memory.load8(sub_flag_81, kept.unit_or_sub + 0x81u);
    if (frame.sub_flag81_zero(flag81)) { frame.finish_with_edi(); return; }

    const auto weight_bits = frame.eval_weight_1e1620(kept);
    memory.store32(store_weight, frame.ebp_slot(-0x10), weight_bits);
    frame.push_abs_weight(memory.load32(load_weight_x87, frame.ebp_slot(-0x10)));
    const auto eps_bits = memory.load32(load_weight_eps, weight_epsilon_addr);
    if (frame.weight_below_epsilon(eps_bits)) { frame.finish_with_edi(); return; }

    frame.init_iterator_1e5a50(kept);

    for (;;) {
        const auto iter_src = memory.load32(reload_marker_source, frame.ebp_slot(-0x0c));
        if (!frame.next_iterator_1d3f90(iter_src, kept)) break;

        const auto iter_b_1 = memory.load32(iter_check_neg1, frame.ebp_slot(-0x28));
        if (frame.iter_is_neg1(iter_b_1)) continue;
        const auto iter_b_2 = memory.load32(iter_check_zero, frame.ebp_slot(-0x28));
        if (frame.iter_is_zero(iter_b_2)) continue;

        const auto vidx = memory.load32(slot_variant_index, kept.slot_ptr + slot_field::variant_index);
        if (frame.variant_index_negative(vidx)) continue;
        const auto scen = memory.load32(scenario_table, scenario_global);
        const auto vcount = memory.load32(scenario_variant_count, scen + 0x138u);
        if (frame.variant_index_oob(vidx, vcount)) continue;

        const auto variants = memory.load32(scenario_variants_ptr, scen + 0x13cu);
        const auto tags = memory.load32(tags_table, tags_global);
        const auto voff = frame.prepare_variant_lookup(vidx);
        const auto tag_a = memory.load32(variant_tag_a, variants + voff + 4u);
        const auto objs2 = memory.load32(objects_table_2, objects_global);
        const auto obj_data2 = memory.load32(objects_data_2, objs2 + 0x44u);
        memory.store32(save_tag_a, frame.ebp_slot(-0x04), tag_a);

        const auto p_handle = memory.load32(slot_parent_handle_2, kept.slot_ptr + slot_field::parent_handle);
        const auto p_off = frame.parent_header_offset(p_handle, kept.mask_or_marker);
        const auto p_obj = memory.load32(parent_entry, obj_data2 + p_off * 4u + 8u);
        const auto p_tag = memory.load32(parent_tag_handle, p_obj);
        const auto p_tag_off = frame.tag_table_offset(p_tag, kept.mask_or_marker);
        kept.slot_ptr = memory.load32(parent_tag_def, tags + p_tag_off + 8u);

        const auto lookup = frame.lookup_11e060(kept);
        if (frame.lookup_is_null(lookup)) {
            kept.slot_ptr = frame.set_esi_none();
        } else {
            kept.slot_ptr = memory.load32(lookup_tag_b, lookup + 4u);
        }

        const auto tag_a_chk = memory.load32(check_tag_a_none, frame.ebp_slot(-0x04));
        if (frame.tag_a_is_none(tag_a_chk) || frame.tag_b_is_none(kept.slot_ptr)) {
            kept.slot_ptr = memory.load32(reload_slot_ptr, frame.ebp_slot(-0x08));
            continue;
        }

        const auto tag_a_1 = memory.load32(reload_tag_a_1, frame.ebp_slot(-0x04));
        (void)memory.load32(reload_tag_a_2, frame.ebp_slot(-0x04));
        const auto tag_a_masked = frame.mask_tag_a(tag_a_1, kept.mask_or_marker);
        (void)memory.load32(load_iter_marker_a, frame.ebp_slot(-0x2c));
        const auto tag_a_off = frame.shift_tag_a(tag_a_masked);
        const auto tag_a_def_ptr = memory.load32(tag_a_def, tags + tag_a_off + 8u);
        memory.store32(save_tag_a_def, frame.ebp_slot(-0x14), tag_a_def_ptr);

        const auto m_a_idx = frame.find_marker_a_1e11b0(kept);
        (void)memory.load32(load_iter_marker_b, frame.ebp_slot(-0x28));
        frame.prepare_marker_b(kept.slot_ptr);
        memory.store32(save_marker_a_idx, frame.ebp_slot(-0x18), m_a_idx);

        const auto m_b_idx = frame.find_marker_b_1e11b0(kept);
        const auto m_a_re = memory.load32(reload_marker_a_idx, frame.ebp_slot(-0x18));
        if (frame.marker_a_is_none(m_a_re) || frame.marker_b_is_none(m_b_idx)) {
            frame.restore_mask_and_slot_ptr_head(kept);
            kept.slot_ptr = memory.load32(reload_slot_ptr, frame.ebp_slot(-0x08));
            continue;
        }

        const auto def_a_1 = memory.load32(reload_tag_a_def_1, frame.ebp_slot(-0x14));
        const auto markers_a = memory.load32(tag_a_markers_ptr, def_a_1 + 0x5cu);
        const auto entry_a = frame.marker_a_entry_and_tag_b_off(m_a_re, markers_a, kept.slot_ptr);
        const auto cnt_a = memory.load32(marker_a_count, entry_a + 4u);
        const auto def_b = memory.load32(tag_b_def, tags + frame.tag_b_offset() + 8u);
        const auto markers_b = memory.load32(tag_b_markers_ptr, def_b + 0x5cu);
        const auto entry_b = frame.marker_b_entry(m_b_idx, markers_b);

        if (!frame.count_a_positive(cnt_a)) {
            frame.restore_mask_and_slot_ptr_head(kept);
            kept.slot_ptr = memory.load32(reload_slot_ptr, frame.ebp_slot(-0x08));
            continue;
        }
        const auto cnt_b = memory.load32(marker_b_count, entry_b + 4u);
        if (!frame.count_b_positive(cnt_b)) {
            frame.restore_mask_and_slot_ptr_head(kept);
            kept.slot_ptr = memory.load32(reload_slot_ptr, frame.ebp_slot(-0x08));
            continue;
        }

        const auto ma = memory.load32(marker_a_ptr, entry_a + 8u);
        const auto mb = memory.load32(marker_b_ptr, entry_b + 8u);
        frame.build_matrix_a_144cb0(ma, kept);
        frame.build_matrix_b_144cb0(mb, kept);

        const auto parent_nodes = memory.load32(arg_parent_nodes, frame.ebp_slot(0x0c));
        frame.push_matrix_b();
        const auto mb_node = memory.load8(marker_b_node_index, mb + 2u);
        frame.compose_145560(parent_nodes, mb_node, kept);

        const auto def_a_2 = memory.load32(reload_tag_a_def_2, frame.ebp_slot(-0x14));
        const auto field48 = memory.load32(tag_a_field_48, def_a_2 + 0x48u);
        frame.push_field48(field48);
        frame.push_weight_x87(memory.load32(load_weight_for_push, frame.ebp_slot(-0x10)));
        const auto out_nodes = memory.load32(arg_out_nodes, frame.ebp_slot(0x08));
        (void)memory.load8(marker_a_node_index, ma + 2u);
        frame.prepare_1e1390_stack(out_nodes);
        const auto spilled_weight = frame.spill_weight_x87();
        memory.store32(store_pushed_weight, frame.esp_slot(0u), spilled_weight);
        frame.pop_weight_x87();
        frame.push_1e1390_tail();
        (void)memory.load32(reload_tag_a_3, frame.ebp_slot(-0x04));
        frame.publish_1e1390(kept);

        frame.restore_mask_and_slot_ptr_head(kept);
        kept.slot_ptr = memory.load32(reload_slot_ptr, frame.ebp_slot(-0x08));
    }

    frame.finish_with_edi();
}

} // namespace halo2::native_sandbox_object_attachment

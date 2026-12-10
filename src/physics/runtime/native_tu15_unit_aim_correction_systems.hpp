#pragma once
// Native TU1.5 unit aim-elevation correction (E18D0).
// Evaluates elevation angle from the aim vector's Z component (with x87 acos
// helper 32CCD8 for (-1, 0)), maps it through curve 17F8A0, queries aim axes
// (E05D0), and adds the weighted forward/lateral/vertical correction into the
// caller's output vector, bracketed by B1720 enter/exit calls.
#include <cstdint>

namespace halo2::native_unit_aim_correction {

inline constexpr std::uint32_t objects_global = 0x4ecbd0u;
inline constexpr std::uint32_t tags_global = 0x4f0414u;
inline constexpr std::uint32_t neg_one_constant = 0x46a0dcu;
inline constexpr std::uint32_t half_pi_constant = 0x41c4ccu;
inline constexpr std::uint32_t one_constant = 0x46a0d0u;
inline constexpr std::uint32_t zero_constant = 0x46a0e8u;
inline constexpr std::uint32_t handle_mask = 0xffffu;

namespace tag_field {
inline constexpr std::uint32_t angle_min = 0x224u;
inline constexpr std::uint32_t angle_max = 0x228u;
inline constexpr std::uint32_t scale_fwd = 0x22cu;
inline constexpr std::uint32_t scale_left = 0x230u;
inline constexpr std::uint32_t scale_up = 0x234u;
inline constexpr std::uint32_t min_forward = 0x238u;
} // namespace tag_field

namespace unit_field {
inline constexpr std::uint32_t tag_handle = 0x00u;
inline constexpr std::uint32_t node_offset_i16 = 0x116u;
inline constexpr std::uint32_t correction_enabled = 0x3c8u;
inline constexpr std::uint32_t aim_target_vec = 0x3ccu;
} // namespace unit_field

enum class Access {
    objects_table,
    objects_data,
    unit_entry,
    unit_tag_handle,
    arg_aim_vec,
    store_unit_ptr,
    tags_table,
    arg_context_enter,
    tag_def_entry,
    load_angle_max,
    load_angle_min_cmp,
    load_neg_one,
    load_aim_z_low_cmp,
    load_angle_min_span,
    store_angle_span,
    load_half_pi_clamped,
    load_aim_z_zero_cmp,
    load_aim_z_acos,
    reload_angle_span,
    load_half_pi_sub,
    spill_acos_angle,
    reload_acos_angle,
    load_angle_min_norm,
    load_one_clamp,
    load_zero_weight_cmp,
    store_curve_weight,
    reload_unit_ptr_enable,
    load_correction_enabled,
    arg_context_e05d0,
    arg_aim_vec_e05d0,
    objects_table_2,
    objects_data_2,
    unit_entry_2,
    load_node_offset,
    load_fwd_y,
    load_fwd_x,
    reload_unit_ptr_target,
    arg_out_vec,
    load_out_z,
    load_node_z,
    load_out_x,
    load_node_x,
    load_out_y,
    load_node_y,
    store_delta_z,
    load_target_x,
    load_left_y,
    load_left_x,
    store_local_target_x,
    load_target_y,
    load_target_z,
    reload_local_target_x,
    load_min_fwd_cmp,
    store_local_target_y,
    store_local_target_z,
    load_min_fwd_val,
    arg_aim_vec_tail,
    reload_local_target_y,
    load_scale_fwd,
    reload_local_target_z,
    reload_delta_z,
    load_scale_left,
    load_weight_fwd,
    load_weight_left,
    load_scale_up,
    load_out_y_add,
    store_out_y,
    load_out_z_add,
    load_weight_up,
    load_out_x_add,
    store_out_x,
    store_out_z,
    arg_context_exit,
    count,
};

struct Kept {
    std::uint32_t header_offset{};
    std::uint32_t tag_def{};
    std::uint32_t aim_vec{};
    std::uint32_t context{};
};

template<class Memory, class Frame>
void apply_aim_correction(Memory &memory, Frame &frame, std::uint32_t unit_handle) {
    using enum Access;
    Kept kept{};
    kept.header_offset = frame.open_frame_and_header_offset(unit_handle);
    const auto objects = memory.load32(objects_table, objects_global);
    const auto obj_data = memory.load32(objects_data, objects + 0x44u);
    kept.header_offset = frame.shift_header_offset(kept.header_offset);
    const auto unit = memory.load32(unit_entry, obj_data + kept.header_offset + 8u);
    const auto tag_handle = memory.load32(unit_tag_handle, unit + unit_field::tag_handle);
    frame.save_esi();
    kept.aim_vec = memory.load32(arg_aim_vec, frame.slot(0x3cu));
    const auto tag_idx = frame.mask_tag_handle(tag_handle);
    memory.store32(store_unit_ptr, frame.slot(0x10u), unit);
    const auto tags = memory.load32(tags_table, tags_global);
    frame.save_edi();
    kept.context = memory.load32(arg_context_enter, frame.slot(0x44u));
    const auto tag_off = frame.shift_tag_index(tag_idx);
    kept.tag_def = memory.load32(tag_def_entry, tags + tag_off + 8u);

    frame.enter_b1720(kept);

    const auto max_angle = memory.load32(load_angle_max, kept.tag_def + tag_field::angle_max);
    const auto min_angle = memory.load32(load_angle_min_cmp, kept.tag_def + tag_field::angle_min);
    if (frame.angle_range_valid(max_angle, min_angle)) {
        const auto neg_one = memory.load32(load_neg_one, neg_one_constant);
        const auto aim_z_low = memory.load32(load_aim_z_low_cmp, kept.aim_vec + 8u);
        frame.prepare_angle_eval(neg_one, aim_z_low);
        const auto span = frame.compute_angle_span(memory.load32(load_angle_min_span, kept.tag_def + tag_field::angle_min));
        memory.store32(store_angle_span, frame.slot(0x18u), span);

        if (frame.z_at_or_below_neg_one()) {
            frame.set_xmm0(memory.load32(load_half_pi_clamped, half_pi_constant));
        } else if (frame.z_negative(memory.load32(load_aim_z_zero_cmp, kept.aim_vec + 8u))) {
            frame.push_negated_z(memory.load32(load_aim_z_acos, kept.aim_vec + 8u));
            frame.call_acos(kept);
            frame.reload_span_and_zero_xmm1(memory.load32(reload_angle_span, frame.slot(0x18u)));
            frame.sub_from_half_pi(memory.load32(load_half_pi_sub, half_pi_constant));
            memory.store32(spill_acos_angle, frame.slot(0x10u), frame.spill_pop_angle());
            frame.set_xmm0(memory.load32(reload_acos_angle, frame.slot(0x10u)));
        } else {
            frame.set_xmm0_zero();
        }

        frame.normalize_angle(memory.load32(load_angle_min_norm, kept.tag_def + tag_field::angle_min));
        if (frame.t_below_zero()) {
            frame.clamp_xmm0_to_xmm1();
        } else if (frame.t_above_one(memory.load32(load_one_clamp, one_constant))) {
            frame.clamp_xmm0_to_xmm1();
        }

        const auto weight = frame.evaluate_curve(kept);
        const bool weight_positive = frame.compare_weight_positive(memory.load32(load_zero_weight_cmp, zero_constant));
        memory.store32(store_curve_weight, frame.slot(0x10u), weight);

        if (weight_positive) {
            const auto saved_unit = memory.load32(reload_unit_ptr_enable, frame.slot(0x14u));
            const auto enabled = memory.load8(load_correction_enabled, saved_unit + unit_field::correction_enabled);
            if (frame.is_correction_enabled(enabled)) {
                const auto ctx = memory.load32(arg_context_e05d0, frame.slot(0x44u));
                const auto aim = memory.load32(arg_aim_vec_e05d0, frame.slot(0x40u));
                frame.call_e05d0(ctx, aim, kept);

                const auto objects2 = memory.load32(objects_table_2, objects_global);
                const auto obj_data2 = memory.load32(objects_data_2, objects2 + 0x44u);
                const auto unit2 = memory.load32(unit_entry_2, obj_data2 + kept.header_offset + 8u);
                const auto node_off = memory.load16(load_node_offset, unit2 + unit_field::node_offset_i16);
                frame.set_xmm6(memory.load32(load_fwd_y, frame.slot(0x1cu)));
                frame.set_xmm7(memory.load32(load_fwd_x, frame.slot(0x18u)));
                const auto unit_for_target = memory.load32(reload_unit_ptr_target, frame.slot(0x14u));
                const auto node_pos = frame.node_position_addr(unit2, node_off);
                const auto out_vec = memory.load32(arg_out_vec, frame.slot(0x3cu));

                const auto out_z = memory.load32(load_out_z, out_vec + 8u);
                const auto node_z = memory.load32(load_node_z, node_pos + 8u);
                const auto dz = frame.sub_z(out_z, node_z);
                const auto out_x = memory.load32(load_out_x, out_vec);
                const auto node_x = memory.load32(load_node_x, node_pos);
                frame.sub_x(out_x, node_x);
                const auto out_y = memory.load32(load_out_y, out_vec + 4u);
                const auto node_y = memory.load32(load_node_y, node_pos + 4u);
                frame.sub_y(out_y, node_y);
                memory.store32(store_delta_z, frame.slot(0x34u), dz);

                const auto target_addr = frame.dot_fwd_and_target_addr(unit_for_target);
                const auto tx = memory.load32(load_target_x, target_addr);
                frame.finish_dot_fwd();
                frame.mul_left_y(memory.load32(load_left_y, frame.slot(0x24u)));
                frame.set_xmm1(memory.load32(load_left_x, frame.slot(0x20u)));
                memory.store32(store_local_target_x, frame.slot(0x20u), tx);
                const auto ty = memory.load32(load_target_y, target_addr + 4u);
                const auto tz = memory.load32(load_target_z, target_addr + 8u);
                frame.mul_left_x();
                const auto tx_reloaded = memory.load32(reload_local_target_x, frame.slot(0x20u));
                const auto min_fwd = memory.load32(load_min_fwd_cmp, kept.tag_def + tag_field::min_forward);
                const bool keep_fwd = frame.compare_forward_and_finish_dot_left(tx_reloaded, min_fwd);
                memory.store32(store_local_target_y, frame.slot(0x24u), ty);
                memory.store32(store_local_target_z, frame.slot(0x28u), tz);
                if (!keep_fwd) {
                    frame.set_xmm2(memory.load32(load_min_fwd_val, kept.tag_def + tag_field::min_forward));
                }

                (void)memory.load32(arg_aim_vec_tail, frame.slot(0x40u));
                frame.compute_forward_error();
                frame.set_xmm4(memory.load32(reload_local_target_y, frame.slot(0x24u)));
                frame.move_fwd_err_to_xmm3();
                frame.set_xmm2(memory.load32(load_scale_fwd, kept.tag_def + tag_field::scale_fwd));
                frame.compute_lateral_error();
                frame.set_xmm5(memory.load32(reload_local_target_z, frame.slot(0x28u)));
                frame.compute_vertical_error(memory.load32(reload_delta_z, frame.slot(0x34u)));

                frame.scale_fwd_step1();
                frame.set_xmm3(memory.load32(load_scale_left, kept.tag_def + tag_field::scale_left));
                frame.scale_fwd_step2(memory.load32(load_weight_fwd, frame.slot(0x10u)));
                frame.scale_left(memory.load32(load_weight_left, frame.slot(0x10u)));
                frame.set_xmm4(memory.load32(load_scale_up, kept.tag_def + tag_field::scale_up));

                const auto new_y = frame.combine_y(memory.load32(load_out_y_add, out_vec + 4u));
                frame.scale_x_left_term();
                memory.store32(store_out_y, out_vec + 4u, new_y);

                frame.set_xmm0(memory.load32(load_out_z_add, out_vec + 8u));
                frame.scale_up(memory.load32(load_weight_up, frame.slot(0x10u)));
                const auto new_x = frame.combine_x(memory.load32(load_out_x_add, out_vec));
                const auto new_z = frame.combine_z();
                memory.store32(store_out_x, out_vec, new_x);
                memory.store32(store_out_z, out_vec + 8u, new_z);
            }
        }
    }

    kept.context = memory.load32(arg_context_exit, frame.slot(0x44u));
    frame.exit_b1720_and_finish(kept);
}

} // namespace halo2::native_unit_aim_correction

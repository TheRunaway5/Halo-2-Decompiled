#pragma once
// Native TU1.5 scenario light instance creator (C2550).
// Resolves light tag definition, checks lightmap/shader eligibility, allocates
// a light datum via 0x16E6A0, populates initial fields and projection params
// (0xC3A20), builds world orientation basis from Euler angles (0x1447E0),
// normalizes the placement-to-target vector (0x30BD0) with zero-length and
// frustum dot-product fallbacks, computes bounding center and optional position
// nudge, and registers the light via 0xC2CB0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_scenario_light_create {

inline constexpr std::uint32_t stack_frame_size = 0xc4u;
inline constexpr std::uint32_t placement_ptr_pre_push_offset = 0xd8u;
inline constexpr std::uint32_t basis_arg_pre_call_offset = 0x30u;

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t light_data_array_global = 0x4ecbdcu;
inline constexpr std::uint32_t light_globals_time_global = 0x4ecbd8u;
inline constexpr std::uint32_t dot_threshold_global = 0x46a0ccu;
inline constexpr std::uint32_t default_scale_global = 0x46a0d0u;
inline constexpr std::uint32_t zero_length_global = 0x46a0e8u;
inline constexpr std::uint32_t position_nudge_global = 0x46a180u;

inline constexpr std::uint32_t datum_new_target = 0x16e6a0u;
inline constexpr std::uint32_t projection_params_target = 0xc3a20u;
inline constexpr std::uint32_t euler_basis_target = 0x1447e0u;
inline constexpr std::uint32_t normalize_vector_target = 0x30bd0u;
inline constexpr std::uint32_t register_light_target = 0xc2cb0u;

inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint8_t def_flag_disabled_for_lightmap = 0x01u;
inline constexpr std::uint8_t def_nudge_skip_mask = 0x09u;
inline constexpr std::uint16_t lightmap_dynamic_type = 0x0003u;
inline constexpr std::uint8_t placement_flag_mask = 0x04u;
inline constexpr std::uint32_t placement_flag_shift = 3u;
inline constexpr std::uint16_t light_base_flags = 0x0005u;
inline constexpr std::uint8_t lahf_zf_pf_mask = 0x44u;

struct TagInstanceEntryLayout {
    std::byte header[0x08u];
    std::uint32_t definition;
    std::byte tail[0x04u];
};
static_assert(offsetof(TagInstanceEntryLayout, definition) == 0x08u);
static_assert(sizeof(TagInstanceEntryLayout) == 0x10u);

struct LightTagDefinitionLayout {
    std::uint8_t flags;
    std::byte body[0x93u];
    std::uint32_t shader_tag;
};
static_assert(offsetof(LightTagDefinitionLayout, flags) == 0x00u);
static_assert(offsetof(LightTagDefinitionLayout, shader_tag) == 0x94u);

struct ScenarioLightPlacementLayout {
    std::byte header[0x08u];
    std::uint32_t position[3];
    std::uint32_t euler_angles[3];
    std::byte body[0x1eu];
    std::uint8_t flags;
    std::byte pad_3f;
    std::uint16_t lightmap_type;
    std::byte mid[0x0au];
    std::uint32_t target_position[3];
};
static_assert(offsetof(ScenarioLightPlacementLayout, position) == 0x08u);
static_assert(offsetof(ScenarioLightPlacementLayout, euler_angles) == 0x14u);
static_assert(offsetof(ScenarioLightPlacementLayout, flags) == 0x3eu);
static_assert(offsetof(ScenarioLightPlacementLayout, lightmap_type) == 0x40u);
static_assert(offsetof(ScenarioLightPlacementLayout, target_position) == 0x4cu);

struct LightDataArrayLayout {
    std::byte header[0x44u];
    std::uint32_t elements;
};
static_assert(offsetof(LightDataArrayLayout, elements) == 0x44u);

struct LightDatumLayout {
    std::uint16_t salt;
    std::uint16_t flags;
    std::uint32_t definition_index;
    std::uint32_t placement_index;
    std::uint32_t created_time;
    std::uint32_t cluster_ref;
    std::uint32_t object_index;
    std::byte pad_18[0x34u];
    std::uint32_t first_attachment;
    std::uint32_t owner_index;
    std::uint16_t owner_node;
    std::uint16_t effect_type;
    std::uint32_t parent_datum;
    std::uint16_t parent_slot;
    std::byte pad_5e[0x26u];
    std::uint32_t position[3];
    std::uint32_t center[3];
    std::byte pad_9c[0x10u];
    std::uint32_t forward[3];
    std::uint32_t up[3];
    std::byte pad_c4[0x08u];
    std::uint32_t fade_scale;
    std::uint32_t intensity_scale;
    std::byte pad_d4[0x38u];
    std::uint32_t runtime_slot;
};
static_assert(offsetof(LightDatumLayout, flags) == 0x02u);
static_assert(offsetof(LightDatumLayout, definition_index) == 0x04u);
static_assert(offsetof(LightDatumLayout, placement_index) == 0x08u);
static_assert(offsetof(LightDatumLayout, created_time) == 0x0cu);
static_assert(offsetof(LightDatumLayout, cluster_ref) == 0x10u);
static_assert(offsetof(LightDatumLayout, object_index) == 0x14u);
static_assert(offsetof(LightDatumLayout, first_attachment) == 0x4cu);
static_assert(offsetof(LightDatumLayout, owner_index) == 0x50u);
static_assert(offsetof(LightDatumLayout, owner_node) == 0x54u);
static_assert(offsetof(LightDatumLayout, effect_type) == 0x56u);
static_assert(offsetof(LightDatumLayout, parent_datum) == 0x58u);
static_assert(offsetof(LightDatumLayout, parent_slot) == 0x5cu);
static_assert(offsetof(LightDatumLayout, position) == 0x84u);
static_assert(offsetof(LightDatumLayout, center) == 0x90u);
static_assert(offsetof(LightDatumLayout, forward) == 0xacu);
static_assert(offsetof(LightDatumLayout, up) == 0xb8u);
static_assert(offsetof(LightDatumLayout, fade_scale) == 0xccu);
static_assert(offsetof(LightDatumLayout, intensity_scale) == 0xd0u);
static_assert(offsetof(LightDatumLayout, runtime_slot) == 0x10cu);
static_assert(sizeof(LightDatumLayout) == 0x110u);

struct LightCreateFrameLayout {
    std::byte saved_regs[0x10u];
    std::uint32_t target_dir[3];
    std::uint32_t light_def;
    std::uint32_t light_datum;
    std::byte basis_header[0x10u];
    std::uint32_t basis_up[3];
    std::uint32_t basis_forward[3];
    std::byte pad_4c[0x0cu];
    std::uint32_t projection_type;
    std::uint32_t radius_x;
    std::uint32_t radius_y;
    std::byte pad_64[0x08u];
    std::uint32_t frustum_far;
    std::byte pad_70[0x68u];
    std::uint32_t arg_placement_index;
    std::uint8_t arg_override_flag;
    std::byte pad_dd[0x03u];
    std::uint32_t arg_placement_ptr;
};
static_assert(offsetof(LightCreateFrameLayout, target_dir) == 0x10u);
static_assert(offsetof(LightCreateFrameLayout, light_def) == 0x1cu);
static_assert(offsetof(LightCreateFrameLayout, light_datum) == 0x20u);
static_assert(offsetof(LightCreateFrameLayout, basis_up) == 0x34u);
static_assert(offsetof(LightCreateFrameLayout, basis_forward) == 0x40u);
static_assert(offsetof(LightCreateFrameLayout, projection_type) == 0x58u);
static_assert(offsetof(LightCreateFrameLayout, radius_x) == 0x5cu);
static_assert(offsetof(LightCreateFrameLayout, radius_y) == 0x60u);
static_assert(offsetof(LightCreateFrameLayout, frustum_far) == 0x6cu);
static_assert(offsetof(LightCreateFrameLayout, arg_placement_index) == 0xd8u);
static_assert(offsetof(LightCreateFrameLayout, arg_override_flag) == 0xdcu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct scenario_light_create {
    enum class Access : unsigned {
        tag_instances_ptr,
        placement_ptr_arg,
        light_def_ptr,
        def_flags_read,
        local_def_store,
        lightmap_type_read,
        override_flag_read,
        shader_tag_read,
        light_array_ptr,
        local_datum_store,
        light_elements_ptr,
        placement_idx_arg,
        default_scale_read,
        store_placement_idx,
        store_object_idx,
        store_first_attach,
        store_owner_node,
        store_parent_datum,
        store_parent_slot,
        store_owner_idx,
        store_effect_type,
        store_initial_flags,
        store_def_idx,
        store_intensity_scale,
        store_fade_scale,
        placement_flags_read,
        store_cluster_ref,
        store_final_flags,
        euler_z_read,
        euler_y_read,
        euler_x_read,
        pos_x_read,
        pos_x_write,
        pos_y_read,
        pos_y_write,
        pos_z_read,
        pos_z_write,
        fwd_x_read,
        fwd_x_write,
        fwd_y_read,
        fwd_y_write,
        fwd_z_read,
        fwd_z_write,
        up_x_read,
        up_x_write,
        up_y_read,
        up_y_write,
        up_z_read,
        up_z_write,
        target_x_read,
        origin_x_read,
        dir_x_write,
        target_y_read,
        origin_y_read,
        dir_y_write,
        target_z_read,
        origin_z_read,
        dir_z_write,
        zero_len_read,
        proj_type_read,
        zfb_fwd_x_read,
        zfb_fwd_y_read,
        zfb_dir_x_write,
        zfb_fwd_z_read,
        zfb_dir_y_write,
        zfb_dir_z_write,
        nz_dir_y_read,
        nz_dir_z_read,
        dot1_fwd_z_read,
        dot1_fwd_y_read,
        dot1_fwd_x_read,
        dot1_dir_x_read,
        dot_thresh_read,
        dfb_fwd_x_read,
        dfb_fwd_y_read,
        dfb_dir_x_write,
        dfb_fwd_z_read,
        dfb_dir_y_write,
        dfb_dir_z_write,
        rel_dir_z_read,
        rel_dir_y_read,
        rel_dir_x_read,
        dot2_fwd_z_read,
        dot2_fwd_y_read,
        dot2_fwd_x_read,
        frustum_far_read,
        sph_dir_x_read,
        radius_x_read,
        radius_y_read,
        local_def_reload,
        center_pos_x_read,
        center_x_write,
        center_pos_y_read,
        center_y_write,
        center_pos_z_read,
        center_z_write,
        nudge_flags_read,
        nudge_const_read,
        nudge_pos_x_read,
        nudge_pos_x_write,
        nudge_pos_y_read,
        nudge_pos_y_write,
        nudge_pos_z_read,
        nudge_pos_z_write,
        local_datum_reload,
        light_time_read,
        created_time_write,
        runtime_slot_write,
    };

    enum class Outcome : unsigned {
        rejected_flag_bit0,
        rejected_lightmap_override_zero,
        alloc_failed_shader_valid,
        alloc_failed_allowed_by_type,
        alloc_failed_allowed_by_override,
        zero_len_frustum_nudged,
        zero_len_spherical_rx_gt_ry,
        nonzero_spherical_rx_le_ry,
        nonzero_frustum_kept_no_nudge,
        nonzero_frustum_fallback_nudged,
        created_other,
    };

    struct Kept {
        std::uint32_t ebx_val;
        std::uint32_t ebp_val;
        std::uint32_t esi_val;
        std::uint32_t edi_val;
        std::uint32_t edx_val;
    };

    template<class Memory, class Frame>
    static Outcome create(Memory &memory, Frame &frame, std::uint32_t tag_datum) {
        using enum Access;

        frame.sub_stack_frame();
        const std::uint32_t tag_table = memory.load32(tag_instances_ptr, tag_instances_global);
        frame.save_ebx_ebp(tag_datum);
        const std::uint32_t placement = memory.load32(placement_ptr_arg, frame.esp_offset(placement_ptr_pre_push_offset));
        const std::uint32_t entry_offset = frame.compute_tag_entry_offset(tag_datum);
        const std::uint32_t light_def = memory.load32(
            light_def_ptr, at(tag_table + entry_offset, offsetof(TagInstanceEntryLayout, definition)));

        const std::uint32_t invalid = frame.save_esi_edi_init_allow();
        const std::uint32_t def_flags = memory.load8(def_flags_read, at(light_def, offsetof(LightTagDefinitionLayout, flags)));
        const bool flag0_set = frame.test_def_flag0(def_flags);
        memory.store32(local_def_store, frame.esp_offset(offsetof(LightCreateFrameLayout, light_def)), light_def);
        frame.set_return_invalid(invalid);

        bool rejected_by_flag0 = false;
        bool allowed_by_type = false;
        bool allowed_by_override = false;
        if (flag0_set) {
            rejected_by_flag0 = true;
            frame.clear_allow_flag();
        } else {
            const std::uint32_t lm_type = memory.load16(
                lightmap_type_read, at(placement, offsetof(ScenarioLightPlacementLayout, lightmap_type)));
            if (!frame.is_dynamic_lightmap(lm_type)) {
                allowed_by_type = true;
            } else {
                const std::uint32_t ov = memory.load8(
                    override_flag_read, frame.esp_offset(offsetof(LightCreateFrameLayout, arg_override_flag)));
                if (frame.is_override_nonzero(ov)) {
                    allowed_by_override = true;
                } else {
                    frame.clear_allow_flag();
                }
            }
        }

        const std::uint32_t shader_tag = memory.load32(
            shader_tag_read, at(light_def, offsetof(LightTagDefinitionLayout, shader_tag)));
        const bool shader_valid = !frame.equals_u32(shader_tag, invalid);
        if (!shader_valid && !frame.test_allow_flag()) {
            frame.epilogue();
            return rejected_by_flag0 ? Outcome::rejected_flag_bit0 : Outcome::rejected_lightmap_override_zero;
        }

        const std::uint32_t data_array = memory.load32(light_array_ptr, light_data_array_global);
        Kept kept{tag_datum, placement, 0u, invalid, data_array};
        const std::uint32_t light_datum = frame.call_datum_new(kept);
        const bool alloc_failed = frame.equals_u32(light_datum, kept.edi_val);
        memory.store32(local_datum_store, frame.esp_offset(offsetof(LightCreateFrameLayout, light_datum)), light_datum);
        if (alloc_failed) {
            frame.epilogue();
            if (shader_valid) return Outcome::alloc_failed_shader_valid;
            return allowed_by_type ? Outcome::alloc_failed_allowed_by_type : Outcome::alloc_failed_allowed_by_override;
        }

        const std::uint32_t elements = memory.load32(
            light_elements_ptr, at(kept.edx_val, offsetof(LightDataArrayLayout, elements)));
        const std::uint32_t placement_idx = memory.load32(
            placement_idx_arg, frame.esp_offset(offsetof(LightCreateFrameLayout, arg_placement_index)));
        const std::uint32_t scale_bits = memory.load32(default_scale_read, default_scale_global);
        const std::uint32_t light = frame.compute_light_ptr_and_scale(light_datum, elements, scale_bits);
        const std::uint32_t zero = 0u;

        memory.store32(store_placement_idx, at(light, offsetof(LightDatumLayout, placement_index)), placement_idx);
        memory.store32(store_object_idx, at(light, offsetof(LightDatumLayout, object_index)), kept.edi_val);
        memory.store32(store_first_attach, at(light, offsetof(LightDatumLayout, first_attachment)), kept.edi_val);
        memory.store16(store_owner_node, at(light, offsetof(LightDatumLayout, owner_node)), kept.edi_val & 0xffffu);
        memory.store32(store_parent_datum, at(light, offsetof(LightDatumLayout, parent_datum)), kept.edi_val);
        memory.store16(store_parent_slot, at(light, offsetof(LightDatumLayout, parent_slot)), kept.edi_val & 0xffffu);
        memory.store32(store_owner_idx, at(light, offsetof(LightDatumLayout, owner_index)), zero);
        memory.store16(store_effect_type, at(light, offsetof(LightDatumLayout, effect_type)), zero);
        memory.store16(store_initial_flags, at(light, offsetof(LightDatumLayout, flags)), light_base_flags);
        memory.store32(store_def_idx, at(light, offsetof(LightDatumLayout, definition_index)), kept.ebx_val);
        memory.store32(store_intensity_scale, at(light, offsetof(LightDatumLayout, intensity_scale)), scale_bits);
        memory.store32(store_fade_scale, at(light, offsetof(LightDatumLayout, fade_scale)), scale_bits);

        const std::uint32_t pflags = memory.load8(
            placement_flags_read, at(kept.ebp_val, offsetof(ScenarioLightPlacementLayout, flags)));
        const std::uint32_t final_flags = frame.build_flags(pflags);
        memory.store32(store_cluster_ref, at(light, offsetof(LightDatumLayout, cluster_ref)), kept.edi_val);
        frame.set_projection_out_edi(frame.esp_offset(offsetof(LightCreateFrameLayout, projection_type)));
        memory.store16(store_final_flags, at(light, offsetof(LightDatumLayout, flags)), final_flags);

        frame.call_projection_params(kept);

        const std::uint32_t ez = memory.load32(euler_z_read, at(kept.ebp_val, offsetof(ScenarioLightPlacementLayout, euler_angles) + 8u));
        const std::uint32_t ey = memory.load32(euler_y_read, at(kept.ebp_val, offsetof(ScenarioLightPlacementLayout, euler_angles) + 4u));
        const std::uint32_t ex = memory.load32(euler_x_read, at(kept.ebp_val, offsetof(ScenarioLightPlacementLayout, euler_angles) + 0u));
        frame.call_euler_basis(ez, ey, ex, kept);

        const std::uint32_t src_pos = at(kept.ebp_val, offsetof(ScenarioLightPlacementLayout, position));
        const std::uint32_t dst_pos = at(kept.esi_val, offsetof(LightDatumLayout, position));
        frame.set_pos_ptrs(src_pos, dst_pos);
        const std::uint32_t px = memory.load32(pos_x_read, src_pos + 0u);
        frame.set_dst_pos_regs(dst_pos);
        memory.store32(pos_x_write, dst_pos + 0u, px);
        const std::uint32_t py = memory.load32(pos_y_read, src_pos + 4u);
        memory.store32(pos_y_write, dst_pos + 4u, py);
        const std::uint32_t pz = memory.load32(pos_z_read, src_pos + 8u);
        memory.store32(pos_z_write, dst_pos + 8u, pz);

        const std::uint32_t basis_fwd = frame.esp_offset(offsetof(LightCreateFrameLayout, basis_forward));
        const std::uint32_t dst_fwd = at(kept.esi_val, offsetof(LightDatumLayout, forward));
        const std::uint32_t fx = memory.load32(fwd_x_read, basis_fwd + 0u);
        frame.set_dst_fwd_regs(dst_fwd);
        memory.store32(fwd_x_write, dst_fwd + 0u, fx);
        const std::uint32_t fy = memory.load32(fwd_y_read, basis_fwd + 4u);
        memory.store32(fwd_y_write, dst_fwd + 4u, fy);
        const std::uint32_t fz = memory.load32(fwd_z_read, basis_fwd + 8u);
        memory.store32(fwd_z_write, dst_fwd + 8u, fz);

        const std::uint32_t basis_up = frame.esp_offset(offsetof(LightCreateFrameLayout, basis_up));
        const std::uint32_t dst_up = at(kept.esi_val, offsetof(LightDatumLayout, up));
        const std::uint32_t ux = memory.load32(up_x_read, basis_up + 0u);
        frame.set_dst_up_reg(dst_up);
        memory.store32(up_x_write, dst_up + 0u, ux);
        const std::uint32_t uy = memory.load32(up_y_read, basis_up + 4u);
        memory.store32(up_y_write, dst_up + 4u, uy);
        const std::uint32_t uz = memory.load32(up_z_read, basis_up + 8u);
        memory.store32(up_z_write, dst_up + 8u, uz);

        const std::uint32_t target_pos = at(kept.ebp_val, offsetof(ScenarioLightPlacementLayout, target_position));
        const std::uint32_t dir_buf = frame.esp_offset(offsetof(LightCreateFrameLayout, target_dir));

        const std::uint32_t tx = memory.load32(target_x_read, target_pos + 0u);
        const std::uint32_t ox = memory.load32(origin_x_read, src_pos + 0u);
        memory.store32(dir_x_write, dir_buf + 0u, frame.sub_ss_xmm0(tx, ox));

        const std::uint32_t ty = memory.load32(target_y_read, target_pos + 4u);
        const std::uint32_t oy = memory.load32(origin_y_read, src_pos + 4u);
        memory.store32(dir_y_write, dir_buf + 4u, frame.sub_ss_xmm0(ty, oy));

        const std::uint32_t tz = memory.load32(target_z_read, target_pos + 8u);
        const std::uint32_t oz = memory.load32(origin_z_read, src_pos + 8u);
        const std::uint32_t dz = frame.sub_ss_xmm0(tz, oz);
        frame.set_normalize_arg_eax(dir_buf);
        memory.store32(dir_z_write, dir_buf + 8u, dz);

        frame.call_normalize_vector(kept);

        const std::uint32_t zero_f = memory.load32(zero_len_read, zero_length_global);
        const bool len_nonzero_or_nan = frame.compare_length_nonzero(zero_f);
        const std::uint32_t proj_type = memory.load32(
            proj_type_read, frame.esp_offset(offsetof(LightCreateFrameLayout, projection_type)));

        const std::uint32_t dir_ptr = frame.esp_offset(offsetof(LightCreateFrameLayout, target_dir));
        const std::uint32_t fwd_src = frame.esp_offset(offsetof(LightCreateFrameLayout, basis_forward));
        const std::uint32_t fwd_ptr = kept.ebx_val;

        bool was_zero_length = false;
        bool was_frustum = false;
        bool used_dot_fallback = false;
        bool rx_gt_ry = false;

        auto run_spherical = [&]() {
            const std::uint32_t rx = memory.load32(radius_x_read, frame.esp_offset(offsetof(LightCreateFrameLayout, radius_x)));
            const std::uint32_t ry = memory.load32(radius_y_read, frame.esp_offset(offsetof(LightCreateFrameLayout, radius_y)));
            rx_gt_ry = frame.select_max_radius(rx, ry);
        };

        auto run_frustum_or_spherical = [&]() {
            if (!frame.test_proj_type_nonzero(proj_type)) {
                run_spherical();
                return;
            }
            was_frustum = true;
            const std::uint32_t dfz = memory.load32(dot2_fwd_z_read, fwd_ptr + 8u);
            const std::uint32_t dfy = memory.load32(dot2_fwd_y_read, fwd_ptr + 4u);
            frame.dot2_zy(dfz, dfy);
            const std::uint32_t dfx = memory.load32(dot2_fwd_x_read, fwd_ptr + 0u);
            const std::uint32_t far_d = memory.load32(
                frustum_far_read, frame.esp_offset(offsetof(LightCreateFrameLayout, frustum_far)));
            frame.dot2_x_and_scale(dfx, far_d);
        };

        auto reload_dir = [&]() {
            const std::uint32_t rz = memory.load32(rel_dir_z_read, dir_ptr + 8u);
            const std::uint32_t ry = memory.load32(rel_dir_y_read, dir_ptr + 4u);
            const std::uint32_t rx = memory.load32(rel_dir_x_read, dir_ptr + 0u);
            frame.load_dir_xyz(rx, ry, rz);
        };

        if (!len_nonzero_or_nan) {
            was_zero_length = true;
            const std::uint32_t bx = memory.load32(zfb_fwd_x_read, fwd_src + 0u);
            const std::uint32_t by = memory.load32(zfb_fwd_y_read, fwd_src + 4u);
            memory.store32(zfb_dir_x_write, dir_ptr + 0u, bx);
            const std::uint32_t bz = memory.load32(zfb_fwd_z_read, fwd_src + 8u);
            memory.store32(zfb_dir_y_write, dir_ptr + 4u, by);
            memory.store32(zfb_dir_z_write, dir_ptr + 8u, bz);
            reload_dir();
            run_frustum_or_spherical();
        } else {
            const bool is_frustum_shape = frame.test_proj_type_nonzero(proj_type);
            const std::uint32_t dy = memory.load32(nz_dir_y_read, dir_ptr + 4u);
            const std::uint32_t dz_v = memory.load32(nz_dir_z_read, dir_ptr + 8u);
            frame.load_dir_yz(dy, dz_v);
            if (!is_frustum_shape) {
                const std::uint32_t dx = memory.load32(sph_dir_x_read, dir_ptr + 0u);
                frame.load_dir_x(dx);
                run_spherical();
            } else {
                const std::uint32_t fz1 = memory.load32(dot1_fwd_z_read, fwd_ptr + 8u);
                const std::uint32_t fy1 = memory.load32(dot1_fwd_y_read, fwd_ptr + 4u);
                const std::uint32_t fx1 = memory.load32(dot1_fwd_x_read, fwd_ptr + 0u);
                frame.dot1_zy(fz1, fy1, fx1);
                const std::uint32_t dx1 = memory.load32(dot1_dir_x_read, dir_ptr + 0u);
                frame.dot1_x(dx1);
                const std::uint32_t thresh = memory.load32(dot_thresh_read, dot_threshold_global);
                if (frame.dot_below_threshold(thresh)) {
                    used_dot_fallback = true;
                    const std::uint32_t bx = memory.load32(dfb_fwd_x_read, fwd_src + 0u);
                    const std::uint32_t by = memory.load32(dfb_fwd_y_read, fwd_src + 4u);
                    memory.store32(dfb_dir_x_write, dir_ptr + 0u, bx);
                    const std::uint32_t bz = memory.load32(dfb_fwd_z_read, fwd_src + 8u);
                    memory.store32(dfb_dir_y_write, dir_ptr + 4u, by);
                    memory.store32(dfb_dir_z_write, dir_ptr + 8u, bz);
                    reload_dir();
                }
                run_frustum_or_spherical();
            }
        }

        const std::uint32_t saved_def = memory.load32(
            local_def_reload, frame.esp_offset(offsetof(LightCreateFrameLayout, light_def)));
        const std::uint32_t pos_ptr = kept.edi_val;
        const std::uint32_t center_ptr = at(kept.esi_val, offsetof(LightDatumLayout, center));

        const std::uint32_t cpx = memory.load32(center_pos_x_read, pos_ptr + 0u);
        memory.store32(center_x_write, center_ptr + 0u, frame.center_lane(3u, cpx));
        const std::uint32_t cpy = memory.load32(center_pos_y_read, pos_ptr + 4u);
        memory.store32(center_y_write, center_ptr + 4u, frame.center_lane(2u, cpy));
        const std::uint32_t cpz = memory.load32(center_pos_z_read, pos_ptr + 8u);
        memory.store32(center_z_write, center_ptr + 8u, frame.center_lane(1u, cpz));

        const std::uint32_t nflags = memory.load8(nudge_flags_read, at(saved_def, offsetof(LightTagDefinitionLayout, flags)));
        const bool nudged = frame.should_nudge_position(nflags);
        if (nudged) {
            const std::uint32_t nudge = memory.load32(nudge_const_read, position_nudge_global);
            frame.load_nudge_const(nudge);
            const std::uint32_t npx = memory.load32(nudge_pos_x_read, pos_ptr + 0u);
            memory.store32(nudge_pos_x_write, pos_ptr + 0u, frame.nudge_lane(3u, npx));
            const std::uint32_t npy = memory.load32(nudge_pos_y_read, pos_ptr + 4u);
            memory.store32(nudge_pos_y_write, pos_ptr + 4u, frame.nudge_lane(2u, npy));
            const std::uint32_t npz = memory.load32(nudge_pos_z_read, pos_ptr + 8u);
            memory.store32(nudge_pos_z_write, pos_ptr + 8u, frame.nudge_lane(1u, npz));
        }

        const std::uint32_t created_datum = memory.load32(
            local_datum_reload, frame.esp_offset(offsetof(LightCreateFrameLayout, light_datum)));
        frame.call_register_light(created_datum, kept);

        const std::uint32_t cur_time = memory.load32(light_time_read, light_globals_time_global);
        const std::uint32_t stamped_time = frame.decrement_time(cur_time);
        memory.store32(created_time_write, at(kept.esi_val, offsetof(LightDatumLayout, created_time)), stamped_time);
        memory.store32(runtime_slot_write, at(kept.esi_val, offsetof(LightDatumLayout, runtime_slot)), invalid_datum);
        frame.set_return_datum(kept.edi_val);
        frame.epilogue();

        if (was_zero_length && was_frustum && nudged) return Outcome::zero_len_frustum_nudged;
        if (was_zero_length && !was_frustum && rx_gt_ry) return Outcome::zero_len_spherical_rx_gt_ry;
        if (!was_zero_length && !was_frustum && !rx_gt_ry) return Outcome::nonzero_spherical_rx_le_ry;
        if (!was_zero_length && was_frustum && !used_dot_fallback && !nudged) return Outcome::nonzero_frustum_kept_no_nudge;
        if (!was_zero_length && was_frustum && used_dot_fallback && nudged) return Outcome::nonzero_frustum_fallback_nudged;
        return Outcome::created_other;
    }
};

} // namespace halo2::native_scenario_light_create

#pragma once
// Native TU1.5 vehicle ground-effect / dust emitter (F85C0).
// Pure logic: resolves the vehicle object and tag definition, checks its
// ground-effect tag (+0x2A0), queries up to 16 wheel/exhaust markers across
// two marker names (0xF0000BB, 0xD0000BC via 0xBAD60), casts a ground ray per
// marker (0x148E20 + 0x16C620), and spawns a surface-aligned effect packet
// (0x122B60 + 0x179230 + 0x178E30) on hit.
#include <cstddef>
#include <cstdint>

namespace halo2::native_vehicle_ground_effect_emit {

inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t rng_seed_ptr_global = 0x4f3cd8u;
inline constexpr std::uint32_t ray_scale_mul_global = 0x46a10cu;
inline constexpr std::uint32_t ray_scale_bias_global = 0x46a11cu;
inline constexpr std::uint32_t up_axis_ptr_global = 0x474d1cu;
inline constexpr std::uint32_t one_float_global = 0x46a0d0u;

inline constexpr std::uint32_t get_markers_target = 0xbad60u;
inline constexpr std::uint32_t cone_dir_target = 0x148e20u;
inline constexpr std::uint32_t raycast_target = 0x16c620u;
inline constexpr std::uint32_t orient_basis_target = 0x122b60u;
inline constexpr std::uint32_t surface_frame_target = 0x179230u;
inline constexpr std::uint32_t spawn_effect_target = 0x178e30u;

inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t primary_marker_name = 0xf0000bbu;
inline constexpr std::uint32_t secondary_marker_name = 0xd0000bcu;
inline constexpr std::uint32_t primary_marker_limit = 0xfu;
inline constexpr std::uint32_t total_marker_limit = 0x10u;
inline constexpr std::uint32_t marker_stride = 0x70u;
inline constexpr std::uint32_t cone_angle_bits = 0x3e860a92u;
inline constexpr std::uint32_t raycast_flags = 0x800007u;
inline constexpr std::uint32_t effect_packet_dwords = 0x18u;
inline constexpr std::uint32_t default_tint_color = 0xff808080u;
inline constexpr std::uint32_t effect_kind_flag = 0x4u;
inline constexpr std::uint32_t effect_extra_kind = 0x6u;
inline constexpr std::uint32_t frame_bytes = 0x8a4u;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct ObjectHeaderTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ObjectHeaderTable, data_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint8_t reserved[0x8];
    std::uint32_t object_ptr;
};
static_assert(sizeof(ObjectHeaderEntry) == 0xcu);
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct VehicleObject {
    std::uint32_t tag_datum;
    std::uint8_t reserved[0x36c];
    std::uint32_t primary_scale_bits;
    std::uint32_t secondary_scale_bits;
};
static_assert(offsetof(VehicleObject, tag_datum) == 0x0u);
static_assert(offsetof(VehicleObject, primary_scale_bits) == 0x370u);
static_assert(offsetof(VehicleObject, secondary_scale_bits) == 0x374u);

struct VehicleDefinition {
    std::uint8_t reserved[0x2a0];
    std::uint32_t ground_effect_tag;
};
static_assert(offsetof(VehicleDefinition, ground_effect_tag) == 0x2a0u);

namespace vehicle_ground_effect_emit {

enum class Access : unsigned {
    arg_veh_handle_read,
    object_table_read,
    object_data_read,
    object_ptr_read,
    tag_instances_read,
    local_obj_write,
    obj_tag_datum_read,
    veh_def_read,
    ground_effect_tag_read,
    local_veh_def_write,
    local_count0_write,
    arg_veh_handle2_read,
    local_idx_zero_write,
    local_total_write,
    rng_seed_ptr_read,
    hit_surf_init_write,
    local_idx_cmp_read,
    local_count0_cmp_read,
    local_obj_primary_read,
    obj_primary_scale_read,
    local_obj_secondary_read,
    obj_secondary_scale_read,
    ray_scale_mul_read,
    ray_scale_bias_read,
    arg_veh_handle_ray_read,
    dir_x_read, ray_x_write,
    dir_y_read, ray_y_write,
    dir_z_read, ray_z_write,
    hit_dir_y_read, hit_dir_z_read, hit_dir_x_read,
    basis_y_write, basis_z_write,
    up_axis_ptr_read,
    basis_x_write,
    one_float_read, hit_t_read,
    pkt_f7c_write, pkt_f80_write, pkt_f84_write, pkt_f78_write, pkt_fa4_write,
    local_veh_def_reload_read,
    pkt_f9c_write, pkt_fa0_write,
    ground_effect_tag2_read,
    pkt_f64_write, pkt_f54_write, pkt_f5c_write, pkt_f58_write, pkt_f60_write,
    pkt_f50_write, pkt_f6c_write, pkt_f68_write, pkt_f4c_write,
    pkt_f8c_write, pkt_f90_write,
    local_idx_inc_read, local_total_cmp_read, local_idx_inc_write,
};

enum class Outcome : unsigned {
    no_ground_effect_tag,
    no_markers,
    markers_missed_ground,
    markers_spawned_effect,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.prologue(frame_bytes);
    const std::uint32_t veh_h = memory.load32(arg_veh_handle_read, frame.ebp_off(8u));
    const std::uint32_t otbl = memory.load32(object_table_read, object_header_table_global);
    const std::uint32_t odata = memory.load32(object_data_read, otbl + offsetof(ObjectHeaderTable, data_ptr));
    const std::uint32_t ooff = frame.compute_obj_off(veh_h, handle_index_mask);
    const std::uint32_t obj = memory.load32(object_ptr_read, odata + ooff + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    memory.store32(local_obj_write, frame.esp_off(8u), obj);
    const std::uint32_t vtag = memory.load32(obj_tag_datum_read, obj + offsetof(VehicleObject, tag_datum));
    const std::uint32_t toff = frame.compute_tag_off(vtag, handle_index_mask, tag_entry_shift);
    const std::uint32_t vdef = memory.load32(veh_def_read, tags + toff + offsetof(TagInstance, definition_ptr));
    const std::uint32_t eff_tag = memory.load32(ground_effect_tag_read, vdef + offsetof(VehicleDefinition, ground_effect_tag));
    const bool no_eff = frame.push_saved_and_is_invalid(eff_tag, invalid_handle);
    memory.store32(local_veh_def_write, frame.esp_off(0x2cu), vdef);
    if (no_eff) {
        frame.finish(ret_pop_bytes);
        return Outcome::no_ground_effect_tag;
    }

    const std::uint32_t cnt0_raw = frame.call_primary_markers(primary_marker_limit, primary_marker_name, veh_h, get_markers_target);
    frame.prepare_secondary_marker_push(cnt0_raw, total_marker_limit, marker_stride);
    memory.store32(local_count0_write, frame.esp_off(0x2cu), cnt0_raw);
    const std::uint32_t veh_h2 = memory.load32(arg_veh_handle2_read, frame.ebp_off(8u));
    const std::uint32_t total = frame.call_secondary_markers(secondary_marker_name, veh_h2, get_markers_target);
    const bool has_markers = frame.test_total_gt_zero(total);
    memory.store32(local_idx_zero_write, frame.esp_off(0x10u), 0u);
    memory.store32(local_total_write, frame.esp_off(0x24u), total);
    if (!has_markers) {
        frame.finish(ret_pop_bytes);
        return Outcome::no_markers;
    }

    frame.zero_eax();
    bool any_hit = false;
    do {
        const std::uint32_t rng_p = memory.load32(rng_seed_ptr_read, rng_seed_ptr_global);
        frame.prep_cone_dir_call(rng_p, marker_stride, cone_angle_bits);
        memory.store16(hit_surf_init_write, frame.esp_off(0xd4u), 0xffffu);
        frame.call_cone_dir(cone_dir_target);

        const std::uint16_t cur_i16 = memory.load16(local_idx_cmp_read, frame.esp_off(0x10u));
        const std::uint16_t cnt0_16 = memory.load16(local_count0_cmp_read, frame.esp_off(0x28u));
        std::uint32_t scale_bits{};
        if (frame.is_primary_marker(cur_i16, cnt0_16)) {
            const std::uint32_t obj_p = memory.load32(local_obj_primary_read, frame.esp_off(0x14u));
            scale_bits = memory.load32(obj_primary_scale_read, obj_p + offsetof(VehicleObject, primary_scale_bits));
        } else {
            const std::uint32_t obj_s = memory.load32(local_obj_secondary_read, frame.esp_off(0x14u));
            scale_bits = memory.load32(obj_secondary_scale_read, obj_s + offsetof(VehicleObject, secondary_scale_bits));
        }
        const std::uint32_t r_mul = memory.load32(ray_scale_mul_read, ray_scale_mul_global);
        const std::uint32_t r_bias = memory.load32(ray_scale_bias_read, ray_scale_bias_global);
        frame.compute_ray_length(scale_bits, r_mul, r_bias);

        const std::uint32_t veh_hr = memory.load32(arg_veh_handle_ray_read, frame.ebp_off(8u));
        const std::uint32_t dx = memory.load32(dir_x_read, frame.esp_off(0x18u));
        frame.push_ray_part1(dx);
        memory.store32(ray_x_write, frame.esp_off(0x44u), frame.xmm1_bits());
        const std::uint32_t dy = memory.load32(dir_y_read, frame.esp_off(0x24u));
        frame.push_ray_part2(veh_hr, dy);
        memory.store32(ray_y_write, frame.esp_off(0x50u), frame.xmm1_bits());
        const std::uint32_t dz = memory.load32(dir_z_read, frame.esp_off(0x30u));
        frame.push_ray_part3(dz, raycast_flags);
        memory.store32(ray_z_write, frame.esp_off(0x5cu), frame.xmm1_bits());

        if (frame.call_raycast(raycast_target)) {
            any_hit = true;
            const std::uint32_t hdy = memory.load32(hit_dir_y_read, frame.esp_off(0x1cu));
            const std::uint32_t hdz = memory.load32(hit_dir_z_read, frame.esp_off(0x20u));
            const std::uint32_t hdx = memory.load32(hit_dir_x_read, frame.esp_off(0x18u));
            memory.store32(basis_y_write, frame.esp_off(0x34u), hdy);
            memory.store32(basis_z_write, frame.esp_off(0x38u), hdz);
            (void)memory.load32(up_axis_ptr_read, up_axis_ptr_global);
            frame.set_eax_basis();
            memory.store32(basis_x_write, frame.esp_off(0x30u), hdx);
            frame.call_orient_and_surface(orient_basis_target, surface_frame_target);

            const std::uint32_t one_b = memory.load32(one_float_read, one_float_global);
            const std::uint32_t hit_t = memory.load32(hit_t_read, frame.esp_off(0xacu));
            frame.compute_intensity_and_zero_packet(one_b, hit_t, effect_packet_dwords);
            memory.store32(pkt_f7c_write, frame.esp_off(0x7cu), 0u);
            memory.store32(pkt_f80_write, frame.esp_off(0x80u), 0u);
            memory.store16(pkt_f84_write, frame.esp_off(0x84u), 0u);
            memory.store32(pkt_f78_write, frame.esp_off(0x78u), 0u);
            frame.set_ecx_tint(default_tint_color);
            memory.store32(pkt_fa4_write, frame.esp_off(0xa4u), 0u);
            const std::uint32_t vdef_r = memory.load32(local_veh_def_reload_read, frame.esp_off(0x2cu));
            memory.store32(pkt_f9c_write, frame.esp_off(0x9cu), default_tint_color);
            memory.store32(pkt_fa0_write, frame.esp_off(0xa0u), default_tint_color);
            const std::uint32_t eff_tag2 = memory.load32(ground_effect_tag2_read, vdef_r + offsetof(VehicleDefinition, ground_effect_tag));
            const std::uint32_t surf_ptr = frame.push_effect_packet();
            memory.store16(pkt_f64_write, frame.esp_off(0x64u), 0xffffu);
            memory.store32(pkt_f54_write, frame.esp_off(0x54u), invalid_handle);
            memory.store32(pkt_f5c_write, frame.esp_off(0x5cu), invalid_handle);
            memory.store32(pkt_f58_write, frame.esp_off(0x58u), invalid_handle);
            memory.store16(pkt_f60_write, frame.esp_off(0x60u), 0xffffu);
            memory.store32(pkt_f50_write, frame.esp_off(0x50u), eff_tag2);
            memory.store32(pkt_f6c_write, frame.esp_off(0x6cu), effect_extra_kind);
            memory.store32(pkt_f68_write, frame.esp_off(0x68u), surf_ptr);
            memory.store32(pkt_f4c_write, frame.esp_off(0x4cu), effect_kind_flag);
            memory.store32(pkt_f8c_write, frame.esp_off(0x8cu), frame.xmm0_bits());
            memory.store32(pkt_f90_write, frame.esp_off(0x90u), frame.xmm0_bits());
            frame.call_spawn_effect(spawn_effect_target);
        }

        const std::uint32_t idx_cur = memory.load32(local_idx_inc_read, frame.esp_off(0x10u));
        const std::uint32_t tot_lim = memory.load32(local_total_cmp_read, frame.esp_off(0x24u));
        const std::uint32_t idx_next = frame.inc_eax(idx_cur);
        memory.store32(local_idx_inc_write, frame.esp_off(0x10u), idx_next);
        if (!frame.cmp_more_markers(idx_next, tot_lim)) break;
    } while (true);

    frame.finish(ret_pop_bytes);
    return any_hit ? Outcome::markers_spawned_effect : Outcome::markers_missed_ground;
}

} // namespace vehicle_ground_effect_emit
} // namespace halo2::native_vehicle_ground_effect_emit

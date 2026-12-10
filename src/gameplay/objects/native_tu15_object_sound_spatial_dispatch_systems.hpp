#pragma once
// Pure game logic for object sound spatial dispatch and plane occlusion, 18C1F0.
// Classifies an object sound as simple (0x18C3E0) or spatialized (0x18C130),
// querying sound environment eligibility via 0x1902E0, preparing spatial params
// via 0x18C090, and classifying signed plane distance into 3 occlusion bands
// when the scenario BSP provides an occlusion tag.
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_sound_spatial_dispatch {

inline constexpr std::uint32_t stack_frame_bytes = 0x40u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t sound_env_table_global = 0x4f2c50u;
inline constexpr std::uint32_t spatial_param_a_global = 0x474d08u;
inline constexpr std::uint32_t spatial_param_b_global = 0x474ce8u;
inline constexpr std::uint32_t bsp_globals_ptr_global = 0x4ecc1cu;
inline constexpr std::uint32_t plane_threshold_global = 0x46a18cu;
inline constexpr std::uint32_t plane_zero_global = 0x46a0e8u;
inline constexpr std::uint32_t spatial_ctx_const = 0x44ec54u;
inline constexpr std::uint32_t env_query_target = 0x1902e0u;
inline constexpr std::uint32_t simple_dispatch_target = 0x18c3e0u;
inline constexpr std::uint32_t spatial_prepare_target = 0x18c090u;
inline constexpr std::uint32_t spatial_emit_target = 0x18c130u;
inline constexpr std::uint8_t tag_simple_flag_mask = 0x4u;
inline constexpr std::uint8_t occlusion_applied_flag_mask = 0x2u;
inline constexpr std::uint32_t ret_pop_bytes = 12u;

struct TagInstanceEntry {
    std::uint32_t reserved_00;
    std::uint32_t reserved_04;
    std::uint32_t data_ptr;
    std::uint32_t reserved_0c;
};
static_assert(sizeof(TagInstanceEntry) == 16u);
static_assert(offsetof(TagInstanceEntry, data_ptr) == 0x8u);

struct BspGlobals {
    std::uint8_t reserved_00[0xc0];
    std::uint32_t occlusion_block_count;
    std::uint32_t occlusion_block_ptr;
};
static_assert(offsetof(BspGlobals, occlusion_block_count) == 0xc0u);
static_assert(offsetof(BspGlobals, occlusion_block_ptr) == 0xc4u);

struct OcclusionBlock {
    std::uint8_t reserved_00[0x14];
    std::uint32_t occlusion_tag;
};
static_assert(offsetof(OcclusionBlock, occlusion_tag) == 0x14u);

struct SoundEnvEntry {
    std::uint8_t reserved_00[0x6];
    std::uint8_t active_flag;
    std::uint8_t reserved_07[0x11];
    std::uint32_t normal_x;
    std::uint32_t normal_y;
    std::uint32_t normal_z;
    std::uint8_t reserved_24[0xc];
    std::uint32_t origin_x;
    std::uint32_t origin_y;
    std::uint32_t origin_z;
};
static_assert(offsetof(SoundEnvEntry, active_flag) == 0x6u);
static_assert(offsetof(SoundEnvEntry, normal_x) == 0x18u);
static_assert(offsetof(SoundEnvEntry, origin_x) == 0x30u);
static_assert(offsetof(SoundEnvEntry, origin_y) == 0x34u);
static_assert(offsetof(SoundEnvEntry, origin_z) == 0x38u);

struct OcclusionTable {
    std::uint32_t pos_a;
    std::uint32_t pos_b;
    std::uint32_t mid_a;
    std::uint32_t mid_b;
    std::uint32_t neg_a;
    std::uint32_t neg_b;
};
static_assert(offsetof(OcclusionTable, pos_a) == 0x0u);
static_assert(offsetof(OcclusionTable, mid_a) == 0x8u);
static_assert(offsetof(OcclusionTable, neg_a) == 0x10u);

namespace object_sound_spatial_dispatch {

enum class Access : unsigned {
    arg_object_read,
    local_env_init_write,
    arg_tag_check_read,
    tag_table_check_read,
    tag_data_check_read,
    tag_flags_read,
    local_simple_init_write,
    local_env_reload_read,
    local_simple_check_read,
    env_table_ptr_read,
    env_active_flag_read,
    simple_tag_read,
    simple_scale_read,
    spatial_tag_prep_read,
    spatial_param_a_read,
    spatial_param_b_read,
    local_params_flags_init_write,
    bsp_globals_ptr_read,
    bsp_block_count_read,
    bsp_block_ptr_read,
    occlusion_tag_read,
    occ_tag_table_read,
    occ_tag_data_read,
    plane_origin_y_read,
    plane_origin_z_read,
    normal_x_read,
    local_nx_write,
    normal_y_read,
    normal_z_read,
    local_nx_read,
    local_ny_write,
    local_ny_read,
    local_nz_write,
    local_nz_read,
    plane_origin_x_read,
    sound_pos_y_read,
    sound_pos_z_read,
    sound_pos_x_read,
    local_dist_write,
    local_dist_read,
    plane_threshold_read,
    occ_mid_a_read,
    occ_mid_a_write,
    occ_mid_b_read,
    occ_mid_b_write,
    plane_zero_read,
    occ_pos_a_read,
    occ_pos_a_write,
    occ_pos_b_read,
    occ_neg_a_read,
    occ_neg_a_write,
    occ_neg_b_read,
    occ_tail_b_write,
    local_params_flags_read,
    local_params_flags_write,
    emit_scale_read,
    emit_tag_read,
    emit_object_read,
};

enum class Outcome : unsigned {
    invalid_object_simple,
    tag_flag_simple,
    query_kept_simple,
    env_flag_zero_simple,
    spatial_env_invalid,
    spatial_env_active,
    bsp_empty,
    no_occlusion_tag,
    occlusion_middle,
    occlusion_positive,
    occlusion_negative,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.prologue_before_object_read();
    const std::uint32_t obj_handle = memory.load32(arg_object_read, frame.esp_off(0x4cu));
    const bool obj_invalid = frame.push_edi_and_check_invalid_object(obj_handle);
    memory.store32(local_env_init_write, frame.esp_off(0x10u), invalid_datum);

    bool use_simple_path = false;
    if (obj_invalid) {
        frame.note(Outcome::invalid_object_simple);
        use_simple_path = true;
    } else {
        const std::uint32_t tag_datum = memory.load32(arg_tag_check_read, frame.esp_off(0x54u));
        const std::uint32_t tag_base = memory.load32(tag_table_check_read, tag_instances_global);
        const std::uint32_t tag_off = frame.compute_tag_offset(tag_datum);
        const std::uint32_t tag_data = memory.load32(
            tag_data_check_read, tag_base + tag_off + offsetof(TagInstanceEntry, data_ptr));
        const std::uint8_t tag_flags = memory.load8(tag_flags_read, tag_data);
        const bool skip_query = frame.test_tag_simple_flag(tag_flags);
        memory.store8(local_simple_init_write, frame.esp_off(0xfu), 1u);
        if (!skip_query) {
            frame.call_env_query(obj_handle, env_query_target);
            (void)memory.load32(local_env_reload_read, frame.esp_off(0x10u));
        }

        const std::uint8_t simple_byte = memory.load8(local_simple_check_read, frame.esp_off(0xfu));
        if (frame.is_simple_flag_one(simple_byte)) {
            frame.note(skip_query ? Outcome::tag_flag_simple : Outcome::query_kept_simple);
            use_simple_path = true;
        } else {
            const bool env_invalid = frame.check_env_index_invalid();
            const std::uint32_t env_table = memory.load32(env_table_ptr_read, sound_env_table_global);
            if (env_invalid) {
                frame.note(Outcome::spatial_env_invalid);
            } else {
                const std::uint32_t env_idx_x9 = frame.compute_env_index_x9_edx();
                const std::uint8_t active_flag = memory.load8(
                    env_active_flag_read, env_table + env_idx_x9 * 8u + 0x8eu);
                if (frame.is_env_inactive(active_flag)) {
                    frame.note(Outcome::env_flag_zero_simple);
                    use_simple_path = true;
                } else {
                    frame.note(Outcome::spatial_env_active);
                }
            }
        }
    }

    if (use_simple_path) {
        const std::uint32_t tag_datum = memory.load32(simple_tag_read, frame.esp_off(0x54u));
        const std::uint32_t scale_bits = memory.load32(simple_scale_read, frame.esp_off(0x58u));
        frame.call_simple_dispatch(tag_datum, scale_bits, simple_dispatch_target);
        frame.finish_simple();
        return;
    }

    const std::uint32_t prep_tag = memory.load32(spatial_tag_prep_read, frame.esp_off(0x54u));
    (void)memory.load32(spatial_param_a_read, spatial_param_a_global);
    frame.push_spatial_prepare_args(prep_tag);
    (void)memory.load32(spatial_param_b_read, spatial_param_b_global);
    frame.setup_spatial_prepare_regs();
    memory.store8(local_params_flags_init_write, frame.esp_off(0x2du), 0u);
    frame.call_spatial_prepare(spatial_prepare_target);

    const std::uint32_t bsp_ptr = memory.load32(bsp_globals_ptr_read, bsp_globals_ptr_global);
    const std::uint32_t bsp_cnt = memory.load32(
        bsp_block_count_read, bsp_ptr + offsetof(BspGlobals, occlusion_block_count));
    std::uint32_t occ_block_ptr = 0u;
    if (frame.is_nonzero_dword(bsp_cnt)) {
        occ_block_ptr = memory.load32(bsp_block_ptr_read, bsp_ptr + offsetof(BspGlobals, occlusion_block_ptr));
    } else {
        occ_block_ptr = frame.zero_eax();
        frame.note(Outcome::bsp_empty);
    }

    const std::uint32_t occ_tag = memory.load32(
        occlusion_tag_read, occ_block_ptr + offsetof(OcclusionBlock, occlusion_tag));
    if (frame.is_invalid_datum(occ_tag)) {
        frame.note(Outcome::no_occlusion_tag);
    } else {
        const std::uint32_t tag_base = memory.load32(occ_tag_table_read, tag_instances_global);
        const std::uint32_t occ_off = frame.compute_tag_offset(occ_tag);
        const std::uint32_t occ_table = memory.load32(
            occ_tag_data_read, tag_base + occ_off + offsetof(TagInstanceEntry, data_ptr));

        const std::uint32_t env_idx_x9 = frame.compute_env_index_x9_eax();
        const std::uint32_t env_table = frame.env_table_ptr();
        const std::uint32_t py = memory.load32(plane_origin_y_read, env_table + env_idx_x9 * 8u + 0xbcu);
        frame.set_xmm1(py);
        const std::uint32_t pz = memory.load32(plane_origin_z_read, env_table + env_idx_x9 * 8u + 0xc0u);
        frame.set_xmm0(pz);

        const std::uint32_t env_base = frame.set_env_base_and_normal_ptr(env_table + env_idx_x9 * 8u + 0x88u);
        const std::uint32_t normal_ptr = env_base + offsetof(SoundEnvEntry, normal_x);

        const std::uint32_t nx = memory.load32(normal_x_read, normal_ptr + 0x0u);
        memory.store32(local_nx_write, frame.esp_off(0x14u), nx);
        const std::uint32_t ny = memory.load32(normal_y_read, normal_ptr + 0x4u);
        const std::uint32_t nz = memory.load32(normal_z_read, normal_ptr + 0x8u);
        const std::uint32_t nx_re = memory.load32(local_nx_read, frame.esp_off(0x14u));
        frame.set_xmm4(nx_re);
        memory.store32(local_ny_write, frame.esp_off(0x18u), ny);
        const std::uint32_t ny_re = memory.load32(local_ny_read, frame.esp_off(0x18u));
        frame.mul_xmm1_by_ny(ny_re);
        memory.store32(local_nz_write, frame.esp_off(0x1cu), nz);
        const std::uint32_t nz_re = memory.load32(local_nz_read, frame.esp_off(0x1cu));
        frame.mul_add_plane_z(nz_re);

        const std::uint32_t px = memory.load32(plane_origin_x_read, env_base + offsetof(SoundEnvEntry, origin_x));
        frame.mul_add_plane_x(px);

        const std::uint32_t pos_ptr = frame.sound_pos_ptr();
        const std::uint32_t sy = memory.load32(sound_pos_y_read, pos_ptr + 0x4u);
        frame.mul_sound_y(sy);
        const std::uint32_t sz = memory.load32(sound_pos_z_read, pos_ptr + 0x8u);
        frame.mul_add_sound_z(sz);
        const std::uint32_t sx = memory.load32(sound_pos_x_read, pos_ptr + 0x0u);
        const std::uint32_t dist_bits = frame.finish_signed_distance(sx);

        memory.store32(local_dist_write, frame.esp_off(0x10u), dist_bits);
        const std::uint32_t dist_re = memory.load32(local_dist_read, frame.esp_off(0x10u));
        frame.x87_push_abs(dist_re);
        const std::uint32_t thresh_bits = memory.load32(plane_threshold_read, plane_threshold_global);
        if (!frame.x87_threshold_lt_abs_dist(thresh_bits)) {
            const std::uint32_t mid_a = memory.load32(occ_mid_a_read, occ_table + offsetof(OcclusionTable, mid_a));
            memory.store32(occ_mid_a_write, frame.esp_off(0x40u), mid_a);
            const std::uint32_t mid_b = memory.load32(occ_mid_b_read, occ_table + offsetof(OcclusionTable, mid_b));
            memory.store32(occ_mid_b_write, frame.esp_off(0x44u), mid_b);
            frame.note(Outcome::occlusion_middle);
        } else {
            const std::uint32_t zero_bits = memory.load32(plane_zero_read, plane_zero_global);
            std::uint32_t tail_b = 0u;
            if (frame.dist_gt_zero(zero_bits)) {
                const std::uint32_t pos_a = memory.load32(occ_pos_a_read, occ_table + offsetof(OcclusionTable, pos_a));
                memory.store32(occ_pos_a_write, frame.esp_off(0x40u), pos_a);
                tail_b = memory.load32(occ_pos_b_read, occ_table + offsetof(OcclusionTable, pos_b));
                frame.note(Outcome::occlusion_positive);
            } else {
                const std::uint32_t neg_a = memory.load32(occ_neg_a_read, occ_table + offsetof(OcclusionTable, neg_a));
                memory.store32(occ_neg_a_write, frame.esp_off(0x40u), neg_a);
                tail_b = memory.load32(occ_neg_b_read, occ_table + offsetof(OcclusionTable, neg_b));
                frame.note(Outcome::occlusion_negative);
            }
            memory.store32(occ_tail_b_write, frame.esp_off(0x44u), tail_b);
        }

        const std::uint8_t cur_flags = memory.load8(local_params_flags_read, frame.esp_off(0x25u));
        const std::uint8_t new_flags = frame.or_occlusion_flag(cur_flags);
        memory.store8(local_params_flags_write, frame.esp_off(0x25u), new_flags);
    }

    const std::uint32_t emit_scale = memory.load32(emit_scale_read, frame.esp_off(0x58u));
    const std::uint32_t emit_tag = memory.load32(emit_tag_read, frame.esp_off(0x54u));
    (void)memory.load32(emit_object_read, frame.esp_off(0x50u));
    frame.call_spatial_emit(emit_scale, emit_tag, spatial_emit_target);
    frame.finish_spatial();
}

} // namespace object_sound_spatial_dispatch
} // namespace halo2::native_object_sound_spatial_dispatch

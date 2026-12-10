#pragma once
// Native TU1.5 cloth attachment sync and teleport offset (11A160).
// Pure logic: resolves the cloth instance, tag definition, and parent object;
// if parent displacement exceeds the squared threshold (0x46A8B8), shifts all
// cloth vertex current and previous positions; queries parent linear velocity
// (0xBC200) and stores its magnitude; updates each bound attachment vertex
// from its live marker transform (0xBAD60) and marks it pinned in the bitset.
#include <cstddef>
#include <cstdint>

namespace halo2::native_cloth_attachment_sync {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t cloth_table_global = 0x4ecc08u;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t teleport_dist_sq_global = 0x46a8b8u;

inline constexpr std::uint32_t object_velocity_target = 0xbc200u;
inline constexpr std::uint32_t get_markers_target = 0xbad60u;

inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t cloth_stride = 0x1258u;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t inst_vertex_stride = 0x24u;
inline constexpr std::uint32_t max_markers = 6u;
inline constexpr std::uint32_t marker_transform_bytes = 0x70u;
inline constexpr std::uint32_t attach_entry_stride = 6u;
inline constexpr std::uint32_t frame_bytes = 0x2bcu;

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

struct ParentObject {
    std::uint8_t reserved[0x30];
    std::uint32_t pos_x_bits;
    std::uint32_t pos_y_bits;
    std::uint32_t pos_z_bits;
};
static_assert(offsetof(ParentObject, pos_x_bits) == 0x30u);

struct ClothDefinition {
    std::uint32_t flags;
    std::uint32_t marker_name;
    std::uint8_t reserved[0x44];
    std::int32_t vertex_count;
};
static_assert(offsetof(ClothDefinition, marker_name) == 0x4u);
static_assert(offsetof(ClothDefinition, vertex_count) == 0x4cu);

struct ClothInstance {
    std::uint32_t header_word;
    std::uint32_t tag_datum;
    std::uint32_t object_handle;
    std::uint32_t pad0;
    std::uint32_t last_origin[3];
    std::uint32_t speed_bits;
    std::uint32_t first_vertex_pos[3];
    std::uint8_t reserved[0x11f4];
    std::uint32_t pinned_bitset[4];
    std::uint8_t attachments[36];
    std::int16_t attachment_count;
};
static_assert(offsetof(ClothInstance, last_origin) == 0x10u);
static_assert(offsetof(ClothInstance, speed_bits) == 0x1cu);
static_assert(offsetof(ClothInstance, first_vertex_pos) == 0x20u);
static_assert(offsetof(ClothInstance, pinned_bitset) == 0x1220u);
static_assert(offsetof(ClothInstance, attachments) == 0x1230u);
static_assert(offsetof(ClothInstance, attachment_count) == 0x1254u);

namespace cloth_attachment_sync {

enum class Access : unsigned {
    tag_instances_read,
    cloth_table_read,
    cloth_data_read,
    cloth_tag_read,
    cloth_obj_read,
    last_orig_z_read, last_orig_y_read, last_orig_x_read,
    cloth_def_read,
    object_table_read, object_data_read, object_ptr_read,
    obj_pos_x_read, obj_pos_y_read, obj_pos_z_read,
    local_pos_z_write, local_pos_z_reload_read,
    local_pos_y_write, local_pos_y_reload_read,
    local_pos_x_write, local_pos_x_reload_read,
    teleport_thresh_read,
    vertex_count_shift_read,
    last_orig_x_sub_read, last_orig_y_sub_read, last_orig_z_sub_read,
    shift_vx_read, shift_vx_write,
    shift_vy_read, shift_vy_write,
    shift_vz_read, shift_vz_write,
    shift_copy_x_read, shift_prev_x_write,
    shift_copy_y_read, shift_prev_y_write,
    shift_copy_z_read, shift_prev_z_write,
    vertex_count_loop_read,
    cloth_obj_vel_read,
    vel_z_read1, attach_count_cmp_read, vel_z_read2,
    vel_y_read1, local_pos_y_store_read, vel_y_read2,
    local_pos_z_store_read,
    last_orig_x_write, last_orig_y_write, last_orig_z_write,
    vel_x_read1, local_idx_zero_write, vel_x_read2,
    cloth_speed_write,
    def_marker_name_read, cloth_obj_mark_read,
    attach_marker_idx_read, attach_vert_idx_read,
    marker_pos_x_read, vert_pos_x_write,
    marker_pos_y_read, vert_pos_y_write,
    marker_pos_z_read, vert_pos_z_write,
    attach_vert_idx2_read,
    pinned_word_read, pinned_word_write,
    local_idx_read, attach_count_loop_read, local_idx_write,
};

enum class Outcome : unsigned {
    no_shift_no_attachments,
    no_shift_with_attachments,
    shifted_no_attachments,
    shifted_with_attachments,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.alloc_frame(frame_bytes);
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    frame.push_ebx_ebp_esi_save_handle();
    const std::uint32_t ctbl = memory.load32(cloth_table_read, cloth_table_global);
    const std::uint32_t cdata = memory.load32(cloth_data_read, ctbl + offsetof(ClothTable, data_ptr));
    const std::uint32_t coff = frame.compute_cloth_offset(handle_index_mask, cloth_stride);
    const std::uint32_t ctag = memory.load32(cloth_tag_read, cdata + coff + offsetof(ClothInstance, tag_datum));
    const std::uint32_t obj_h = memory.load32(cloth_obj_read, cdata + coff + offsetof(ClothInstance, object_handle));
    const std::uint32_t loz = memory.load32(last_orig_z_read, cdata + coff + offsetof(ClothInstance, last_origin) + 8u);
    const std::uint32_t loy = memory.load32(last_orig_y_read, cdata + coff + offsetof(ClothInstance, last_origin) + 4u);
    const std::uint32_t inst = frame.finish_inst_and_load_loyz(coff, cdata, loz, loy);
    const std::uint32_t lox = memory.load32(last_orig_x_read, inst + offsetof(ClothInstance, last_origin) + 0u);
    const std::uint32_t toff = frame.set_lox_and_tag_off(lox, ctag, handle_index_mask, tag_entry_shift);
    const std::uint32_t cdef = memory.load32(cloth_def_read, tags + toff + offsetof(TagInstance, definition_ptr));
    const std::uint32_t otbl = memory.load32(object_table_read, object_header_table_global);
    const std::uint32_t odata = memory.load32(object_data_read, otbl + offsetof(ObjectHeaderTable, data_ptr));
    const std::uint32_t ooff = frame.compute_obj_off(obj_h, handle_index_mask);
    const std::uint32_t obj = memory.load32(object_ptr_read, odata + ooff + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t pos_ptr = frame.add_obj_pos_and_push_edi(obj, offsetof(ParentObject, pos_x_bits));

    const std::uint32_t px = memory.load32(obj_pos_x_read, pos_ptr + 0u);
    const std::uint32_t py = memory.load32(obj_pos_y_read, pos_ptr + 4u);
    const std::uint32_t pz = memory.load32(obj_pos_z_read, pos_ptr + 8u);
    memory.store32(local_pos_z_write, frame.esp_off(0x1cu), pz);
    const std::uint32_t pz_r = memory.load32(local_pos_z_reload_read, frame.esp_off(0x1cu));
    frame.accum_dz_sq(pz_r);
    memory.store32(local_pos_y_write, frame.esp_off(0x18u), py);
    const std::uint32_t py_r = memory.load32(local_pos_y_reload_read, frame.esp_off(0x18u));
    frame.accum_dy_prep(py_r);
    memory.store32(local_pos_x_write, frame.esp_off(0x14u), px);
    const std::uint32_t px_r = memory.load32(local_pos_x_reload_read, frame.esp_off(0x14u));
    const std::uint32_t thresh = memory.load32(teleport_thresh_read, teleport_dist_sq_global);

    bool did_shift = false;
    if (frame.finish_disp_sq_and_exceeds(px_r, thresh)) {
        const std::uint32_t vcnt = memory.load32(vertex_count_shift_read, cdef + offsetof(ClothDefinition, vertex_count));
        const std::uint32_t sx = memory.load32(last_orig_x_sub_read, inst + offsetof(ClothInstance, last_origin) + 0u);
        const std::uint32_t sy = memory.load32(last_orig_y_sub_read, inst + offsetof(ClothInstance, last_origin) + 4u);
        const std::uint32_t sz = memory.load32(last_orig_z_sub_read, inst + offsetof(ClothInstance, last_origin) + 8u);
        if (frame.compute_shift_delta_and_has_verts(vcnt, sx, sy, sz)) {
            did_shift = true;
            frame.init_shift_cursor(inst + offsetof(ClothInstance, first_vertex_pos) + 8u);
            do {
                const std::uint32_t cur = frame.eax_val();
                const std::uint32_t vx = memory.load32(shift_vx_read, cur - 8u);
                frame.add_dx(vx);
                memory.store32(shift_vx_write, cur - 8u, frame.xmm0_bits());
                const std::uint32_t vy = memory.load32(shift_vy_read, cur - 4u);
                frame.add_dy(vy);
                memory.store32(shift_vy_write, cur - 4u, frame.xmm0_bits());
                const std::uint32_t vz = memory.load32(shift_vz_read, cur + 0u);
                frame.add_dz(vz);
                memory.store32(shift_vz_write, cur + 0u, frame.xmm0_bits());

                const std::uint32_t cx = memory.load32(shift_copy_x_read, cur - 8u);
                const std::uint32_t prev = frame.set_edx_prev(cur + 4u);
                memory.store32(shift_prev_x_write, prev + 0u, cx);
                const std::uint32_t cy = memory.load32(shift_copy_y_read, cur - 4u);
                memory.store32(shift_prev_y_write, prev + 4u, cy);
                const std::uint32_t cz = memory.load32(shift_copy_z_read, cur + 0u);
                memory.store32(shift_prev_z_write, prev + 8u, cz);

                const std::uint32_t lim = memory.load32(vertex_count_loop_read, cdef + offsetof(ClothDefinition, vertex_count));
                if (!frame.advance_shift_loop(lim, inst_vertex_stride)) break;
            } while (true);
        }
    }

    const std::uint32_t obj_h2 = memory.load32(cloth_obj_vel_read, inst + offsetof(ClothInstance, object_handle));
    frame.call_object_velocity(obj_h2, object_velocity_target);

    const std::uint32_t vz1 = memory.load32(vel_z_read1, frame.esp_off(0x28u));
    frame.x87_push_f32(vz1);
    const std::uint16_t acnt = memory.load16(attach_count_cmp_read, inst + offsetof(ClothInstance, attachment_count));
    const bool has_attach = frame.cmp_attach_gt_zero(acnt);
    const std::uint32_t vz2 = memory.load32(vel_z_read2, frame.esp_off(0x28u));
    frame.x87_mul_f32(vz2);
    const std::uint32_t vy1 = memory.load32(vel_y_read1, frame.esp_off(0x24u));
    frame.x87_push_f32(vy1);
    const std::uint32_t py_s = memory.load32(local_pos_y_store_read, frame.esp_off(0x18u));
    const std::uint32_t vy2 = memory.load32(vel_y_read2, frame.esp_off(0x24u));
    frame.x87_mul_f32(vy2);
    const std::uint32_t pz_s = memory.load32(local_pos_z_store_read, frame.esp_off(0x1cu));
    memory.store32(last_orig_x_write, inst + offsetof(ClothInstance, last_origin) + 0u, frame.edi_val());
    memory.store32(last_orig_y_write, inst + offsetof(ClothInstance, last_origin) + 4u, py_s);
    frame.x87_addp();
    memory.store32(last_orig_z_write, inst + offsetof(ClothInstance, last_origin) + 8u, pz_s);
    const std::uint32_t vx1 = memory.load32(vel_x_read1, frame.esp_off(0x20u));
    frame.x87_push_f32(vx1);
    memory.store32(local_idx_zero_write, frame.esp_off(0x10u), 0u);
    const std::uint32_t vx2 = memory.load32(vel_x_read2, frame.esp_off(0x20u));
    const std::uint32_t spd = frame.x87_finish_speed(vx2);
    memory.store32(cloth_speed_write, inst + offsetof(ClothInstance, speed_bits), spd);

    if (has_attach) {
        frame.init_attach_cursor(inst + offsetof(ClothInstance, attachments));
        do {
            const std::uint32_t mname = memory.load32(def_marker_name_read, cdef + offsetof(ClothDefinition, marker_name));
            const std::uint32_t obj_h3 = memory.load32(cloth_obj_mark_read, inst + offsetof(ClothInstance, object_handle));
            if (frame.call_get_markers_gt_zero(max_markers, mname, obj_h3, get_markers_target)) {
                const std::uint32_t att_cur = frame.edi_val();
                const std::uint16_t midx = memory.load16(attach_marker_idx_read, att_cur + 2u);
                const std::uint16_t vidx = memory.load16(attach_vert_idx_read, att_cur + 0u);
                const auto [m_pos_ptr, v_pos_ptr] = frame.compute_marker_and_vert_ptrs(midx, vidx, marker_transform_bytes, inst + offsetof(ClothInstance, first_vertex_pos));
                const std::uint32_t mx = memory.load32(marker_pos_x_read, m_pos_ptr + 0u);
                memory.store32(vert_pos_x_write, v_pos_ptr + 0u, mx);
                const std::uint32_t my = memory.load32(marker_pos_y_read, m_pos_ptr + 4u);
                memory.store32(vert_pos_y_write, v_pos_ptr + 4u, my);
                const std::uint32_t mz = memory.load32(marker_pos_z_read, m_pos_ptr + 8u);
                memory.store32(vert_pos_z_write, v_pos_ptr + 8u, mz);

                const std::uint16_t vidx2 = memory.load16(attach_vert_idx2_read, att_cur + 0u);
                const std::uint32_t pw_addr = frame.compute_pin_word_addr(vidx2, inst + offsetof(ClothInstance, pinned_bitset));
                const std::uint32_t pw = memory.load32(pinned_word_read, pw_addr);
                const std::uint32_t pw_set = frame.or_pin_bit(pw);
                memory.store32(pinned_word_write, pw_addr, pw_set);
            }
            const std::uint32_t cur_i = memory.load32(local_idx_read, frame.esp_off(0x10u));
            const std::uint16_t lim_a = memory.load16(attach_count_loop_read, inst + offsetof(ClothInstance, attachment_count));
            const auto [next_i, more_a] = frame.advance_attach_loop(cur_i, lim_a, attach_entry_stride);
            memory.store32(local_idx_write, frame.esp_off(0x10u), next_i);
            if (!more_a) break;
        } while (true);
    }

    frame.finish(frame_bytes);
    if (did_shift)
        return has_attach ? Outcome::shifted_with_attachments : Outcome::shifted_no_attachments;
    return has_attach ? Outcome::no_shift_with_attachments : Outcome::no_shift_no_attachments;
}

} // namespace cloth_attachment_sync
} // namespace halo2::native_cloth_attachment_sync

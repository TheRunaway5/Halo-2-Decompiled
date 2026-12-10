#pragma once
// Native TU1.5 cloth instance initializer and warm-up relaxer (119AC0).
// Pure logic: resolves the cloth instance and tag definition, binds attachment
// markers (119880), offsets rest-pose vertices by parent object position and
// clears pinned vertex bits, and runs 5 relaxation steps (119E70).
#include <cstddef>
#include <cstdint>

namespace halo2::native_cloth_instance_init {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t cloth_table_global = 0x4ecc08u;
inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;

inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t cloth_stride = 0x1258u;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t def_vertex_stride = 0x14u;
inline constexpr std::uint32_t inst_vertex_stride = 0x24u;
inline constexpr std::uint32_t warmup_relax_passes = 5u;
inline constexpr std::uint32_t frame_bytes = 0x14u;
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
    std::uint8_t reserved[0x4c];
    std::int32_t vertex_count;
    std::uint32_t vertices_ptr;
};
static_assert(offsetof(ClothDefinition, vertex_count) == 0x4cu);
static_assert(offsetof(ClothDefinition, vertices_ptr) == 0x50u);

struct ClothInstance {
    std::uint32_t header_word;
    std::uint32_t tag_datum;
    std::uint8_t reserved[0x18];
    std::uint32_t first_vertex_pos[3];
    std::uint8_t reserved2[0x11f4];
    std::uint32_t pinned_bitset[4];
};
static_assert(offsetof(ClothInstance, tag_datum) == 0x4u);
static_assert(offsetof(ClothInstance, first_vertex_pos) == 0x20u);
static_assert(offsetof(ClothInstance, pinned_bitset) == 0x1220u);

namespace cloth_instance_init {

enum class Access : unsigned {
    tag_instances_read,
    arg_cloth_handle_read,
    cloth_table_read,
    cloth_data_read,
    cloth_tag_read,
    cloth_def_read,
    local_ok_write,
    object_table_read,
    object_data_read,
    object_ptr_read,
    obj_pos_x_read, local_pos_x_write,
    obj_pos_y_read, obj_pos_z_read, local_pos_z_write,
    vertex_count_read, local_pos_y_write,
    local_pos_z_xmm0_read, local_pos_y_xmm1_read, local_pos_x_xmm2_read,
    local_voff_init_write,
    def_verts_ptr_read, local_voff_read,
    def_vx_read, dst_vx_write,
    def_vy_read, dst_vy_write,
    def_vz_read, dst_vz_write,
    pinned_word_read, local_voff_reload_read, pinned_word_write,
    vertex_count_loop_read, local_voff_write,
    arg_cloth_handle_reload_read,
    local_ok_reload_read,
};

enum class Outcome : unsigned {
    attachments_failed,
    empty_vertices_relaxed,
    initialized_and_relaxed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.alloc_frame(frame_bytes);
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    frame.push_ebx();
    const std::uint32_t ch = memory.load32(arg_cloth_handle_read, frame.esp_off(0x1cu));
    frame.push_ebp_esi_edi();
    const std::uint32_t coff = frame.compute_cloth_offset_and_save_obj(ch, handle_index_mask, cloth_stride);
    const std::uint32_t ctbl = memory.load32(cloth_table_read, cloth_table_global);
    const std::uint32_t cdata = memory.load32(cloth_data_read, ctbl + offsetof(ClothTable, data_ptr));
    const std::uint32_t inst = frame.finish_inst_ptr(coff, cdata);
    const std::uint32_t ctag = memory.load32(cloth_tag_read, inst + offsetof(ClothInstance, tag_datum));
    const std::uint32_t toff = frame.compute_tag_off(ctag, handle_index_mask, tag_entry_shift);
    const std::uint32_t cdef = memory.load32(cloth_def_read, tags + toff + offsetof(TagInstance, definition_ptr));

    const std::uint8_t ok_byte = frame.call_bind_attachments(ch);
    const bool ok = frame.cmp_ok_nonzero(ok_byte);
    memory.store8(local_ok_write, frame.esp_off(0x13u), ok_byte);
    if (!ok) {
        frame.finish(frame_bytes, ret_pop_bytes);
        return Outcome::attachments_failed;
    }

    const std::uint32_t otbl = memory.load32(object_table_read, object_header_table_global);
    const std::uint32_t odata = memory.load32(object_data_read, otbl + offsetof(ObjectHeaderTable, data_ptr));
    const std::uint32_t ooff = frame.compute_obj_off(handle_index_mask);
    const std::uint32_t obj = memory.load32(object_ptr_read, odata + ooff + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t pos_ptr = frame.add_obj_pos_offset(obj, offsetof(ParentObject, pos_x_bits));
    const std::uint32_t ox = memory.load32(obj_pos_x_read, pos_ptr + 0u);
    memory.store32(local_pos_x_write, frame.esp_off(0x18u), ox);
    const std::uint32_t oy = memory.load32(obj_pos_y_read, pos_ptr + 4u);
    const std::uint32_t oz = memory.load32(obj_pos_z_read, pos_ptr + 8u);
    memory.store32(local_pos_z_write, frame.esp_off(0x20u), oz);
    const std::uint32_t vcnt = memory.load32(vertex_count_read, cdef + offsetof(ClothDefinition, vertex_count));
    const bool has_verts = frame.cmp_vcnt_gt_zero(vcnt);
    memory.store32(local_pos_y_write, frame.esp_off(0x1cu), oy);

    if (has_verts) {
        const std::uint32_t lz = memory.load32(local_pos_z_xmm0_read, frame.esp_off(0x20u));
        const std::uint32_t ly = memory.load32(local_pos_y_xmm1_read, frame.esp_off(0x1cu));
        const std::uint32_t lx = memory.load32(local_pos_x_xmm2_read, frame.esp_off(0x18u));
        frame.load_origin_xmms(lz, ly, lx);
        memory.store32(local_voff_init_write, frame.esp_off(0x14u), 0u);
        frame.init_vert_cursor(inst + offsetof(ClothInstance, first_vertex_pos) + 8u);
        do {
            const std::uint32_t vbase = memory.load32(def_verts_ptr_read, cdef + offsetof(ClothDefinition, vertices_ptr));
            const std::uint32_t voff = memory.load32(local_voff_read, frame.esp_off(0x14u));
            const std::uint32_t vx = memory.load32(def_vx_read, vbase + voff);
            const std::uint32_t src = frame.add_vbase_and_x(vbase, voff, vx);
            memory.store32(dst_vx_write, frame.esi_val() - 8u, frame.xmm3_bits());
            const std::uint32_t vy = memory.load32(def_vy_read, src + 4u);
            frame.add_y(vy);
            memory.store32(dst_vy_write, frame.esi_val() - 4u, frame.xmm3_bits());
            const std::uint32_t vz = memory.load32(def_vz_read, src + 8u);
            const std::uint32_t bit_word_addr = frame.add_z_and_pin_mask(inst + offsetof(ClothInstance, pinned_bitset), vz);
            memory.store32(dst_vz_write, frame.esi_val(), frame.xmm3_bits());
            const std::uint32_t pw = memory.load32(pinned_word_read, bit_word_addr);
            const std::uint32_t cleared = frame.clear_pin_bit(pw);
            const std::uint32_t voff_r = memory.load32(local_voff_reload_read, frame.esp_off(0x14u));
            memory.store32(pinned_word_write, bit_word_addr, cleared);
            const std::uint32_t lim = memory.load32(vertex_count_loop_read, cdef + offsetof(ClothDefinition, vertex_count));
            const auto [next_voff, more] = frame.advance_vert_loop(voff_r, lim, def_vertex_stride, inst_vertex_stride);
            memory.store32(local_voff_write, frame.esp_off(0x14u), next_voff);
            if (!more) break;
        } while (true);
        (void)memory.load32(arg_cloth_handle_reload_read, frame.esp_off(0x28u));
    }

    frame.run_relax_passes(warmup_relax_passes);
    (void)memory.load8(local_ok_reload_read, frame.esp_off(0x13u));
    frame.finish(frame_bytes, ret_pop_bytes);
    return has_verts ? Outcome::initialized_and_relaxed : Outcome::empty_vertices_relaxed;
}

} // namespace cloth_instance_init
} // namespace halo2::native_cloth_instance_init

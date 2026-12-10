#pragma once
// Native TU1.5 cloth vertex state reset (11AB10).
// Pure logic: resolves the cloth instance and tag definition, copies rest-pose
// vertex positions into both current and previous position slots, resets each
// vertex normal from 0x474D0C, resets cloth last_origin from 0x474CE8, and
// invokes attachment sync (11A160).
#include <cstddef>
#include <cstdint>

namespace halo2::native_cloth_state_reset {

inline constexpr std::uint32_t cloth_table_global = 0x4ecc08u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t default_normal_ptr_global = 0x474d0cu;
inline constexpr std::uint32_t default_origin_ptr_global = 0x474ce8u;

inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t cloth_stride = 0x1258u;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t def_vertex_stride = 0x14u;
inline constexpr std::uint32_t inst_vertex_stride = 0x24u;
inline constexpr std::uint32_t frame_bytes = 0x8u;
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
    std::uint8_t reserved[0x4c];
    std::int32_t vertex_count;
    std::uint32_t vertices_ptr;
};
static_assert(offsetof(ClothDefinition, vertex_count) == 0x4cu);
static_assert(offsetof(ClothDefinition, vertices_ptr) == 0x50u);

struct ClothInstance {
    std::uint32_t header_word;
    std::uint32_t tag_datum;
    std::uint32_t object_handle;
    std::uint32_t speed_bits;
    std::uint32_t last_origin[3];
    std::uint32_t pad;
    std::uint32_t first_vertex_pos[3];
    std::uint32_t first_vertex_prev[3];
    std::uint32_t first_vertex_norm[3];
};
static_assert(offsetof(ClothInstance, tag_datum) == 0x4u);
static_assert(offsetof(ClothInstance, last_origin) == 0x10u);
static_assert(offsetof(ClothInstance, first_vertex_pos) == 0x20u);
static_assert(offsetof(ClothInstance, first_vertex_prev) == 0x2cu);
static_assert(offsetof(ClothInstance, first_vertex_norm) == 0x38u);

namespace cloth_state_reset {

enum class Access : unsigned {
    cloth_table_read,
    tag_instances_read,
    cloth_data_read,
    arg_cloth_handle_read,
    cloth_tag_read,
    cloth_def_read,
    vertex_count_read,
    local_idx_init_write,
    local_off_init_write,
    def_verts_ptr_read,
    local_off_read,
    src_x0_read, dst_pos_x_write,
    src_y0_read, dst_pos_y_write,
    src_z0_read, dst_pos_z_write,
    src_x1_read, dst_prev_x_write,
    src_y1_read, dst_prev_y_write,
    src_z1_read, dst_prev_z_write,
    default_norm_ptr_read,
    norm_x_read, dst_norm_x_write,
    norm_y_read, dst_norm_y_write,
    norm_z_read, local_off_reload_read, dst_norm_z_write,
    local_idx_reload_read,
    vertex_count_loop_read,
    local_idx_write,
    local_off_write,
    default_orig_ptr_read,
    orig_x_read, dst_orig_x_write,
    orig_y_read, dst_orig_y_write,
    orig_z_read, arg_cloth_handle_sync_read, dst_orig_z_write,
};

enum class Outcome : unsigned {
    empty_vertices,
    reset_vertices,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.alloc_frame(frame_bytes);
    const std::uint32_t ctbl = memory.load32(cloth_table_read, cloth_table_global);
    const std::uint32_t tags = memory.load32(tag_instances_read, tag_instances_global);
    frame.push_ebx();
    const std::uint32_t cdata = memory.load32(cloth_data_read, ctbl + offsetof(ClothTable, data_ptr));
    frame.push_esi_edi();
    const std::uint32_t ch = memory.load32(arg_cloth_handle_read, frame.esp_off(0x18u));
    const std::uint32_t coff = frame.compute_cloth_offset(ch, handle_index_mask, cloth_stride);
    const std::uint32_t ctag = memory.load32(cloth_tag_read, cdata + coff + offsetof(ClothInstance, tag_datum));
    const std::uint32_t inst = frame.finish_inst_and_tag_off(coff, cdata, ctag, handle_index_mask, tag_entry_shift);
    const std::uint32_t cdef = memory.load32(cloth_def_read, tags + frame.ecx_val() + offsetof(TagInstance, definition_ptr));
    const std::uint32_t vcnt = memory.load32(vertex_count_read, cdef + offsetof(ClothDefinition, vertex_count));
    const bool has_verts = frame.zero_eax_and_cmp_gt_zero(vcnt);
    memory.store32(local_idx_init_write, frame.esp_off(0x10u), 0u);

    if (has_verts) {
        memory.store32(local_off_init_write, frame.esp_off(0xcu), 0u);
        frame.init_loop_norm_ptr_and_push_ebp(inst + offsetof(ClothInstance, first_vertex_norm));
        do {
            const std::uint32_t vbase = memory.load32(def_verts_ptr_read, cdef + offsetof(ClothDefinition, vertices_ptr));
            const std::uint32_t voff = memory.load32(local_off_read, frame.esp_off(0x10u));
            const std::uint32_t src = frame.add_vbase_voff(vbase, voff);
            const std::uint32_t nptr = frame.edx_val();

            const std::uint32_t x0 = memory.load32(src_x0_read, src + 0u);
            frame.set_eax(nptr - 0x18u);
            memory.store32(dst_pos_x_write, nptr - 0x18u, x0);
            const std::uint32_t y0 = memory.load32(src_y0_read, src + 4u);
            memory.store32(dst_pos_y_write, nptr - 0x14u, y0);
            const std::uint32_t z0 = memory.load32(src_z0_read, src + 8u);
            memory.store32(dst_pos_z_write, nptr - 0x10u, z0);

            const std::uint32_t x1 = memory.load32(src_x1_read, src + 0u);
            frame.set_eax(nptr - 0xcu);
            memory.store32(dst_prev_x_write, nptr - 0xcu, x1);
            const std::uint32_t y1 = memory.load32(src_y1_read, src + 4u);
            memory.store32(dst_prev_y_write, nptr - 8u, y1);
            const std::uint32_t z1 = memory.load32(src_z1_read, src + 8u);
            memory.store32(dst_prev_z_write, nptr - 4u, z1);

            const std::uint32_t dnorm = memory.load32(default_norm_ptr_read, default_normal_ptr_global);
            const std::uint32_t nx = memory.load32(norm_x_read, dnorm + 0u);
            frame.set_ecx(nptr);
            memory.store32(dst_norm_x_write, nptr + 0u, nx);
            const std::uint32_t ny = memory.load32(norm_y_read, dnorm + 4u);
            memory.store32(dst_norm_y_write, nptr + 4u, ny);
            const std::uint32_t nz = memory.load32(norm_z_read, dnorm + 8u);
            const std::uint32_t voff_r = memory.load32(local_off_reload_read, frame.esp_off(0x10u));
            memory.store32(dst_norm_z_write, nptr + 8u, nz);

            const std::uint32_t cur_i = memory.load32(local_idx_reload_read, frame.esp_off(0x14u));
            const std::uint32_t lim = memory.load32(vertex_count_loop_read, cdef + offsetof(ClothDefinition, vertex_count));
            const auto [next_i, next_off, more] = frame.advance_vertex_loop(cur_i, voff_r, lim, def_vertex_stride, inst_vertex_stride);
            memory.store32(local_idx_write, frame.esp_off(0x14u), next_i);
            memory.store32(local_off_write, frame.esp_off(0x10u), next_off);
            if (!more) break;
        } while (true);
        frame.pop_ebp();
    }

    const std::uint32_t dorig = memory.load32(default_orig_ptr_read, default_origin_ptr_global);
    const std::uint32_t ox = memory.load32(orig_x_read, dorig + 0u);
    const std::uint32_t orig_dst = frame.advance_edi_origin(inst, offsetof(ClothInstance, last_origin));
    memory.store32(dst_orig_x_write, orig_dst + 0u, ox);
    const std::uint32_t oy = memory.load32(orig_y_read, dorig + 4u);
    memory.store32(dst_orig_y_write, orig_dst + 4u, oy);
    const std::uint32_t oz = memory.load32(orig_z_read, dorig + 8u);
    (void)memory.load32(arg_cloth_handle_sync_read, frame.esp_off(0x18u));
    memory.store32(dst_orig_z_write, orig_dst + 8u, oz);
    frame.call_sync();
    frame.finish(frame_bytes, ret_pop_bytes);
    return has_verts ? Outcome::reset_vertices : Outcome::empty_vertices;
}

} // namespace cloth_state_reset
} // namespace halo2::native_cloth_state_reset

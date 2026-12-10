#pragma once
// Native TU1.5 point-vs-convex-prism containment test (24F090).
// Pure logic: evaluates signed height above the prism base plane, projects the
// point onto the base plane, maps 3D coordinates to 2D via the axis lookup
// table at 0x44AC8C/0x44AC8E, verifies non-negative 2D edge cross products,
// and outputs the top contact plane and penetration depth.
#include <cstddef>
#include <cstdint>

namespace halo2::native_point_in_prism_test {

inline constexpr std::uint32_t proj_u_axis_table_global = 0x44ac8cu;
inline constexpr std::uint32_t proj_v_axis_table_global = 0x44ac8eu;
inline constexpr std::uint32_t frame_bytes = 0xcu;
inline constexpr std::uint32_t ret_pop_bytes = 8u;

struct Vec3 {
    std::uint32_t x_bits;
    std::uint32_t y_bits;
    std::uint32_t z_bits;
};
static_assert(offsetof(Vec3, x_bits) == 0x0u);
static_assert(offsetof(Vec3, y_bits) == 0x4u);
static_assert(offsetof(Vec3, z_bits) == 0x8u);

struct Plane3 {
    std::uint32_t nx_bits;
    std::uint32_t ny_bits;
    std::uint32_t nz_bits;
    std::uint32_t d_bits;
};
static_assert(offsetof(Plane3, d_bits) == 0xcu);

struct PrismShape {
    std::uint8_t reserved[0x10];
    Vec3 normal;
    std::uint32_t plane_d_bits;
    std::uint32_t height_bits;
    std::int16_t proj_axis;
    std::uint8_t mirror_flag;
    std::uint8_t pad;
    std::int32_t vertex_count;
    std::uint32_t vertices_start;
};
static_assert(offsetof(PrismShape, normal) == 0x10u);
static_assert(offsetof(PrismShape, plane_d_bits) == 0x1cu);
static_assert(offsetof(PrismShape, height_bits) == 0x20u);
static_assert(offsetof(PrismShape, proj_axis) == 0x24u);
static_assert(offsetof(PrismShape, mirror_flag) == 0x26u);
static_assert(offsetof(PrismShape, vertex_count) == 0x28u);
static_assert(offsetof(PrismShape, vertices_start) == 0x2cu);

namespace point_in_prism_test {

enum class Access : unsigned {
    prism_ny_read, pt_y_read,
    prism_nz_read, pt_z_read,
    prism_nx_read, pt_x_read,
    prism_d_read,
    arg_out_plane_read,
    prism_height_read,
    prism_proj_axis_read,
    prism_nx_proj_read, pt_x_proj_read, local_proj_x_write,
    prism_ny_proj_read, pt_y_proj_read, local_proj_y_write,
    prism_nz_proj_read, pt_z_proj_read,
    prism_mirror_read,
    table_u_axis_read, table_v_axis_read,
    prism_vcount_read,
    local_proj_z_write,
    local_proj_u_read, local_proj_v_read,
    edge_v0_u_read, edge_v0_v_read,
    edge_v1_u_read, edge_v1_v_read,
    out_nx_src_read, out_nx_write,
    out_ny_src_read, out_ny_write,
    out_nz_src_read, out_nz_write,
    out_d_src_read, out_h_add_read, out_plane_d_write,
    out_h_depth_read, arg_out_depth_read, out_depth_write,
};

enum class Outcome : unsigned {
    below_base_plane,
    above_top_plane,
    outside_polygon_edge,
    inside_zero_vertices,
    inside_polygon,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t prism = frame.eax_val();
    const std::uint32_t pt = frame.ecx_val();

    const std::uint32_t ny = memory.load32(prism_ny_read, prism + offsetof(PrismShape, normal) + 4u);
    const std::uint32_t py = memory.load32(pt_y_read, pt + offsetof(Vec3, y_bits));
    const std::uint32_t nz = memory.load32(prism_nz_read, prism + offsetof(PrismShape, normal) + 8u);
    const std::uint32_t pz = memory.load32(pt_z_read, pt + offsetof(Vec3, z_bits));
    frame.dot_yz(ny, py, nz, pz);
    const std::uint32_t nx = memory.load32(prism_nx_read, prism + offsetof(PrismShape, normal) + 0u);
    const std::uint32_t px = memory.load32(pt_x_read, pt + offsetof(Vec3, x_bits));
    frame.alloc_frame(frame_bytes);
    const std::uint32_t pd = memory.load32(prism_d_read, prism + offsetof(PrismShape, plane_d_bits));
    const bool below = frame.finish_dist_and_is_neg(nx, px, pd);
    frame.push_ebp();
    const std::uint32_t out_plane = memory.load32(arg_out_plane_read, frame.esp_off(0x18u));
    if (below) {
        frame.finish_false_height(frame_bytes, ret_pop_bytes);
        return Outcome::below_base_plane;
    }

    const std::uint32_t height = memory.load32(prism_height_read, prism + offsetof(PrismShape, height_bits));
    if (frame.is_above_height(height)) {
        frame.finish_false_height(frame_bytes, ret_pop_bytes);
        return Outcome::above_top_plane;
    }

    const std::uint16_t proj_axis = memory.load16(prism_proj_axis_read, prism + offsetof(PrismShape, proj_axis));
    frame.negate_dist(proj_axis);
    const std::uint32_t nx2 = memory.load32(prism_nx_proj_read, prism + offsetof(PrismShape, normal) + 0u);
    const std::uint32_t px2 = memory.load32(pt_x_proj_read, pt + offsetof(Vec3, x_bits));
    frame.project_x(nx2, px2);
    memory.store32(local_proj_x_write, frame.esp_off(4u), frame.xmm1_bits());
    const std::uint32_t ny2 = memory.load32(prism_ny_proj_read, prism + offsetof(PrismShape, normal) + 4u);
    const std::uint32_t py2 = memory.load32(pt_y_proj_read, pt + offsetof(Vec3, y_bits));
    frame.project_y(ny2, py2);
    memory.store32(local_proj_y_write, frame.esp_off(8u), frame.xmm1_bits());
    const std::uint32_t nz2 = memory.load32(prism_nz_proj_read, prism + offsetof(PrismShape, normal) + 8u);
    const std::uint32_t pz2 = memory.load32(pt_z_proj_read, pt + offsetof(Vec3, z_bits));
    frame.project_z(nz2, pz2);

    const std::uint8_t mirror = memory.load8(prism_mirror_read, prism + offsetof(PrismShape, mirror_flag));
    const std::uint32_t tab_off = frame.compute_axis_table_offset(mirror);
    const std::uint16_t u_ax = memory.load16(table_u_axis_read, proj_u_axis_table_global + tab_off);
    const std::uint16_t v_ax = memory.load16(table_v_axis_read, proj_v_axis_table_global + tab_off);
    frame.push_esi();
    const std::uint32_t vcount = memory.load32(prism_vcount_read, prism + offsetof(PrismShape, vertex_count));
    const bool has_verts = frame.test_vertex_count(vcount);
    memory.store32(local_proj_z_write, frame.esp_off(0x10u), frame.xmm1_bits());
    const std::uint32_t pu = memory.load32(local_proj_u_read, frame.esp_off(8u) + frame.sext16_u32(u_ax) * 4u);
    const std::uint32_t pv = memory.load32(local_proj_v_read, frame.esp_off(8u) + frame.sext16_u32(v_ax) * 4u);
    frame.set_proj_uv_and_push_edi(pu, pv);

    if (has_verts) {
        frame.begin_edge_loop(prism + offsetof(PrismShape, vertices_start));
        do {
            const std::uint32_t v0_ptr = frame.edi_val();
            const std::uint32_t v0u = memory.load32(edge_v0_u_read, v0_ptr + 0u);
            const std::uint32_t v0v = memory.load32(edge_v0_v_read, v0_ptr + 4u);
            const std::uint32_t next_idx = frame.compute_next_vertex_and_d0(v0u, v0v);
            const std::uint32_t v1_addr = prism + offsetof(PrismShape, vertices_start) + next_idx * 8u;
            const std::uint32_t v1u = memory.load32(edge_v1_u_read, v1_addr + 0u);
            const std::uint32_t v1v = memory.load32(edge_v1_v_read, v1_addr + 4u);
            if (frame.is_outside_edge(v1u, v1v)) {
                frame.finish_false_edge(frame_bytes, ret_pop_bytes);
                return Outcome::outside_polygon_edge;
            }
        } while (frame.advance_edge_loop());
    }

    const std::uint32_t onx = memory.load32(out_nx_src_read, prism + offsetof(PrismShape, normal) + 0u);
    frame.set_ecx_out_plane(out_plane);
    memory.store32(out_nx_write, out_plane + offsetof(Plane3, nx_bits), onx);
    const std::uint32_t ony = memory.load32(out_ny_src_read, prism + offsetof(PrismShape, normal) + 4u);
    memory.store32(out_ny_write, out_plane + offsetof(Plane3, ny_bits), ony);
    const std::uint32_t onz = memory.load32(out_nz_src_read, prism + offsetof(PrismShape, normal) + 8u);
    memory.store32(out_nz_write, out_plane + offsetof(Plane3, nz_bits), onz);
    const std::uint32_t od = memory.load32(out_d_src_read, prism + offsetof(PrismShape, plane_d_bits));
    const std::uint32_t oh = memory.load32(out_h_add_read, prism + offsetof(PrismShape, height_bits));
    frame.compute_top_plane_d(od, oh);
    memory.store32(out_plane_d_write, out_plane + offsetof(Plane3, d_bits), frame.xmm0_bits());
    const std::uint32_t oh2 = memory.load32(out_h_depth_read, prism + offsetof(PrismShape, height_bits));
    const std::uint32_t out_depth = memory.load32(arg_out_depth_read, frame.esp_off(0x1cu));
    frame.pop_edi_sub_depth_pop_esi(oh2);
    memory.store32(out_depth_write, out_depth, frame.xmm0_bits());
    frame.finish_true(frame_bytes, ret_pop_bytes);
    return has_verts ? Outcome::inside_polygon : Outcome::inside_zero_vertices;
}

} // namespace point_in_prism_test
} // namespace halo2::native_point_in_prism_test

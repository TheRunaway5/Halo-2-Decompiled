#pragma once
// Native TU1.5 shadow caster hierarchy extent walk (31F40).
// Pure systems logic: walks an object's sibling chain and recurses into its
// first-child hierarchy, projecting each object's center relative to an origin
// onto a shadow light axis to update maximum perpendicular radius and axial
// depth bounds (accounting for each object's bounding sphere radius).
#include <cstddef>
#include <cstdint>

namespace halo2::native_shadow_caster_extents {

inline constexpr std::uint32_t object_headers_ptr = 0x4ecbd0u;
inline constexpr std::uint32_t frame_size = 0x18u;
inline constexpr std::uint32_t null_handle = 0xffffffffu;
inline constexpr std::uint32_t header_stride = 0x0cu;

struct ObjectHeadersArray {
    std::byte pad0[0x44];
    std::uint32_t data;
};
static_assert(offsetof(ObjectHeadersArray, data) == 0x44u);

struct ObjectHeader {
    std::byte pad0[0x08];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeader, object_ptr) == 0x08u);
static_assert(sizeof(ObjectHeader) == header_stride);

struct Vec3 {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(offsetof(Vec3, x) == 0x00u);
static_assert(offsetof(Vec3, y) == 0x04u);
static_assert(offsetof(Vec3, z) == 0x08u);

struct ObjectNode {
    std::byte pad0[0x0c];
    std::uint32_t first_child;
    std::uint32_t next_sibling;
    std::byte pad14[0x1c];
    Vec3 center;
    std::uint32_t bounding_radius;
};
static_assert(offsetof(ObjectNode, first_child) == 0x0cu);
static_assert(offsetof(ObjectNode, next_sibling) == 0x10u);
static_assert(offsetof(ObjectNode, center) == 0x30u);
static_assert(offsetof(ObjectNode, bounding_radius) == 0x3cu);

enum class Access : unsigned {
    handle_arg,
    origin_ptr_arg,
    max_radius_ptr_arg,
    axis_ptr_arg,
    headers_array_ptr,
    headers_data_ptr,
    axis_z_for_dot,
    axis_y_for_dot,
    axis_z_for_proj,
    axis_y_for_proj,
    object_ptr,
    center_y,
    origin_y,
    center_z,
    origin_z,
    center_x,
    origin_x,
    axis_x_for_dot,
    axis_x_for_proj,
    perp_z_store,
    perp_z_fld,
    perp_z_fmul,
    perp_y_store,
    perp_y_fld,
    perp_y_fmul,
    perp_x_store,
    proj_z_store,
    perp_x_fld,
    proj_y_store,
    perp_x_fmul,
    proj_x_store,
    radius_for_perp,
    perp_dist_store,
    proj_z_fld,
    perp_dist_load,
    max_radius_cmp_load,
    proj_z_fmul,
    proj_y_fld,
    proj_y_fmul,
    proj_x_fld,
    proj_x_fmul,
    axial_dist_store,
    max_radius_store,
    radius_for_axial,
    max_depth_ptr_arg,
    axial_dist_load,
    max_depth_cmp_load,
    max_depth_store,
    first_child_handle,
    next_sibling_handle,
    count,
};

template<class Memory, class Frame>
void accumulate_shadow_extents(Memory &memory, Frame &frame) {
    using enum Access;
    std::uint32_t handle = memory.load32(handle_arg, frame.entry_arg(0x04u));
    frame.open_frame();
    if (frame.is_null_entry(handle)) {
        frame.finish_early();
        return;
    }
    frame.push_ebx();
    const std::uint32_t origin = memory.load32(origin_ptr_arg, frame.local(0x24u));
    frame.push_ebp();
    const std::uint32_t max_radius = memory.load32(max_radius_ptr_arg, frame.local(0x30u));
    frame.push_esi();
    const std::uint32_t axis = memory.load32(axis_ptr_arg, frame.local(0x30u));
    frame.push_edi();

    for (;;) {
        const std::uint32_t headers_array = memory.load32(headers_array_ptr, object_headers_ptr);
        const std::uint32_t headers_data = memory.load32(
            headers_data_ptr, headers_array + offsetof(ObjectHeadersArray, data));
        (void)memory.load32(axis_z_for_dot, axis + offsetof(Vec3, z));
        (void)memory.load32(axis_y_for_dot, axis + offsetof(Vec3, y));
        (void)memory.load32(axis_z_for_proj, axis + offsetof(Vec3, z));
        (void)memory.load32(axis_y_for_proj, axis + offsetof(Vec3, y));
        const std::uint32_t slot_offset = frame.header_slot_offset(handle);
        const std::uint32_t obj = memory.load32(
            object_ptr, headers_data + slot_offset + offsetof(ObjectHeader, object_ptr));

        (void)memory.load32(center_y, obj + offsetof(ObjectNode, center) + offsetof(Vec3, y));
        frame.sub_xmm2(memory.load32(origin_y, origin + offsetof(Vec3, y)));
        (void)memory.load32(center_z, obj + offsetof(ObjectNode, center) + offsetof(Vec3, z));
        frame.sub_xmm3(memory.load32(origin_z, origin + offsetof(Vec3, z)));
        (void)memory.load32(center_x, obj + offsetof(ObjectNode, center) + offsetof(Vec3, x));
        frame.sub_xmm1(memory.load32(origin_x, origin + offsetof(Vec3, x)));

        frame.dot_yz();
        (void)memory.load32(axis_x_for_dot, axis + offsetof(Vec3, x));
        frame.dot_x();
        (void)memory.load32(axis_x_for_proj, axis + offsetof(Vec3, x));

        const std::uint32_t perp_z_bits = frame.project_yz_and_perp_z();
        memory.store32(perp_z_store, frame.local(0x18u), perp_z_bits);
        frame.x87_push_f32(memory.load32(perp_z_fld, frame.local(0x18u)));
        frame.x87_mul_f32(memory.load32(perp_z_fmul, frame.local(0x18u)));

        const std::uint32_t perp_y_bits = frame.compute_perp_y();
        memory.store32(perp_y_store, frame.local(0x14u), perp_y_bits);
        frame.x87_push_f32(memory.load32(perp_y_fld, frame.local(0x14u)));
        frame.x87_mul_f32(memory.load32(perp_y_fmul, frame.local(0x14u)));

        const std::uint32_t perp_x_bits = frame.compute_proj_and_perp_x();
        memory.store32(perp_x_store, frame.local(0x10u), perp_x_bits);
        frame.x87_addp();
        memory.store32(proj_z_store, frame.local(0x24u), frame.xmm_bits(6u));
        frame.x87_push_f32(memory.load32(perp_x_fld, frame.local(0x10u)));
        memory.store32(proj_y_store, frame.local(0x20u), frame.xmm_bits(5u));
        frame.x87_mul_f32(memory.load32(perp_x_fmul, frame.local(0x10u)));
        memory.store32(proj_x_store, frame.local(0x1cu), frame.xmm_bits(4u));

        (void)memory.load32(radius_for_perp, obj + offsetof(ObjectNode, bounding_radius));
        frame.x87_addp_sqrt();
        memory.store32(perp_dist_store, frame.local(0x2cu), frame.x87_spill_pop_f32());

        frame.x87_push_f32(memory.load32(proj_z_fld, frame.local(0x24u)));
        frame.add_xmm0(memory.load32(perp_dist_load, frame.local(0x2cu)));
        frame.compare_xmm0(memory.load32(max_radius_cmp_load, max_radius));

        frame.x87_mul_f32(memory.load32(proj_z_fmul, frame.local(0x24u)));
        frame.x87_push_f32(memory.load32(proj_y_fld, frame.local(0x20u)));
        frame.x87_mul_f32(memory.load32(proj_y_fmul, frame.local(0x20u)));
        frame.x87_addp();
        frame.x87_push_f32(memory.load32(proj_x_fld, frame.local(0x1cu)));
        frame.x87_mul_f32(memory.load32(proj_x_fmul, frame.local(0x1cu)));
        frame.x87_addp_sqrt();
        memory.store32(axial_dist_store, frame.local(0x30u), frame.x87_spill_pop_f32());

        if (frame.should_update_max_radius()) {
            memory.store32(max_radius_store, max_radius, frame.xmm_bits(0u));
        }

        (void)memory.load32(radius_for_axial, obj + offsetof(ObjectNode, bounding_radius));
        const std::uint32_t max_depth = memory.load32(max_depth_ptr_arg, frame.local(0x3cu));
        frame.add_xmm0(memory.load32(axial_dist_load, frame.local(0x30u)));
        frame.compare_xmm0(memory.load32(max_depth_cmp_load, max_depth));
        if (frame.should_update_max_depth()) {
            memory.store32(max_depth_store, max_depth, frame.xmm_bits(0u));
        }

        const std::uint32_t child = memory.load32(first_child_handle, obj + offsetof(ObjectNode, first_child));
        if (frame.has_child(child)) {
            frame.recurse_child(child, origin, axis, max_radius, max_depth);
        }

        const std::uint32_t sibling = memory.load32(next_sibling_handle, obj + offsetof(ObjectNode, next_sibling));
        if (!frame.has_sibling(sibling)) break;
        handle = frame.advance_sibling(sibling);
    }

    frame.finish_full();
}

} // namespace halo2::native_shadow_caster_extents

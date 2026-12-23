#pragma once
// Pure native domain logic for AI nav-edge projection and clamping (2A74C0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_object_callbacks_project_to_nav_edge {

inline constexpr std::uint32_t kEdgeEndThresholdAddr = 0x46a240u;
inline constexpr std::uint32_t kComputeEdgeNormalTarget = 0x2a7450u;
inline constexpr std::uint32_t kGetFacingVecTarget = 0x218a40u;
inline constexpr std::uint32_t kNormalizeVec3Target = 0x30bd0u;

struct NavMeshHeader {
    std::uint32_t pad_00[2];
    std::uint32_t edge_count;
    std::uint32_t edges_ptr;
    std::uint32_t pad_10[7];
    std::uint32_t verts_ptr;
};
static_assert(offsetof(NavMeshHeader, edge_count) == 0x8u);
static_assert(offsetof(NavMeshHeader, edges_ptr) == 0xcu);
static_assert(offsetof(NavMeshHeader, verts_ptr) == 0x2cu);

struct NavEdgeEntry {
    std::uint16_t v0_index;
    std::uint16_t v1_index;
    std::uint8_t pad_04;
    std::uint8_t flags;
    std::uint8_t pad_06[10];
};
static_assert(offsetof(NavEdgeEntry, v0_index) == 0x0u);
static_assert(offsetof(NavEdgeEntry, v1_index) == 0x2u);
static_assert(offsetof(NavEdgeEntry, flags) == 0x5u);
static_assert(sizeof(NavEdgeEntry) == 0x10u);

namespace ai_object_callbacks_project_to_nav_edge {

enum class Access : unsigned {
    arg_mesh_r,
    init_flag_w,
    edge_count_r,
    arg_facing_obj_r,
    facing_obj_reload_r,
    facing_tag_idx_r,
    dot_z0_r, dot_z1_r, dot_x0_r, dot_x1_r, dot_y0_r, dot_y1_r,
    early_ret_flag_r,
    reload_flag_r,
    arg_out_norm_r,
    norm_x_r, norm_y_r, out_norm_x_w, norm_z_r, out_norm_y_w, out_norm_z_w,
    edges_ptr_r, v0_idx_r, verts_ptr_r, v1_idx_r,
    v1_x_r, v0_x_r, edge_dx_w,
    v1_y_r, v0_y_r, edge_dy_w,
    v1_z_r, v0_z_r, edge_dz_w,
    edge_len_w,
    arg_query_pos_r,
    q_y_r, q_z_r, q_v0z_r, q_x_r, q_v0y_r,
    dir_z_r, dir_y_r, q_v0x_r, dir_x_r,
    arg_out_clamp_r, out_clamp_zero_w,
    arg_side_check_r, norm_x_neg_r,
    side_z0_r, side_z1_r, side_y0_r, side_x0_r, side_x1_r, side_len_r,
    start_thresh_r, start_edge_flags_r, start_flag_w, start_out_clamp_w,
    end_thresh_r, end_edge_flags_r, end_flag_w, end_out_clamp_w,
    arg_out_pos_r,
    proj_v0x_r, proj_v0y_r, proj_v0z_r,
    proj_local_x_w, proj_local_y_w, proj_local_z_w,
    proj_reload_x_r, proj_reload_y_r, out_pos_x_w, proj_reload_z_r, out_pos_y_w, out_pos_z_w,
};

enum class Outcome : unsigned {
    invalid_edge_or_normal,
    facing_rejected,
    zero_length_edge,
    projected,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter_prologue();
    const std::uint32_t mesh = memory.load32(Access::arg_mesh_r, adapter.esp_off(0x30u));
    adapter.save_esi_and_clear_bl(mesh);
    const bool neg_idx = adapter.test_edge_idx_neg();
    memory.store8(Access::init_flag_w, adapter.esp_off(0x34u), adapter.bl_val());
    if (neg_idx) {
        adapter.finish_early_no_edi();
        return Outcome::invalid_edge_or_normal;
    }
    const std::uint32_t ecount = memory.load32(Access::edge_count_r, mesh + offsetof(NavMeshHeader, edge_count));
    if (adapter.edge_idx_ge_count(ecount)) {
        adapter.finish_early_no_edi();
        return Outcome::invalid_edge_or_normal;
    }
    if (!adapter.call_compute_edge_normal()) {
        adapter.finish_early_no_edi();
        return Outcome::invalid_edge_or_normal;
    }

    const std::uint32_t fobj0 = memory.load32(Access::arg_facing_obj_r, adapter.esp_off(0x3cu));
    const bool has_facing = adapter.test_eax_and_push_edi(fobj0);
    if (has_facing) {
        adapter.set_ebx_from_eax();
        const std::uint32_t fobj1 = memory.load32(Access::facing_obj_reload_r, adapter.esp_off(0x3cu));
        const std::uint16_t tidx = memory.load16(Access::facing_tag_idx_r, fobj1 + 0xcu);
        adapter.call_get_facing(tidx);
        const std::uint32_t dz0 = memory.load32(Access::dot_z0_r, adapter.esp_off(0x30u));
        const std::uint32_t dz1 = memory.load32(Access::dot_z1_r, adapter.esp_off(0x18u));
        const std::uint32_t dx0 = memory.load32(Access::dot_x0_r, adapter.esp_off(0x28u));
        const std::uint32_t dx1 = memory.load32(Access::dot_x1_r, adapter.esp_off(0x10u));
        const std::uint32_t dy0 = memory.load32(Access::dot_y0_r, adapter.esp_off(0x2cu));
        const std::uint32_t dy1 = memory.load32(Access::dot_y1_r, adapter.esp_off(0x14u));
        if (adapter.facing_dot_negative(dz0, dz1, dx0, dx1, dy0, dy1)) {
            const std::uint8_t fl = memory.load8(Access::early_ret_flag_r, adapter.esp_off(0x38u));
            adapter.finish_facing_rejected(fl);
            return Outcome::facing_rejected;
        }
        const std::uint8_t fl = memory.load8(Access::reload_flag_r, adapter.esp_off(0x38u));
        adapter.set_bl(fl);
    }

    const std::uint32_t out_norm = memory.load32(Access::arg_out_norm_r, adapter.esp_off(0x48u));
    if (adapter.test_eax_nonzero(out_norm)) {
        const std::uint32_t nx = memory.load32(Access::norm_x_r, adapter.esp_off(0x10u));
        const std::uint32_t ny = memory.load32(Access::norm_y_r, adapter.esp_off(0x14u));
        memory.store32(Access::out_norm_x_w, out_norm + 0u, nx);
        const std::uint32_t nz = memory.load32(Access::norm_z_r, adapter.esp_off(0x18u));
        memory.store32(Access::out_norm_y_w, out_norm + 4u, ny);
        memory.store32(Access::out_norm_z_w, out_norm + 8u, nz);
    }

    const std::uint32_t edges = memory.load32(Access::edges_ptr_r, mesh + offsetof(NavMeshHeader, edges_ptr));
    const std::uint32_t edge_off = adapter.scale_edge_idx();
    const std::uint16_t v0i = memory.load16(Access::v0_idx_r, edge_off + edges);
    const std::uint32_t edge_ptr = adapter.set_edge_ptr(edge_off, edges);
    const std::uint32_t verts = memory.load32(Access::verts_ptr_r, mesh + offsetof(NavMeshHeader, verts_ptr));
    const std::uint32_t v0_scaled = adapter.triple_v0(v0i);
    const std::uint16_t v1i = memory.load16(Access::v1_idx_r, edge_ptr + offsetof(NavEdgeEntry, v1_index));
    const std::uint32_t v0_ptr = adapter.set_v0_ptr(verts, v0_scaled);
    const std::uint32_t v1_ptr = adapter.calc_v1_ptr(verts, v1i);

    const std::uint32_t v1x = memory.load32(Access::v1_x_r, v1_ptr + 0u);
    const std::uint32_t v0x = memory.load32(Access::v0_x_r, v0_ptr + 0u);
    memory.store32(Access::edge_dx_w, adapter.esp_off(0x1cu), adapter.sub_v_and_set_v1(v1x, v0x, v1_ptr));
    const std::uint32_t v1y = memory.load32(Access::v1_y_r, v1_ptr + 4u);
    const std::uint32_t v0y = memory.load32(Access::v0_y_r, v0_ptr + 4u);
    memory.store32(Access::edge_dy_w, adapter.esp_off(0x20u), adapter.sub_f32(v1y, v0y));
    const std::uint32_t v1z = memory.load32(Access::v1_z_r, v1_ptr + 8u);
    const std::uint32_t v0z = memory.load32(Access::v0_z_r, v0_ptr + 8u);
    memory.store32(Access::edge_dz_w, adapter.esp_off(0x24u), adapter.sub_f32_and_set_arg(v1z, v0z));

    const bool len_le_zero = adapter.call_normalize_and_check();
    memory.store32(Access::edge_len_w, adapter.esp_off(0x38u), adapter.xmm0_bits());
    if (len_le_zero) {
        adapter.finish_normal();
        return Outcome::zero_length_edge;
    }

    const std::uint32_t qpos = memory.load32(Access::arg_query_pos_r, adapter.esp_off(0x3cu));
    const std::uint32_t qy = memory.load32(Access::q_y_r, qpos + 4u);
    const std::uint32_t qz = memory.load32(Access::q_z_r, qpos + 8u);
    const std::uint32_t qv0z = memory.load32(Access::q_v0z_r, v0_ptr + 8u);
    const std::uint32_t qx = memory.load32(Access::q_x_r, qpos + 0u);
    const std::uint32_t qv0y = memory.load32(Access::q_v0y_r, v0_ptr + 4u);
    const std::uint32_t dz = memory.load32(Access::dir_z_r, adapter.esp_off(0x24u));
    const std::uint32_t dy = memory.load32(Access::dir_y_r, adapter.esp_off(0x20u));
    const std::uint32_t qv0x = memory.load32(Access::q_v0x_r, v0_ptr + 0u);
    const std::uint32_t dx = memory.load32(Access::dir_x_r, adapter.esp_off(0x1cu));
    adapter.project_and_clamp_t(qy, qz, qv0z, qx, qv0y, dz, dy, qv0x, dx);

    const std::uint32_t out_clamp = memory.load32(Access::arg_out_clamp_r, adapter.esp_off(0x4cu));
    if (adapter.test_eax_nonzero(out_clamp)) {
        memory.store8(Access::out_clamp_zero_w, out_clamp, 0u);
    }

    const std::uint32_t side_chk = memory.load32(Access::arg_side_check_r, adapter.esp_off(0x40u));
    const std::uint32_t nx_neg = memory.load32(Access::norm_x_neg_r, adapter.esp_off(0x10u));
    const bool has_side = adapter.prep_side_check(side_chk, nx_neg);
    bool skip_start_clamp = false;
    if (has_side) {
        const std::uint32_t sz0 = memory.load32(Access::side_z0_r, adapter.esp_off(0x30u));
        const std::uint32_t sz1 = memory.load32(Access::side_z1_r, adapter.esp_off(0x18u));
        const std::uint32_t sy0 = memory.load32(Access::side_y0_r, adapter.esp_off(0x2cu));
        const std::uint32_t sx0 = memory.load32(Access::side_x0_r, adapter.esp_off(0x28u));
        const std::uint32_t sx1 = memory.load32(Access::side_x1_r, adapter.esp_off(0x14u));
        const std::uint32_t slen = memory.load32(Access::side_len_r, adapter.esp_off(0x38u));
        if (adapter.side_dot_le_zero(sz0, sz1, sy0, sx0, sx1, slen)) {
            skip_start_clamp = true;
        } else {
            adapter.clear_cl();
        }
    } else {
        adapter.set_cl_from_dl();
    }

    if (!skip_start_clamp) {
        const std::uint32_t sth = memory.load32(Access::start_thresh_r, kEdgeEndThresholdAddr);
        if (adapter.cmp_gt_xmm1(sth)) {
            const std::uint8_t ef = memory.load8(Access::start_edge_flags_r, edge_ptr + offsetof(NavEdgeEntry, flags));
            if (adapter.test_u8_mask(ef, 0x10u)) {
                const bool has_oc = adapter.test_eax_only();
                memory.store8(Access::start_flag_w, adapter.esp_off(0x38u), adapter.dl_val());
                adapter.clamp_t_to_zero_set_bl();
                if (has_oc) memory.store8(Access::start_out_clamp_w, out_clamp, adapter.dl_val());
            }
        }
    }

    if (skip_start_clamp || adapter.test_cl_nonzero()) {
        const std::uint32_t eth = memory.load32(Access::end_thresh_r, kEdgeEndThresholdAddr);
        bool did_end = false;
        if (adapter.cmp_end_dist(eth)) {
            const std::uint8_t ef = memory.load8(Access::end_edge_flags_r, edge_ptr + offsetof(NavEdgeEntry, flags));
            if (adapter.test_u8_mask(ef, 0x20u)) {
                memory.store8(Access::end_flag_w, adapter.esp_off(0x38u), adapter.dl_val());
                adapter.clamp_t_to_len_set_bl();
                did_end = true;
            }
        }
        bool write_clamp2 = did_end;
        if (!did_end) write_clamp2 = adapter.test_bl_nonzero();
        if (write_clamp2 && adapter.test_eax_only()) {
            memory.store8(Access::end_out_clamp_w, out_clamp, 2u);
        }
    }

    const std::uint32_t out_pos = memory.load32(Access::arg_out_pos_r, adapter.esp_off(0x44u));
    const bool has_out_pos = adapter.test_eax_nonzero(out_pos);
    const std::uint32_t px0 = memory.load32(Access::proj_v0x_r, v0_ptr + 0u);
    const std::uint32_t py0 = memory.load32(Access::proj_v0y_r, v0_ptr + 4u);
    const std::uint32_t pz0 = memory.load32(Access::proj_v0z_r, v0_ptr + 8u);
    adapter.eval_projected_point(px0, py0, pz0);
    memory.store32(Access::proj_local_x_w, adapter.esp_off(0x28u), adapter.xmm7_bits());
    memory.store32(Access::proj_local_y_w, adapter.esp_off(0x2cu), adapter.xmm6_bits());
    memory.store32(Access::proj_local_z_w, adapter.esp_off(0x30u), adapter.xmm5_bits());
    if (has_out_pos) {
        const std::uint32_t rx = memory.load32(Access::proj_reload_x_r, adapter.esp_off(0x28u));
        const std::uint32_t ry = memory.load32(Access::proj_reload_y_r, adapter.esp_off(0x2cu));
        memory.store32(Access::out_pos_x_w, out_pos + 0u, rx);
        const std::uint32_t rz = memory.load32(Access::proj_reload_z_r, adapter.esp_off(0x30u));
        memory.store32(Access::out_pos_y_w, out_pos + 4u, ry);
        memory.store32(Access::out_pos_z_w, out_pos + 8u, rz);
    }
    adapter.finish_normal();
    return Outcome::projected;
}

} // namespace ai_object_callbacks_project_to_nav_edge
} // namespace halo2::native_ai_object_callbacks_project_to_nav_edge

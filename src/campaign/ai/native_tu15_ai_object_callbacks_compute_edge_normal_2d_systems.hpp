#pragma once
// Pure native domain logic for pathfinding cover edge 2D normal computation (2A7450).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_compute_edge_normal_2d {

inline constexpr std::uint32_t kMinLengthEpsAddr = 0x46a0e8u;
inline constexpr std::uint32_t kNormalizeVectorTarget = 0x30bd0u;

namespace ai_object_callbacks_compute_edge_normal_2d {

enum class Access : unsigned {
    pf_edges_r,
    pf_verts_r,
    edge_v1_r,
    edge_v0_r,
    v1_x_r,
    v1_y_r,
    v0_x_r,
    v0_y_r,
    out_x_w,
    out_y_w,
    out_z_w,
    min_eps_r,
};

enum class Outcome : unsigned {
    degenerate,
    normalized,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t out = adapter.out_ptr();
    const std::uint32_t pf = adapter.enter_save();
    const std::uint32_t edges = memory.load32(Access::pf_edges_r, pf + 0xcu);
    const std::uint32_t edge_ptr = adapter.compute_edge_ptr(edges);
    const std::uint32_t verts = memory.load32(Access::pf_verts_r, pf + 0x2cu);
    const std::uint16_t v1 = memory.load16(Access::edge_v1_r, edge_ptr + 2u);
    const std::uint16_t v0 = memory.load16(Access::edge_v0_r, edge_ptr + 0u);
    const std::uint32_t v1_off = adapter.v1_off(v1);
    const std::uint32_t v1x = memory.load32(Access::v1_x_r, verts + v1_off);
    const std::uint32_t v1y = memory.load32(Access::v1_y_r, verts + v1_off + 4u);
    const std::uint32_t v0_off = adapter.save_v1_and_v0_off(verts, v1_off, v0);
    const std::uint32_t v0x = memory.load32(Access::v0_x_r, verts + v0_off);
    const std::uint32_t v0y = memory.load32(Access::v0_y_r, verts + v0_off + 4u);
    adapter.compute_delta_and_save_v0(verts, v0_off, v1x, v1y, v0x, v0y);
    memory.store32(Access::out_x_w, out + 0u, adapter.xmm1_bits());
    adapter.prepare_neg_dx_and_zero_bl();
    memory.store32(Access::out_y_w, out + 4u, adapter.xmm2_bits());
    memory.store32(Access::out_z_w, out + 8u, adapter.xmm1_bits());
    adapter.call_normalize();
    const std::uint32_t eps = memory.load32(Access::min_eps_r, kMinLengthEpsAddr);
    const bool ok = adapter.check_norm_and_finish(eps);
    return ok ? Outcome::normalized : Outcome::degenerate;
}

} // namespace ai_object_callbacks_compute_edge_normal_2d
} // namespace halo2::native_ai_object_callbacks_compute_edge_normal_2d

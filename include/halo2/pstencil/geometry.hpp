#pragma once
#include "halo2/menu_world_source_binding.hpp"
#include <vector>

namespace halo2::pstencil {
struct ShadowVertex {
    Vec3 position;
    // 1 extrudes a point, and 0 keeps an unmoved volume vertex. Point-light
    // near caps use -1 for interpolated model W and -2 for ordered world W.
    float extruded{};
    std::uint32_t stipple_level=16;
};
static_assert(sizeof(ShadowVertex)==20);
// Current raw indices and current palette, before camera projection. The
// adapter executes the authored program's actual position/skin prefix. It
// neither chooses a pose nor welds unrelated source vertices.
std::vector<Vec3> world_positions(const MenuWorldSourceBinding&);
// The ordinary model draw can contain triangles omitted by Apply's spatial
// range filter. Its same immutable section/current native palette still owns
// every original part vertex. This computes that bank without changing the
// binding's actual submitted range or constructing additional draw packets.
std::vector<Vec3> complete_world_positions(const MenuWorldSourceBinding&);
// Offline arithmetic-reference boundary reconstruction; test-only linkage.
VertexProgram position_prefix(const VertexProgram&);
// Complete source identity selects a fixed AOT C++ prefix function. This is
// the production CPU-side position conduit; it never executes program words.
void execute_native_position_prefix(const VertexProgram&,VertexProgramState&);
// Current raw geometry lowered to the existing world-class material conduit.
// Basis skinning retains the same descending influence/rounded arithmetic as
// the source model renderer, with the source program's exact posed positions.
std::vector<Vertex> posed_triangles(const MenuWorldSourceBinding&,unsigned material);
// Capped volumes use the 2003 doubled-point convention and Carmack counting.
// Cancel opposing internal walls within the supplied indexed geometry before
// rasterization. Retail resources do not have the 2003 precomputed adjacency.
enum class NearCapDepth { Ordered, Interpolated };
void append_volume(std::vector<ShadowVertex>&,std::span<const Vec3>,
    std::span<const std::array<std::uint16_t,3>>,Vec3 light,unsigned stipple_level=16,
    NearCapDepth=NearCapDepth::Ordered);
void append_sun_volume(std::vector<ShadowVertex>&,std::span<const Vec3>,
    std::span<const std::array<std::uint16_t,3>>,Vec3 incident,float extrusion=1024.f,
    unsigned stipple_level=16);
void append_volume(std::vector<ShadowVertex>&,const MenuWorldSourceBinding&,Vec3 light,unsigned stipple_level=16,
    NearCapDepth=NearCapDepth::Ordered);
} // namespace halo2::pstencil

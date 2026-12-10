#pragma once
#include "halo2/source_objective_presentation_tu15.hpp"
#include "halo2/source_view_projection.hpp"
#include <functional>
#include <optional>
namespace halo2 {
struct SourceObjectiveQuadTu15 {
    std::array<float,8> positions{};
    std::array<float,4> uv{};
    std::uint32_t bitmap{},frame{},shader{},emblem_player=0xffffffffu;
    std::array<float,6> colors{};
    std::array<float,10> inputs{};
};
struct SourceObjectiveWaypointArrowTu15 {
    std::optional<SourceObjectiveQuadTu15> quad;
    float height{};
};
// Complete 25C8F7 arrow pass up to its native 231064 quad publication.
// The height returned to the parent is the truncated arrow height in pixels.
SourceObjectiveWaypointArrowTu15 source_objective_waypoint_arrow_tu15(
    const SourcePhysicsContactMemory&,std::uint32_t descriptor,std::uint32_t draw_record);
struct SourceObjectiveWaypointIconsTu15 {
    std::array<SourceObjectiveQuadTu15,2> quads{};
    unsigned admitted{},drawn{};
    std::optional<std::uint16_t> x87_status;
};
// 25CBDE's admission count feeds the meter even if the bitmap's signed
// sequence or frame subsequently suppresses one of the icon draws.
std::optional<SourceObjectiveWaypointIconsTu15> source_objective_waypoint_icons_tu15(
    const SourcePhysicsContactMemory&,std::uint32_t descriptor,std::uint32_t draw_record,float arrow_height);
// The 25D02C meter uses four corner pieces and five edge pieces, including
// an opening between the two lower edges.
std::optional<std::array<SourceObjectiveQuadTu15,9>> source_objective_waypoint_meter_tu15(
    const SourcePhysicsContactMemory&,std::uint32_t descriptor,std::uint32_t draw_record,
    float arrow_height,std::int32_t admitted_icons);
struct SourceObjectiveBitmapViewTu15 {
    std::uint32_t datum{};
    std::vector<std::array<std::int16_t,4>> frames;
};
struct SourceObjectiveViewTu15 {
    Vec3 eye;
    SourceViewProjectionBank projection;
    std::array<std::int16_t,4> outer{},safe{};
    float opacity{};
    std::span<const SourceObjectiveBitmapViewTu15> bitmaps;
    unsigned local_players=1;
};
using SourceObjectiveOcclusionTu15=std::function<bool(Vec3,Vec3,std::uint32_t,std::uint32_t,std::uint32_t)>;
struct NativeTu15PhysicsFrameFp;
struct SourceObjectiveWaypointVisibilityRayTu15 {
    Vec3 origin{},endpoint{};
    std::uint32_t flags{},viewer{},target{};
};
// Original 25C711–25C76B request, through the viewer's root object owner.
SourceObjectiveWaypointVisibilityRayTu15 source_objective_waypoint_visibility_ray_tu15(
    const SourcePhysicsContactMemory&,std::uint32_t descriptor,std::uint32_t origin,std::uint32_t endpoint);
// 16CEA0 converts the endpoint to the 16C620 displacement in scalar SSE.
Vec3 source_objective_waypoint_ray_displacement_tu15(Vec3 origin,Vec3 endpoint,NativeTu15PhysicsFrameFp&);
bool source_objective_waypoint_query_world_tu15(SourceRuntimeMemory&,Vec3 origin,Vec3 endpoint,
    std::uint32_t flags,std::uint32_t viewer,std::uint32_t target,NativeTu15PhysicsFrameFp&,
    const SourcePhysicsContactRecordObserver& = {});
struct SourceObjectiveWaypointWorldPointTu15 {
    Vec3 position{};
    float eye_distance{},distance_lift{};
};
// The 25C4DB world-space stage, including the 3EA20 distance result's
// single-precision spill and the source-authored cap on the marker lift.
SourceObjectiveWaypointWorldPointTu15 source_objective_waypoint_world_point_tu15(
    const SourcePhysicsContactMemory&,std::uint32_t descriptor,std::uint32_t eye);
// 145070 applies scale to the input before the three ordered basis products.
Vec3 source_objective_waypoint_transform_point_tu15(Vec3,const Transform&,float unit_scale);
struct SourceObjectiveWaypointAnchorConstantsTu15 {
    float distance_scale{},far_scale{},near_scale{},bias{},result_scale{};
    std::uint16_t floor_control{};
};
struct SourceObjectiveWaypointAnchorTu15 {
    Vec2 screen_position{},draw_position{};
    float sized_scale{},distance_term{};
    std::uint16_t floor_control{},x87_status{};
};
// The common 25C7E9 draw preparation. Nonfinite rounding or unmasked
// arithmetic enters the original CRT exceptional route.
std::optional<SourceObjectiveWaypointAnchorTu15> source_objective_waypoint_anchor_tu15(
    Vec2 relative_position,const std::array<std::int16_t,4>& viewport,float eye_distance,
    float maximum_distance_term,float vertical_offset,const SourceObjectiveWaypointAnchorConstantsTu15&);
// Whole TU1.5 25C484. The resident HUD styles determine whether any item
// distinguishes visible and occluded sequences. This does not query collision.
bool source_objective_requires_occlusion_tu15(const SourcePhysicsContactMemory&,std::uint32_t descriptor);
struct SourceObjectiveProjectedPointTu15 {
    Vec2 position{};
    bool inside{};
};
// 306F0 projects an already camera-space point using the source matrix and
// signed (top, left, bottom, right) rectangle. The returned position may be
// offscreen. Camera-forward depth is negative. Nonnegative or unordered
// depth returns a zero position.
SourceObjectiveProjectedPointTu15 source_objective_project_view_point_tu15(Vec3,
    const SourceViewProjectionBank&,const std::array<std::int16_t,4>& rectangle);
struct SourceObjectiveWaypointGeometryTu15 {
    Vec2 direction{};
    Vec2 safe_scaled_direction{};
    float safe_half_area{};
    Vec2 relative_position{};
    bool enters_occlusion{};
};
// The 25C4CF interval beginning at 25C5AC. Chooses the original safe-area
// ellipse branch and supplies the viewport-relative position when admitted.
SourceObjectiveWaypointGeometryTu15 source_objective_waypoint_geometry_tu15(
    SourceObjectiveProjectedPointTu15,Vec2 view_point,
    const std::array<std::int16_t,4>& outer,const std::array<std::int16_t,4>& safe);
struct SourceObjectiveWaypointClampTu15 {
    Vec2 offset{},facing{};
    float scale{},length{};
};
// 25C782 ellipse placement and its 2B3E0 direction normalization. The native
// implementation uses the caller's active x87 and SIMD environments.
SourceObjectiveWaypointClampTu15 source_objective_waypoint_clamp_tu15(
    Vec2 direction,Vec2 safe_scaled_direction,float safe_half_area);
// Whole native 25C4CF composition for the ordinary masked TU1.5 view. The
// caller supplies at least 0x40 writable bytes in its private waypoint arena.
void source_objective_project_waypoint_tu15(SourcePhysicsContactMemory&,std::uint32_t descriptor,std::uint32_t workspace,
    const SourceObjectiveViewTu15&,const SourceObjectiveOcclusionTu15&,NativeTu15PhysicsFrameFp&,
    std::vector<SourceObjectiveQuadTu15>&,std::uint32_t& emblem_player);
bool source_objective_native_projector_available_tu15(const SourceRuntimeMemory&) noexcept;
// Complete original projection/background/icon/meter CPU consumers. The only
// external outputs are native UI quads and the actual world's collision owner.
std::vector<SourceObjectiveQuadTu15> source_objective_waypoint_quads_tu15(
    const SourceRuntimeMemory&,std::uint32_t player,
    std::span<const SourceObjectiveWaypointTu15>,const SourceObjectiveViewTu15&,
    const SourceObjectiveOcclusionTu15&,SourcePhysicsFactoryFloatingPoint);
} // namespace halo2

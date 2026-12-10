#include "halo2/source_objective_waypoint_tu15.hpp"

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "gameplay/multiplayer/source_objective_waypoint_draw_tu15_internal.hpp"
#include "halo2/detail/native_tu15_arithmetic_environment.hpp"
#include "halo2/native_tu15_normalize_vector.hpp"

namespace halo2 {
namespace {
using source_objective_waypoint_draw_tu15_detail::read;
constexpr std::uint32_t camera_eye=0x4c65c0u;

struct DrawRecord {
    Vec2 facing{0.f,1.f},position{};
    float arrow_extension{};
    std::uint8_t offscreen{},clamped{},occluded{},reserved{};
    float fade{},eye_distance{},scale{};
};
static_assert(sizeof(DrawRecord)==0x24);
static_assert(offsetof(DrawRecord,offscreen)==0x14);
static_assert(offsetof(DrawRecord,scale)==0x20);

struct Workspace {
    Vec3 world_point,view_point;
    DrawRecord draw;
};
static_assert(sizeof(Workspace)<=0x40);

void emit(std::vector<SourceObjectiveQuadTu15>& output,SourceObjectiveQuadTu15 quad,std::uint32_t emblem_player) {
    if(output.size()>=512)throw std::runtime_error("Original objective UI quad capacity differs");
    quad.emblem_player=emblem_player;
    output.push_back(std::move(quad));
}

void publish_inputs(SourcePhysicsContactMemory& memory,const SourceObjectiveQuadTu15& quad,
    std::initializer_list<unsigned> inputs) {
    memory.write(0x4f3220u,std::as_bytes(std::span(quad.colors)));
    for(const auto index:inputs)
        memory.write(0x4f3238u+index*4u,std::as_bytes(std::span(&quad.inputs[index],1)));
}

void spill_height_argument(float& height) {
    // The icon and meter calls each spill the arrow result through x87.
    asm volatile("flds %[height]\n\tfstps %[height]" : [height]"+m"(height) : : "st");
}
} // namespace

void source_objective_project_waypoint_tu15(SourcePhysicsContactMemory& memory,std::uint32_t descriptor,
    std::uint32_t workspace,const SourceObjectiveViewTu15& view,const SourceObjectiveOcclusionTu15& occlusion,
    NativeTu15PhysicsFrameFp& fp,std::vector<SourceObjectiveQuadTu15>& output,std::uint32_t& emblem_player) {
    detail::NativeTu15ArithmeticEnvironment environment(fp);
    const auto scalar=[&](std::uint32_t at){return read<float>(memory,at);};
    const auto world_position=workspace+offsetof(Workspace,world_point);
    const auto camera_position=workspace+offsetof(Workspace,view_point);
    const auto draw_address=workspace+offsetof(Workspace,draw);
    const auto one=scalar(0x46a0d0u);
    const auto world=source_objective_waypoint_world_point_tu15(memory,descriptor,camera_eye);
    const auto camera=source_objective_waypoint_transform_point_tu15(world.position,view.projection.inverse_view,one);
    memory.write(camera_position,std::as_bytes(std::span(&camera,1)));
    const auto normalized=native_tu15_normalize_vector_30bd0_resident(
        memory,camera_position,{},native_tu15_normalize_tu15);
    const auto point=normalized.normalized()?read<Vec3>(memory,camera_position):camera;
    const auto projected=source_objective_project_view_point_tu15(point,view.projection,view.outer);
    const auto geometry=source_objective_waypoint_geometry_tu15(projected,{point.x,point.y},view.outer,view.safe);

    DrawRecord draw;
    Vec2 relative=geometry.relative_position;
    if(geometry.enters_occlusion) {
        draw.facing.y=one;
        if(source_objective_requires_occlusion_tu15(memory,descriptor)) {
            if(!occlusion)throw std::runtime_error("Objective waypoint requires its actual source collision owner");
            memory.write(world_position,std::as_bytes(std::span(&world.position,1)));
            const auto ray=source_objective_waypoint_visibility_ray_tu15(memory,descriptor,camera_eye,world_position);
            draw.occluded=occlusion(ray.origin,ray.endpoint,ray.flags,ray.viewer,ray.target);
        }
    } else {
        const auto edge=source_objective_waypoint_clamp_tu15(
            geometry.direction,geometry.safe_scaled_direction,geometry.safe_half_area);
        relative=edge.offset;
        draw.facing=edge.facing;
        draw.arrow_extension=one;
        draw.offscreen=draw.clamped=1;
    }

    const SourceObjectiveWaypointAnchorConstantsTu15 placement{
        scalar(0x46a178u),scalar(0x46a310u),scalar(0x4500b4u),scalar(0x46a0ccu),
        scalar(0x46a388u),read<std::uint16_t>(memory,0x46e4f4u)};
    const auto anchor=source_objective_waypoint_anchor_tu15(
        relative,view.outer,world.eye_distance,one,scalar(descriptor+0x1cu),placement);
    if(!anchor)throw std::runtime_error("Objective waypoint requires its native CRT rounding domain");
    draw.position=anchor->draw_position;
    draw.eye_distance=world.eye_distance;
    draw.scale=anchor->sized_scale;
    memory.write(draw_address,std::as_bytes(std::span(&draw,1)));

    const auto arrow=source_objective_waypoint_arrow_tu15(memory,descriptor,draw_address);
    if(arrow.quad) {
        publish_inputs(memory,*arrow.quad,{0u,3u,1u});
        emit(output,*arrow.quad,emblem_player);
    }
    float icon_height=arrow.height;
    spill_height_argument(icon_height);
    const auto icons=source_objective_waypoint_icons_tu15(memory,descriptor,draw_address,icon_height);
    if(!icons)throw std::runtime_error("Objective waypoint region/caller capacity differs");
    for(unsigned index=0;index<icons->drawn;++index) {
        const auto& quad=icons->quads[index];
        publish_inputs(memory,quad,{0u,1u,2u,9u});
        emblem_player=quad.emblem_player;
        emit(output,quad,emblem_player);
    }
    float meter_height=arrow.height;
    spill_height_argument(meter_height);
    if(const auto meter=source_objective_waypoint_meter_tu15(
        memory,descriptor,draw_address,meter_height,std::int32_t(icons->admitted))) {
        publish_inputs(memory,meter->front(),{0u,3u,1u});
        for(const auto& quad:*meter)emit(output,quad,emblem_player);
    }
}
} // namespace halo2
#endif

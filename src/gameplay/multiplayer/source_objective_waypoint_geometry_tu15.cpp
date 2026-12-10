#include "halo2/source_objective_waypoint_tu15.hpp"

namespace halo2 {
SourceObjectiveWaypointGeometryTu15 source_objective_waypoint_geometry_tu15(
    SourceObjectiveProjectedPointTu15 projected,Vec2 view_point,
    const std::array<std::int16_t,4>& outer,const std::array<std::int16_t,4>& safe) {
    const auto [top,left,bottom,right]=outer;
    const int half_width=(int(right)-int(left))/2;
    const int half_height=(int(bottom)-int(top))/2;
    SourceObjectiveWaypointGeometryTu15 result;
    if(projected.inside) {
        result.direction.x=(projected.position.x-float(left+half_width))/float(half_width);
        result.direction.y=(projected.position.y-float(top+half_height))/float(half_height);
    } else {
        result.direction={view_point.x,0.f-view_point.y};
    }

    const float safe_half_width=float(int(safe[3])-int(safe[1]))*.5f;
    const float safe_half_height=float(int(safe[2])-int(safe[0]))*.5f;
    result.safe_half_area=safe_half_height*safe_half_width;
    result.safe_scaled_direction={safe_half_height*result.direction.x,safe_half_width*result.direction.y};
    if(projected.inside) {
        const float ellipse_squared=result.safe_half_area*result.safe_half_area;
        const float horizontal_squared=result.safe_scaled_direction.x*result.safe_scaled_direction.x;
        const float vertical_squared=result.safe_scaled_direction.y*result.safe_scaled_direction.y;
        // 25C6A0 falls through on the original unordered SSE comparison too.
        result.enters_occlusion=!(vertical_squared+horizontal_squared>=ellipse_squared);
        if(result.enters_occlusion)
            result.relative_position={float(half_width)*result.direction.x,float(half_height)*result.direction.y};
    }
    return result;
}
} // namespace halo2

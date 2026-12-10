#include "halo2/source_objective_waypoint_tu15.hpp"

namespace halo2 {
SourceObjectiveProjectedPointTu15 source_objective_project_view_point_tu15(Vec3 point,
    const SourceViewProjectionBank& view,const std::array<std::int16_t,4>& rectangle) {
    if(!(point.z<0.f))return {};
    const auto& projection=view.projection;
    const float inverse_depth=-1.f/point.z;
    const float horizontal=(projection[0]*point.x+projection[8]*point.z)*inverse_depth;
    const float vertical=0.f-(projection[5]*point.y+projection[9]*point.z)*inverse_depth;
    const bool inside=horizontal>=-1.f && horizontal<=1.f && vertical>=-1.f && vertical<=1.f;

    const auto [top,left,bottom,right]=rectangle;
    const float x=((horizontal+1.f)*.5f)*float(int(right)-int(left))+float(left);
    const float y=((vertical+1.f)*.5f)*float(int(bottom)-int(top))+float(top);
    return {{x,y},inside};
}
} // namespace halo2

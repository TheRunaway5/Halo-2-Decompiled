#include "halo2/source_objective_waypoint_tu15.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace halo2;

namespace {
void check_point(SourceObjectiveProjectedPointTu15 actual,Vec2 expected,bool inside) {
    if(actual.position.x!=expected.x || actual.position.y!=expected.y || actual.inside!=inside)
        throw std::runtime_error("Native objective projection point or visibility differs");
}
} // namespace

int main() try {
    SourceViewProjectionBank view{};
    view.projection[0]=view.projection[5]=1;
    const std::array<std::int16_t,4> full{0,0,480,640},partition{80,100,440,740};
    check_point(source_objective_project_view_point_tu15({0,0,-1},view,full),{320,240},true);
    check_point(source_objective_project_view_point_tu15({.5f,.5f,-1},view,partition),{580,170},true);
    check_point(source_objective_project_view_point_tu15({-1,1,-1},view,partition),{100,80},true);
    check_point(source_objective_project_view_point_tu15({2,0,-1},view,full),{960,240},false);
    check_point(source_objective_project_view_point_tu15({5,3,1},view,full),{},false);
    check_point(source_objective_project_view_point_tu15({5,3,-0.f},view,full),{},false);
    check_point(source_objective_project_view_point_tu15({5,3,std::numeric_limits<float>::quiet_NaN()},view,full),{},false);
    view.projection[8]=.25f;
    view.projection[9]=-.5f;
    check_point(source_objective_project_view_point_tu15({0,0,-8},view,full),{240,120},true);
    std::cout<<"Native objective camera-space projection passed all eight controls\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}

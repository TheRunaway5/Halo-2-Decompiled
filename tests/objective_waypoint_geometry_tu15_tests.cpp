#include "halo2/source_objective_waypoint_tu15.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace halo2;

namespace {
void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
bool same(Vec2 a,Vec2 b) {return a.x==b.x && a.y==b.y;}
} // namespace

int main() try {
    constexpr std::array<std::int16_t,4> outer{20,100,220,500},safe{40,150,200,450};
    const auto center=source_objective_waypoint_geometry_tu15({{300,120},true},{8,2},outer,safe);
    check(center.enters_occlusion && same(center.direction,{0,0}) && center.safe_half_area==12000,
        "Projected center failed the authored safe ellipse");
    constexpr std::array<std::int16_t,4> tiny_safe{90,295,92,297};
    const auto corner=source_objective_waypoint_geometry_tu15({{500,220},true},{8,2},outer,tiny_safe);
    check(!corner.enters_occlusion && same(corner.direction,{1,1}) && same(corner.safe_scaled_direction,{1,1}),
        "Projected corner bypassed safe ellipse clamping");
    const auto edge=source_objective_waypoint_geometry_tu15({{500,120},true},{8,2},outer,tiny_safe);
    check(!edge.enters_occlusion && same(edge.direction,{1,0}),"Exact ellipse boundary bypassed clamping");
    const auto relative=source_objective_waypoint_geometry_tu15({{400,70},true},{8,2},outer,safe);
    check(relative.enters_occlusion && same(relative.relative_position,{100,-50}),"Live marker viewport coordinates differ");
    const auto fallback=source_objective_waypoint_geometry_tu15({{123,456},false},{-.25f,.5f},outer,safe);
    check(!fallback.enters_occlusion && same(fallback.direction,{-.25f,-.5f}),"Offscreen marker lost its camera direction");
    constexpr std::array<std::int16_t,4> odd{1,-7,4,-2};
    const auto odd_center=source_objective_waypoint_geometry_tu15({{-5,2},true},{},odd,safe);
    check(odd_center.enters_occlusion && same(odd_center.direction,{0,0}),"Odd viewport lost the original integer midpoint");
    constexpr std::array<std::int16_t,4> flat{0,0,0,0};
    const auto unordered=source_objective_waypoint_geometry_tu15({{0,0},true},{},flat,safe);
    check(unordered.enters_occlusion && std::isnan(unordered.direction.x) && std::isnan(unordered.direction.y),
        "Unordered source ellipse branch was changed");
    std::cout<<"Native objective screen geometry passed all seven controls\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}

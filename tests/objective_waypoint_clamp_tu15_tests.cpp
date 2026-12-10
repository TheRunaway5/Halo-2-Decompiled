#include "halo2/source_objective_waypoint_tu15.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace halo2;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace {
void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
} // namespace

int main() try {
    const auto normal=source_objective_waypoint_clamp_tu15({3,4},{3,4},10);
    check(normal.scale==2 && normal.offset.x==6 && normal.offset.y==8 && normal.length==10 &&
        normal.facing.x==.6f && normal.facing.y==.8f,"Ellipse clamp lost its normalized arrow direction");
    const auto small=source_objective_waypoint_clamp_tu15({.00001f,-.00001f},{1,0},1);
    check(small.scale==1 && small.length<.0001f && small.facing.x==small.offset.x && small.facing.y==small.offset.y,
        "Small arrow length incorrectly changed its direction");
    const auto zero=source_objective_waypoint_clamp_tu15({-1,1},{1,0},0);
    check(zero.length==0 && std::signbit(zero.offset.x) && !std::signbit(zero.offset.y),
        "Zero-area ellipse lost the original signed offset");
    const auto unordered=source_objective_waypoint_clamp_tu15({0,0},{0,0},1);
    check(std::isinf(unordered.scale) && std::isnan(unordered.facing.x) && std::isnan(unordered.facing.y),
        "Unordered direction was changed by the length guard");
    std::cout<<"Native objective ellipse clamp passed all four controls\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
#else
int main() {return 77;}
#endif

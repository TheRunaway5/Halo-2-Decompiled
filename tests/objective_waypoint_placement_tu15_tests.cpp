#include "halo2/source_objective_waypoint_tu15.hpp"
#include <bit>
#include <iostream>
#include <map>
#include <stdexcept>

using namespace halo2;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include <xmmintrin.h>

namespace {
constexpr std::uint32_t descriptor=0x80004000u,eye=0x4c65c0u,up=0x44ac40u;

class Memory final:public SourcePhysicsContactMemory {
    std::map<std::uint32_t,std::byte> bytes_;
public:
    template<class T>void put(std::uint32_t address,const T& value) {
        const auto bytes=std::as_bytes(std::span(&value,1));
        for(const auto byte:bytes)bytes_[address++]=byte;
    }
    void read(std::uint32_t address,std::span<std::byte> result)const override {
        for(auto& byte:result)byte=bytes_.at(address++);
    }
    void write(std::uint32_t,std::span<const std::byte>)override {
        throw std::runtime_error("World point calculation wrote into retained memory");
    }
};

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

bool equal(Vec3 a,Vec3 b) {
    return a.x==b.x && a.y==b.y && a.z==b.z;
}
} // namespace

int main() try {
    Memory memory;
    memory.put(eye,Vec3{3,4,25});
    memory.put(descriptor+8u,Vec3{3,4,5});
    memory.put(descriptor+0x14u,2.f);
    memory.put(descriptor+0x18u,4.f);
    memory.put(0x46aa18u,.35);
    memory.put(0x474d10u,up);
    memory.put(up,Vec3{1,-2,3});

    const auto capped=source_objective_waypoint_world_point_tu15(memory,descriptor,eye);
    check(capped.eye_distance==20 && capped.distance_lift==4 && equal(capped.position,{9,-8,23}),
        "Authored marker lift cap or the source up-bank was ignored");
    memory.put(descriptor+0x18u,20.f);
    const auto limited=source_objective_waypoint_world_point_tu15(memory,descriptor,eye);
    check(limited.distance_lift==7 && equal(limited.position,{12,-14,32}),
        "Distance-scaled marker lift used the wrong spill or comparison");
    constexpr std::uint32_t payload=0x7fc106a0u;
    memory.put(descriptor+0x18u,payload);
    const auto unordered=source_objective_waypoint_world_point_tu15(memory,descriptor,eye);
    check(std::bit_cast<std::uint32_t>(unordered.distance_lift)==payload,
        "Unordered marker cap changed its source bits");

    Transform matrix{2,{{{1,2,3},{4,5,6},{7,8,9}}},{10,20,30}};
    check(equal(source_objective_waypoint_transform_point_tu15({1,2,3},matrix,1),{70,92,114}),
        "Scaled waypoint view transform used the wrong basis order");
    matrix.scale=1;
    check(equal(source_objective_waypoint_transform_point_tu15({1,2,3},matrix,1),{40,56,72}),
        "Unit-scale waypoint view transform lost its translation");

    constexpr SourceObjectiveWaypointAnchorConstantsTu15 constants{.1f,24,16,.5f,.03125f,0x173f};
    const std::array<std::int16_t,4> viewport{11,21,42,58};
    const auto anchor=[&](float distance) {
        return source_objective_waypoint_anchor_tu15({4.25f,-3.5f},viewport,distance,1,2,constants);
    };
    const auto near=anchor(0);
    check(near && near->screen_position.x==22.25f && near->screen_position.y==11.5f &&
        near->draw_position.x==43.25f && near->draw_position.y==20.5f && near->sized_scale==.75f &&
        (near->x87_status&0x4000u)==0,
        "Common waypoint anchor lost the signed viewport midpoint, authored offset, or floor");
    const auto far=anchor(100);
    check(far && far->sized_scale==.5f,"Common waypoint scale ignored the original distance clamp");
    const auto exact=anchor(.625f);
    check(exact && exact->sized_scale==.75f && (exact->x87_status&0x4000u)!=0,
        "An integral size lost the original CRT equality flag");
    const auto before=_mm_getcsr();
    check(!anchor(std::bit_cast<float>(payload)) && before==_mm_getcsr(),
        "Nonfinite input escaped the CRT refusal or changed the active SIMD environment");
    std::cout<<"Native objective waypoint placement passed nine controls\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
#else
int main() {return 77;}
#endif

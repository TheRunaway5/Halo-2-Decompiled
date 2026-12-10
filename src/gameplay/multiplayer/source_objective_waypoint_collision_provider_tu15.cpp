#include "halo2/source_objective_waypoint_tu15.hpp"

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "physics/runtime/native_tu15_collision_ray.hpp"
#include <cstring>

namespace halo2 {
namespace {
class WaypointRayData final : public SourcePhysicsContactMemory {
    SourceRuntimeMemory& world_;
    std::uint32_t base_;
    std::array<std::byte,0x80> data_{};
public:
    static constexpr std::size_t bytes=0x80;
    WaypointRayData(SourceRuntimeMemory& world,std::uint32_t base):world_(world),base_(base){}
    bool owns(std::uint32_t address) const {
        return address>=base_ && address-base_<data_.size();
    }
    void read(std::uint32_t address,std::span<std::byte> value)const override {
        if(!owns(address)){world_.read(address,value);return;}
        const auto offset=address-base_;
        if(value.size()>data_.size()-offset)throw std::runtime_error("Waypoint ray read exceeds its private data");
        std::memcpy(value.data(),data_.data()+offset,value.size());
    }
    void write(std::uint32_t address,std::span<const std::byte> value)override {
        if(!owns(address)){world_.write(address,value);return;}
        const auto offset=address-base_;
        if(value.size()>data_.size()-offset)throw std::runtime_error("Waypoint ray write exceeds its private data");
        std::memcpy(data_.data()+offset,value.data(),value.size());
    }
    std::optional<std::span<const std::byte>> try_read_view(std::uint32_t address,std::size_t size)const noexcept override {
        if(owns(address))return std::nullopt;
        return world_.try_read_view(address,size);
    }
};
} // namespace

bool source_objective_waypoint_query_world_tu15(SourceRuntimeMemory& world,Vec3 origin,Vec3 endpoint,
    std::uint32_t flags,std::uint32_t viewer,std::uint32_t target,NativeTu15PhysicsFrameFp& fp,
    const SourcePhysicsContactRecordObserver& observe) {
    using namespace native_collision_ray_detail;
    const auto window=world.find_unowned_range(0x61000000u,0x62000000u,scratch_bytes+WaypointRayData::bytes,0x10000u);
    if(!window)throw std::runtime_error("Objective waypoint has no owned native collision DATA");
    std::vector<std::byte> scratch(scratch_bytes);
    const auto request=*window+scratch_bytes;
    WaypointRayData memory(world,request);
    const auto displacement=source_objective_waypoint_ray_displacement_tu15(origin,endpoint,fp);
    const auto result=request+0x20u;
    constexpr std::uint16_t missing=0xffffu;
    memory.write(request,std::as_bytes(std::span(&origin,1)));
    memory.write(request+0x10u,std::as_bytes(std::span(&displacement,1)));
    memory.write(result+0x24u,std::as_bytes(std::span(&missing,1)));
    memory.write(request+0x70u,std::as_bytes(std::span(&flags,1)));
    SourcePhysicsContactRecordObserver retained;
    if(observe)retained=[&](const auto& event){if(!memory.owns(event.address))observe(event);};
    // The compatibility journal uses the word at first+4 for the source
    // mask rewrite. That word belongs to the same private native data.
    const Arguments ray{request+0x6cu,flags,request,request+0x10u,viewer,target,result};
    std::uint32_t exit{};
    std::string refusal;
    if(!run_query(memory,*window,scratch.data(),ray,retained,exit,fp,refusal))
        throw std::runtime_error("Native objective waypoint collision: "+refusal);
    return (exit&255u)!=0;
}
} // namespace halo2
#endif

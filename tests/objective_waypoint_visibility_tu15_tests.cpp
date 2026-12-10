#include "halo2/native_tu15_physics_frame.hpp"
#include "halo2/source_objective_waypoint_tu15.hpp"
#include <iostream>
#include <map>
#include <stdexcept>

using namespace halo2;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace {
constexpr std::uint32_t descriptor=0x80001000u,origin=0x80002000u,endpoint=0x80003000u,
    local_players=0x80004000u,player_pool=0x80005000u,player_rows=0x80006000u,
    object_pool=0x80007000u,object_headers=0x80008000u,unit=0x80009000u,vehicle=0x8000a000u,
    none=0xffffffffu,player=0x8b630005u,unit_datum=0x82ac0002u,vehicle_datum=0x8a190003u;

class Memory final:public SourcePhysicsContactMemory {
    std::map<std::uint32_t,std::byte> bytes_;
public:
    template<class T>void put(std::uint32_t address,const T& value) {
        for(const auto byte:std::as_bytes(std::span(&value,1)))bytes_[address++]=byte;
    }
    void read(std::uint32_t address,std::span<std::byte> result)const override {
        for(auto& byte:result)byte=bytes_.at(address++);
    }
    void write(std::uint32_t,std::span<const std::byte>)override {
        throw std::runtime_error("Visibility request wrote into retained memory");
    }
};

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
} // namespace

int main() try {
    Memory memory;
    memory.put(origin,Vec3{3,-8,1});
    memory.put(endpoint,Vec3{7,4,-5});
    memory.put(descriptor+0x20u,0x89240007u);
    memory.put(0x4c66f8u,none);
    const auto evaluate=[&] {return source_objective_waypoint_visibility_ray_tu15(memory,descriptor,origin,endpoint);};
    const auto absent=evaluate();
    check(absent.origin.x==3 && absent.endpoint.z==-5 && absent.viewer==none &&
        absent.target==0x89240007u && absent.flags==0x16808c2du,
        "Absent view changed the original collision request");
    memory.put(0x4c66f8u,1u);
    memory.put(0x4f54f0u,local_players);
    memory.put(local_players+0x10u,none);
    check(evaluate().viewer==none,"An absent local player opened the unit pool");

    memory.put(local_players+0x10u,player);
    memory.put(0x4f54f4u,player_pool);
    memory.put(player_pool+0x44u,player_rows);
    memory.put(player_rows+5u*0x21cu+0x2cu,none);
    check(evaluate().viewer==none,"A local player without a unit was given an ignored root");

    memory.put(player_rows+5u*0x21cu+0x2cu,unit_datum);
    memory.put(0x4ecbd0u,object_pool);
    memory.put(object_pool+0x44u,object_headers);
    memory.put(object_headers+2u*12u+8u,unit);
    memory.put(unit+0x14u,vehicle_datum);
    memory.put(object_headers+3u*12u+8u,vehicle);
    memory.put(vehicle+0x14u,none);
    const auto owned=evaluate();
    check(owned.viewer==vehicle_datum && owned.target==0x89240007u,
        "Objective visibility lost the full salted root or descriptor target");
    NativeTu15PhysicsFrameFp fp;
    const auto delta=source_objective_waypoint_ray_displacement_tu15(owned.origin,owned.endpoint,fp);
    check(delta.x==4 && delta.y==12 && delta.z==-6,"The original endpoint-to-displacement transform changed");
    std::cout<<"Native objective visibility request passed five controls\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
#else
int main(){return 77;}
#endif

#include "halo2/native_tu15_physics_frame.hpp"
#include "halo2/source_objective_waypoint_tu15.hpp"
#include <iostream>
#include <map>
#include <stdexcept>

using namespace halo2;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace {
constexpr std::uint32_t descriptor=0x80001000u,workspace=0x80002000u,hud=0x80003000u,
    styles=0x80004000u,directory=0x80005000u,bitmap=0x80006000u,frame=0x80007000u,
    local_players=0x80008000u,up=0x44ac40u,none=0xffffffffu;

class Memory final:public SourcePhysicsContactMemory {
    std::map<std::uint32_t,std::byte> bytes_;
public:
    template<class T>void put(std::uint32_t address,const T& value) {
        write(address,std::as_bytes(std::span(&value,1)));
    }
    void read(std::uint32_t address,std::span<std::byte> result)const override {
        for(auto& byte:result)byte=bytes_.at(address++);
    }
    void write(std::uint32_t address,std::span<const std::byte> value)override {
        for(const auto byte:value)bytes_[address++]=byte;
    }
};

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
} // namespace

int main() try {
    Memory memory;
    SourceObjectiveViewTu15 view{};
    view.outer={0,0,480,640};
    view.safe={28,36,452,604};
    view.projection.projection[0]=view.projection.projection[5]=1.f;
    memory.put(0x4c65c0u,view.eye);
    memory.put(0x4c66f8u,0u);
    memory.put(0x4f54f0u,local_players);
    memory.put(local_players+0xcu,none);
    memory.put(0x46aa18u,.35);
    memory.put(0x474d10u,up);
    memory.put(up,Vec3{0,0,1});
    memory.put(0x46a0d0u,1.f);
    memory.put(0x46a0ecu,std::uint32_t(0x38d1b717u));
    memory.put(0x46a178u,.1f);
    memory.put(0x46a310u,24.f);
    memory.put(0x4500b4u,16.f);
    memory.put(0x46a0ccu,.5f);
    memory.put(0x46a388u,.03125f);
    memory.put(0x46e4f4u,std::uint16_t(0x173f));
    memory.put(0x46a11cu,2.f);
    memory.put(0x46a448u,-2.f);
    memory.put(0x46a984u,32.f);
    memory.put(0x4f3290u,.75f);
    memory.put(0x4f3220u,std::array<std::byte,0x40>{});
    memory.put(descriptor,std::array<std::byte,0x6c>{});
    memory.put(descriptor+1u,std::uint8_t(1));
    memory.put(descriptor+8u,Vec3{0,0,-4});
    memory.put(descriptor+0x20u,0x823a0008u);
    memory.put(descriptor+0x3cu,1.f);
    memory.put(descriptor+0x44u,1u);
    memory.put(descriptor+0x4cu,std::array<float,7>{1,2,3,4,5,6,7});
    memory.put(descriptor+0x68u,0x81330004u);

    memory.put(0x51df94u,hud);
    memory.put(hud+0x408u,1);
    memory.put(hud+0x40cu,styles);
    memory.put(hud+0x410u,1);
    memory.put(hud+0x414u,styles+0x24u);
    memory.put(styles+4u,0xa0000003u);
    memory.put(styles+0xcu,0x98000031u);
    memory.put(styles+0x10u,std::int16_t(0));
    memory.put(styles+0x20u,0x90000005u);
    memory.put(styles+0x28u,0x81000004u);
    memory.put(styles+0x30u,0x99000032u);
    memory.put(styles+0x34u,std::int16_t(0));
    memory.put(styles+0x36u,std::int16_t(1));
    memory.put(styles+0x38u,std::int16_t(0));
    memory.put(0x4f0414u,directory);
    memory.put(directory+0x38u,bitmap);
    memory.put(directory+0x48u,bitmap);
    memory.put(bitmap+0x3cu,0);
    memory.put(bitmap+0x44u,1);
    memory.put(bitmap+0x48u,frame);
    memory.put(frame+4u,std::int16_t(20));
    memory.put(frame+6u,std::int16_t(10));
    memory.put(frame+0x10u,std::int16_t(10));
    memory.put(frame+0x12u,std::int16_t(5));

    unsigned requests=0;
    const auto run=[&](bool hit,std::uint32_t& emblem) {
        std::vector<SourceObjectiveQuadTu15> quads;
        NativeTu15PhysicsFrameFp fp;
        const SourceObjectiveOcclusionTu15 query=[&](Vec3 origin,Vec3 endpoint,std::uint32_t flags,
            std::uint32_t viewer,std::uint32_t target) {
            ++requests;
            check(origin.z==0 && endpoint.z==-4 && flags==0x16808c2du && viewer==none && target==0x823a0008u,
                "Native projector changed its line-of-sight request");
            return hit;
        };
        source_objective_project_waypoint_tu15(memory,descriptor,workspace,view,query,fp,quads,emblem);
        return quads;
    };
    auto emblem=none;
    const auto clear=run(false,emblem);
    check(clear.size()==11 && clear[0].bitmap==0xa0000003u && clear[0].positions[0]==326.f &&
        clear[0].positions[1]==234.f && clear[1].bitmap==0x81000004u &&
        clear[1].emblem_player==0x81330004u && clear[2].bitmap==0x90000005u &&
        clear[2].emblem_player==0x81330004u && clear[2].inputs[2]==7.f && requests==1,
        "Clear waypoint lost its arrow, icon, or inherited meter inputs");
    const auto covered=run(true,emblem);
    check(covered.size()==10 && covered[0].bitmap==0xa0000003u && covered[1].bitmap==0x90000005u &&
        covered[1].emblem_player==0x81330004u && requests==2,
        "Occluded icon sequence changed the admitted count or lost inherited state");
    std::cout<<"Native objective projector passed clear and occluded draw controls\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
#else
int main(){return 77;}
#endif

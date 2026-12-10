#include "halo2/source_objective_waypoint_tu15.hpp"
#include <iostream>
#include <map>
#include <stdexcept>

using namespace halo2;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace {
constexpr std::uint32_t descriptor=0x80001000u,draw=0x80002000u,hud=0x80003000u,style=0x80004000u;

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
        throw std::runtime_error("Meter evaluation wrote into retained memory");
    }
};

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
} // namespace

int main() try {
    Memory memory;
    const auto evaluate=[&](int admitted) {
        return source_objective_waypoint_meter_tu15(memory,descriptor,draw,10.f,admitted);
    };
    memory.put(0x51df94u,0u);
    check(!evaluate(1),"Missing HUD emitted the objective meter");
    memory.put(0x51df94u,hud);
    memory.put(hud+0x408u,1);
    memory.put(hud+0x40cu,style);
    memory.put(descriptor+4u,-1);
    check(!evaluate(1),"Negative meter style was admitted");
    memory.put(descriptor+4u,0);
    memory.put(descriptor+1u,std::uint8_t(0));
    check(!evaluate(1),"A descriptor with its meter disabled opened the style");
    memory.put(descriptor+1u,std::uint8_t(1));
    memory.put(style+4u,0xba270003u);
    memory.put(style+0xcu,0x6a360005u);
    memory.put(style+0x20u,0xbc480004u);
    memory.put(draw+0x14u,std::uint8_t(1));
    check(!evaluate(1),"Offscreen objective meter was admitted");
    memory.put(draw+0x14u,std::uint8_t(0));
    check(!evaluate(0),"Zero admitted icons emitted a meter");

    memory.put(draw+8u,Vec2{100,100});
    memory.put(draw+0x18u,.25f);
    memory.put(draw+0x20u,1.f);
    memory.put(0x4500b4u,16.f);
    memory.put(0x46a984u,32.f);
    memory.put(0x46a0d0u,1.f);
    memory.put(0x46a0ccu,.5f);
    memory.put(0x46a11cu,2.f);
    memory.put(0x46a448u,-2.f);
    memory.put(0x4c66f8u,0u);
    memory.put(0x4f3290u,.75f);
    memory.put(descriptor,std::uint8_t(0));
    const std::array<float,6> colors{1,2,3,4,5,6};
    memory.put(descriptor+0x24u,colors);
    memory.put(descriptor+0x3cu,.5f);
    memory.put(descriptor+0x40u,2.f);
    memory.put(0x4f3238u,std::array<float,10>{0,0,12});
    const auto single=evaluate(1);
    const std::array<float,8> upper_left{81,54,83,54,83,56,81,56};
    check(single && single->front().positions==upper_left &&
        single->front().uv==std::array<float,4>{0,1,0,.5f} &&
        (*single)[4].uv==std::array<float,4>{0,1,.5f,1} && single->front().colors==colors &&
        single->front().bitmap==0xbc480004u && single->front().shader==0x6a360005u &&
        single->front().inputs[1]==.28125f && single->front().inputs[2]==12 && single->front().inputs[3]==2,
        "Meter corner and edge packets lost their admitted source inputs");
    const auto two=evaluate(2);
    check(two && two->front().positions[0]==65 && (*two)[7].positions[2]==85 && (*two)[8].positions[2]==116,
        "Two-icon meter lost its wider corners or split lower edge");
    std::cout<<"Native objective meter passed seven controls\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
#else
int main(){return 77;}
#endif

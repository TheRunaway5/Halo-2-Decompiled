#include "halo2/source_objective_waypoint_tu15.hpp"
#include <iostream>
#include <map>
#include <stdexcept>

using namespace halo2;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace {
constexpr std::uint32_t descriptor=0x80001000u,draw=0x80002000u,hud=0x80003000u,
    styles=0x80004000u,directory=0x80005000u,bitmap=0x80006000u,frame=0x80007000u;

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
        throw std::runtime_error("Icon evaluation wrote into retained memory");
    }
};

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
} // namespace

int main() try {
    Memory memory;
    const auto evaluate=[&] {return source_objective_waypoint_icons_tu15(memory,descriptor,draw,10.f);};
    memory.put(descriptor+0x44u,-1);
    check(evaluate()->admitted==0,"Negative item count accessed the icon style bank");

    memory.put(descriptor+0x44u,2);
    memory.put(0x51df94u,hud);
    memory.put(hud+0x410u,2);
    memory.put(hud+0x414u,styles);
    for(unsigned index=0;index<2;++index) {
        const auto style=styles+index*0x18u,item=descriptor+0x48u+index*0x24u;
        memory.put(item,index);
        memory.put(item+4u,std::array<float,6>{1.f+float(index),2,3,4,5,6});
        memory.put(item+0x1cu,float(index)+.25f);
        memory.put(item+0x20u,0x815d0002u+index);
        memory.put(style+4u,0xba270003u+index);
        memory.put(style+0xcu,0x6a360005u+index);
        memory.put(style+0x10u,std::int16_t(0));
        memory.put(style+0x14u,std::int16_t(-1));
        memory.put(directory+0x38u+0x10u*index,bitmap);
    }
    memory.put(0x4f0414u,directory);
    memory.put(bitmap+0x3cu,0);
    memory.put(bitmap+0x44u,1);
    memory.put(bitmap+0x48u,frame);
    memory.put(frame+4u,std::int16_t(20));
    memory.put(frame+6u,std::int16_t(10));
    memory.put(frame+0x10u,std::int16_t(10));
    memory.put(frame+0x12u,std::int16_t(5));
    memory.put(draw,Vec2{0,1});
    memory.put(draw+8u,Vec2{100,50});
    memory.put(draw+0x14u,std::uint8_t(0));
    memory.put(draw+0x16u,std::uint8_t(0));
    memory.put(draw+0x17u,std::uint8_t(1));
    memory.put(draw+0x18u,.25f);
    memory.put(draw+0x20u,1.f);
    memory.put(0x46a0d0u,1.f);
    memory.put(0x46a0ccu,.5f);
    memory.put(0x46a0d4u,-.5f);
    memory.put(0x46a984u,32.f);
    memory.put(0x4500b4u,16.f);
    memory.put(0x4c66f8u,0u);
    memory.put(0x4f3290u,.75f);
    memory.put(descriptor+0x3cu,.5f);
    memory.put(0x4f3238u,std::array<float,10>{0,0,0,12});

    const auto both=evaluate();
    const std::array<float,8> left{74,18,94,18,94,28,74,28};
    check(both && both->admitted==2 && both->drawn==2 && both->quads[0].positions==left &&
        both->quads[1].positions[0]==106 && both->quads[1].emblem_player==0x815d0003u &&
        both->quads[1].colors[0]==2 && both->quads[1].inputs[1]==.28125f &&
        both->quads[1].inputs[2]==1.25f && both->quads[1].inputs[3]==12 && both->quads[1].inputs[9]==1,
        "Two authored icons lost their side offsets, payload, or fade");

    memory.put(styles+0x10u,std::int16_t(-2));
    const auto undrawn=evaluate();
    check(undrawn && undrawn->admitted==2 && undrawn->drawn==1 && undrawn->quads[0].positions==left &&
        undrawn->quads[0].bitmap==0xba270004u,"An admitted but undrawn icon consumed the second draw offset");

    memory.put(styles+0x10u,std::int16_t(-1));
    const auto refused=evaluate();
    check(refused && refused->admitted==1 && refused->drawn==1 && refused->quads[0].positions[0]==90,
        "A sentinel main sequence counted as drawable");
    std::cout<<"Native objective icons passed four controls\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
#else
int main(){return 77;}
#endif

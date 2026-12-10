#include "halo2/source_objective_waypoint_tu15.hpp"
#include <iostream>
#include <map>
#include <stdexcept>

using namespace halo2;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace {
constexpr std::uint32_t descriptor=0x80001000u,draw=0x80002000u,hud=0x80003000u,
    style=0x80004000u,directory=0x80005000u,bitmap=0x80006000u,frame=0x80007000u,
    sequence=0x80008000u,sprite=0x80009000u;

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
        throw std::runtime_error("Arrow evaluation wrote into retained memory");
    }
};

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}
} // namespace

int main() try {
    Memory memory;
    const auto evaluate=[&] {return source_objective_waypoint_arrow_tu15(memory,descriptor,draw);};
    memory.put(0x51df94u,0u);
    check(!evaluate().quad,"Missing HUD emitted a waypoint arrow");

    memory.put(0x51df94u,hud);
    memory.put(hud+0x408u,1);
    memory.put(hud+0x40cu,style);
    memory.put(descriptor+4u,-1);
    check(!evaluate().quad,"Negative waypoint style emitted an arrow");
    memory.put(descriptor+4u,0);
    memory.put(style+4u,0xb7240003u);
    memory.put(style+0xcu,0x65430005u);
    memory.put(style+0x10u,std::int16_t(0));
    memory.put(0x46a0d0u,1.f);
    memory.put(0x4f0414u,directory);
    memory.put(directory+0x38u,bitmap);
    memory.put(bitmap+0x3cu,0);
    memory.put(bitmap+0x44u,1);
    memory.put(bitmap+0x48u,frame);
    memory.put(frame+4u,std::int16_t(20));
    memory.put(frame+6u,std::int16_t(10));
    memory.put(draw,Vec2{0,1});
    memory.put(draw+8u,Vec2{100,50});
    memory.put(draw+0x10u,0.f);
    memory.put(draw+0x14u,std::uint8_t(0));
    memory.put(draw+0x18u,.25f);
    memory.put(draw+0x20u,1.f);
    memory.put(descriptor,std::uint8_t(0));
    const std::array<float,6> colors{1,2,3,4,5,6};
    memory.put(descriptor+0x24u,colors);
    memory.put(descriptor+0x3cu,.5f);
    memory.put(descriptor+0x40u,2.f);
    memory.put(0x4c66f8u,0u);
    memory.put(0x4f3290u,.75f);
    std::array<float,10> inputs{};
    inputs[7]=12.f;
    memory.put(0x4f3238u,inputs);
    const std::array<float,8> positions{110,40,90,40,90,50,110,50};
    const auto full=evaluate();
    check(full.quad && full.height==10 && full.quad->positions==positions &&
        full.quad->uv==std::array<float,4>{0,1,0,1} && full.quad->bitmap==0xb7240003u &&
        full.quad->frame==0 && full.quad->shader==0x65430005u && full.quad->colors==colors &&
        full.quad->inputs[1]==.28125f && full.quad->inputs[3]==2 && full.quad->inputs[7]==12,
        "Full-frame arrow lost its quad, art references, or overlay inputs");

    memory.put(draw+0x14u,std::uint8_t(1));
    const auto hidden=evaluate();
    check(hidden.quad && hidden.quad->inputs[1]==0,"Hidden arrow lost its source opacity");
    memory.put(descriptor,std::uint8_t(1));
    const auto show=evaluate();
    check(show.quad && show.quad->inputs[1]==.375f,"Forced arrow visibility lost its authored opacity");

    const std::array<float,4> uv{.25f,.75f,.125f,.625f};
    memory.put(bitmap+0x3cu,1);
    memory.put(bitmap+0x40u,sequence);
    memory.put(sequence+0x20u,std::int16_t(0));
    memory.put(sequence+0x34u,1u);
    memory.put(sequence+0x38u,sprite);
    memory.put(sprite+8u,uv);
    const auto cropped=evaluate();
    check(cropped.quad && cropped.height==5 && cropped.quad->uv==uv,
        "Cropped arrow sequence ignored sprite UV or quantized height");
    std::cout<<"Native objective arrow passed six controls\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
#else
int main() {return 77;}
#endif

#include "halo2/source_objective_waypoint_tu15.hpp"
#include <iostream>
#include <map>
#include <stdexcept>

using namespace halo2;

namespace {
constexpr std::uint32_t descriptor=0x80004000u,hud=0x80008000u,styles=0x80009000u;

void check(bool result,const char* message) {
    if(!result)throw std::runtime_error(message);
}

class Memory final : public SourcePhysicsContactMemory {
    std::map<std::uint32_t,std::byte> bytes_;
public:
    void put(std::uint32_t address,std::uint32_t value,unsigned width=4) {
        for(unsigned i=0;i<width;++i)bytes_[address+i]=std::byte(value>>(8u*i));
    }
    void read(std::uint32_t address,std::span<std::byte> output)const override {
        for(auto& byte:output)byte=bytes_.at(address++);
    }
    void write(std::uint32_t,std::span<const std::byte>)override {
        throw std::runtime_error("Objective occlusion gate wrote into the retained HUD");
    }
    bool requires_occlusion()const {return source_objective_requires_occlusion_tu15(*this,descriptor);}
};

Memory item_count(std::int32_t count) {
    Memory memory;
    memory.put(descriptor+0x44u,std::uint32_t(count));
    return memory;
}
} // namespace

int main() try {
    check(!item_count(-1).requires_occlusion(),"Negative region count opened the HUD data");
    check(!item_count(0).requires_occlusion(),"Empty region count opened the HUD data");

    auto no_hud=item_count(2);
    no_hud.put(0x51df94u,0);
    no_hud.put(descriptor+0x48u,0);
    no_hud.put(descriptor+0x6cu,6);
    check(!no_hud.requires_occlusion(),"Absent HUD globals requested an occlusion query");

    auto memory=item_count(2);
    memory.put(0x51df94u,hud);
    memory.put(hud+0x410u,7);
    memory.put(descriptor+0x48u,0xffffffffu);
    memory.put(descriptor+0x6cu,7);
    check(!memory.requires_occlusion(),"An invalid style opened the style table");

    memory.put(hud+0x414u,styles);
    memory.put(descriptor+0x48u,6);
    const auto hill=styles+6*24u;
    memory.put(hill+0x10u,5,2);
    memory.put(hill+0x12u,5,2);
    check(!memory.requires_occlusion(),"Equal King hill sequences requested an occlusion query");

    const auto second=styles+2*24u;
    memory.put(second+0x10u,0xffffu,2);
    memory.put(second+0x12u,0x0000u,2);
    memory.put(descriptor+0x6cu,2);
    check(memory.requires_occlusion(),"A distinct second style failed to request occlusion");

    memory.put(hill+0x12u,0x8005u,2);
    memory.put(descriptor+0x6cu,3);
    bool read_later_style=false;
    try {(void)memory.requires_occlusion();}
    catch(const std::out_of_range&) {read_later_style=true;}
    check(read_later_style,"First differing style skipped the original later item access");
    std::cout<<"Native objective occlusion admission passed all seven controls\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}

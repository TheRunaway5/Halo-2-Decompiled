#include "halo2/source_objective_waypoint_tu15.hpp"
#include <bit>

namespace halo2 {
namespace {
std::uint32_t read(const SourcePhysicsContactMemory& memory,std::uint32_t address,unsigned width=4) {
    std::array<std::byte,4> bytes{};
    memory.read(address,std::span(bytes).first(width));
    std::uint32_t value{};
    for(unsigned i=0;i<width;++i)value|=std::to_integer<std::uint32_t>(bytes[i])<<(8u*i);
    return value;
}
}

bool source_objective_requires_occlusion_tu15(const SourcePhysicsContactMemory& memory,std::uint32_t descriptor) {
    const auto count=std::bit_cast<std::int32_t>(read(memory,descriptor+0x44u));
    if(count<=0)return false;
    const auto hud=read(memory,0x51df94u);
    bool needs_occlusion=false;
    for(std::int32_t i=0;i<count;++i) {
        const auto kind=std::bit_cast<std::int32_t>(read(memory,descriptor+0x48u+std::uint32_t(i)*0x24u));
        if(!hud || kind<0 || kind>=std::bit_cast<std::int32_t>(read(memory,hud+0x410u)))continue;
        const auto style=read(memory,hud+0x414u)+std::uint32_t(kind)*24u;
        const auto occluded=read(memory,style+0x12u,2);
        const auto visible=read(memory,style+0x10u,2);
        if(occluded!=visible)needs_occlusion=true;
        // 25C484 still reads later items when an earlier sequence differs.
    }
    return needs_occlusion;
}
} // namespace halo2

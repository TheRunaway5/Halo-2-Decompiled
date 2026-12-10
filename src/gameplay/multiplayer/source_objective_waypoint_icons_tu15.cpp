#include "halo2/source_objective_waypoint_tu15.hpp"

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "gameplay/multiplayer/source_objective_waypoint_draw_tu15_internal.hpp"

namespace halo2 {
namespace {
using namespace source_objective_waypoint_draw_tu15_detail;

float offscreen_distance(double squared_distance,float scale,float arrow_height,std::uint16_t& status) {
    float distance;
    asm volatile(
        "fldl %[squared]\n\tfsqrt\n\tfmuls %[scale]\n\tfadds %[height]\n\tfstps %[distance]\n\tfnstsw %[status]"
        : [distance]"=m"(distance),[status]"=m"(status)
        : [squared]"m"(squared_distance),[scale]"m"(scale),[height]"m"(arrow_height)
        : "st");
    return distance;
}

struct AdmittedIcon {
    std::uint32_t payload{},style{};
};
} // namespace

std::optional<SourceObjectiveWaypointIconsTu15> source_objective_waypoint_icons_tu15(
    const SourcePhysicsContactMemory& memory,std::uint32_t descriptor,std::uint32_t draw_record,float arrow_height) {
    const auto word=[&](std::uint32_t at){return read<std::uint32_t>(memory,at);};
    const auto integer=[&](std::uint32_t at){return read<std::int32_t>(memory,at);};
    const auto half=[&](std::uint32_t at){return read<std::int16_t>(memory,at);};
    const auto byte=[&](std::uint32_t at){return read<std::uint8_t>(memory,at);};
    const auto scalar=[&](std::uint32_t at){return read<float>(memory,at);};
    SourceObjectiveWaypointIconsTu15 result;
    const auto count=integer(descriptor+0x44u);
    if(count<=0)return result;
    if(count>int(result.quads.size()))return std::nullopt;
    const auto hud=word(0x51df94u);
    if(!hud)return result;

    std::array<AdmittedIcon,2> icons{};
    for(int index=0;index<count;++index) {
        const auto item=descriptor+0x48u+std::uint32_t(index)*0x24u;
        const auto style_index=integer(item);
        if(style_index<0 || style_index>=integer(hud+0x410u))continue;
        const auto style=word(hud+0x414u)+std::uint32_t(style_index)*0x18u;
        if(word(style+4)==0xffffffffu || word(style+0xc)==0xffffffffu)continue;
        if((byte(draw_record+0x14u) && half(style+0x14u)==-1) ||
            (byte(draw_record+0x16u) && half(style+0x12u)==-1) || half(style+0x10u)==-1)continue;
        icons[result.admitted++]={item+4u,style};
    }
    if(!result.admitted)return result;

    const bool offscreen=byte(draw_record+0x14u)!=0;
    const auto scale=scalar(draw_record+0x20u),one=scalar(0x46a0d0u);
    const auto distance=offscreen
        ?offscreen_distance(read<double>(memory,0x46aa10u),scale,arrow_height,result.x87_status.emplace())
        :add(add(multiply(scale,scalar(0x4500b4u)),arrow_height),one);
    const Vec2 origin{
        add(subtract(0.f,multiply(scalar(draw_record),distance)),scalar(draw_record+8u)),
        add(subtract(0.f,multiply(scalar(draw_record+4u),distance)),scalar(draw_record+0xcu))};

    for(unsigned index=0;index<result.admitted;++index) {
        const auto [payload,style]=icons[index];
        SourceObjectiveQuadTu15 quad;
        quad.bitmap=word(style+4u);
        const auto directory=word(0x4f0414u);
        const auto bitmap=word(directory+(quad.bitmap&0xffffu)*0x10u+8u);
        const auto sequence_index=half(style+(offscreen?0x14u:byte(draw_record+0x16u)?0x12u:0x10u));
        if(sequence_index<0)continue;
        std::uint32_t frame;
        Vec2 pivot;
        if(sequence_index<integer(bitmap+0x3cu)) {
            const auto sequence=word(bitmap+0x40u)+std::uint32_t(sequence_index)*0x3cu;
            quad.frame=std::uint32_t(half(sequence+0x20u));
            frame=word(bitmap+0x48u)+quad.frame*0x74u;
            if(integer(sequence+0x34u)>0) {
                quad.uv=read<decltype(quad.uv)>(memory,word(sequence+0x38u)+8u);
                const auto middle=scalar(0x46a0ccu);
                pivot={multiply(add(quad.uv[1],quad.uv[0]),middle),multiply(add(quad.uv[3],quad.uv[2]),middle)};
            } else {
                pivot={divide(from_int(half(frame+0x10u)),from_int(half(frame+4u))),
                       divide(from_int(half(frame+0x12u)),from_int(half(frame+6u)))};
                quad.uv={0.f,one,0.f,one};
            }
        } else {
            if(sequence_index || integer(bitmap+0x3cu)!=0 || integer(bitmap+0x44u)<=0)continue;
            frame=word(bitmap+0x48u);
            pivot={divide(from_int(half(frame+0x10u)),from_int(half(frame+4u))),
                   divide(from_int(half(frame+0x12u)),from_int(half(frame+6u)))};
            quad.uv={0.f,one,0.f,one};
        }
        if(quad.frame==0xffffffffu)continue;

        auto center=origin;
        if(!offscreen && result.admitted==2) {
            // The second offset follows the number of quads already drawn.
            const auto side=scalar(result.drawn?0x46a0ccu:0x46a0d4u);
            center.x=add(multiply(multiply(scale,side),scalar(0x46a984u)),origin.x);
        }
        const auto height=multiply(from_int(half(frame+6u)),scale);
        const auto width=multiply(from_int(half(frame+4u)),scale);
        const std::array<unsigned,4> u{0,1,1,0},v{2,2,3,3};
        for(unsigned vertex=0;vertex<4;++vertex) {
            quad.positions[vertex*2u]=add(multiply(width,subtract(quad.uv[u[vertex]],pivot.x)),center.x);
            quad.positions[vertex*2u+1u]=add(multiply(height,subtract(quad.uv[v[vertex]],pivot.y)),center.y);
        }
        quad.shader=word(style+0xcu);
        quad.colors=read<decltype(quad.colors)>(memory,payload);
        quad.inputs=read<decltype(quad.inputs)>(memory,0x4f3238u);
        const auto fade=byte(draw_record+0x17u) && half(style+0x14u)==-1
            ?subtract(one,scalar(draw_record+0x18u)):one;
        quad.inputs[0]=0.f;
        quad.inputs[1]=multiply(multiply(scalar(0x4f3290u+word(0x4c66f8u)*4u),scalar(descriptor+0x3cu)),fade);
        quad.inputs[2]=scalar(payload+0x18u);
        quad.inputs[9]=one;
        quad.emblem_player=word(payload+0x1cu);
        result.quads[result.drawn++]=quad;
    }
    return result;
}
} // namespace halo2
#endif

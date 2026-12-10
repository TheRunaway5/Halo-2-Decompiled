#include "halo2/source_objective_waypoint_tu15.hpp"

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "gameplay/multiplayer/source_objective_waypoint_draw_tu15_internal.hpp"

namespace halo2 {
namespace {
using namespace source_objective_waypoint_draw_tu15_detail;

int pixels(float uv_extent,std::int16_t bitmap_extent,float scale) {
    return _mm_cvttss_si32(_mm_set_ss(multiply(multiply(uv_extent,from_int(bitmap_extent)),scale)));
}
} // namespace

SourceObjectiveWaypointArrowTu15 source_objective_waypoint_arrow_tu15(
    const SourcePhysicsContactMemory& memory,std::uint32_t descriptor,std::uint32_t draw_record) {
    const auto word=[&](std::uint32_t at){return read<std::uint32_t>(memory,at);};
    const auto integer=[&](std::uint32_t at){return read<std::int32_t>(memory,at);};
    const auto half=[&](std::uint32_t at){return read<std::int16_t>(memory,at);};
    const auto byte=[&](std::uint32_t at){return read<std::uint8_t>(memory,at);};
    const auto scalar=[&](std::uint32_t at){return read<float>(memory,at);};
    const auto hud=word(0x51df94u);
    if(!hud)return {};
    const auto style_index=integer(descriptor+4);
    if(style_index<0 || style_index>=integer(hud+0x408))return {};
    const auto style=word(hud+0x40c)+std::uint32_t(style_index)*0x24u;
    SourceObjectiveQuadTu15 quad;
    quad.bitmap=word(style+4);
    if(quad.bitmap==0xffffffffu)return {};
    quad.shader=word(style+0xc);
    if(quad.shader==0xffffffffu)return {};
    const auto one=scalar(0x46a0d0u);
    const auto directory=word(0x4f0414u);
    const auto bitmap=word(directory+(quad.bitmap&0xffffu)*0x10u+8u);
    const auto sequence_index=half(style+0x10);
    if(sequence_index<0)return {};
    quad.uv={0.f,one,0.f,one};
    if(sequence_index<integer(bitmap+0x3c)) {
        const auto sequence=word(bitmap+0x40)+std::uint32_t(sequence_index)*0x3cu;
        quad.frame=std::uint32_t(half(sequence+0x20));
        if(word(sequence+0x34))quad.uv=read<decltype(quad.uv)>(memory,word(sequence+0x38)+8);
    } else if(sequence_index!=0 || integer(bitmap+0x3c)!=0 || integer(bitmap+0x44)<=0) {
        return {};
    }
    if(quad.frame==0xffffffffu)return {};
    const auto frame=word(bitmap+0x48)+quad.frame*0x74u;
    const auto bitmap_height=half(frame+6),bitmap_width=half(frame+4);
    const Vec2 direction{scalar(draw_record),scalar(draw_record+4)};
    const auto extension=add(scalar(draw_record+0x10),one);
    const auto scale=scalar(draw_record+0x20);
    const auto height=from_int(pixels(subtract(quad.uv[3],quad.uv[2]),bitmap_height,scale));
    const auto half_width=from_int(pixels(subtract(quad.uv[1],quad.uv[0]),bitmap_width,scale)/2);
    const Vec2 center{scalar(draw_record+8),scalar(draw_record+0xc)};
    const auto height_y=multiply(direction.y,height);
    const auto negative_height_y=subtract(0.f,height_y);
    const auto head_x=add(subtract(0.f,multiply(height,direction.x)),center.x);
    const auto head_y=add(negative_height_y,center.y);
    const auto side_x=multiply(half_width,multiply(extension,subtract(0.f,direction.y)));
    const auto side_y=multiply(half_width,multiply(extension,direction.x));
    const auto negative_x=subtract(0.f,side_x),negative_y=subtract(0.f,side_y);
    quad.positions={add(negative_x,head_x),add(negative_y,head_y),
        add(side_x,head_x),add(side_y,head_y),add(side_x,center.x),add(side_y,center.y),
        add(negative_x,center.x),add(negative_y,center.y)};
    quad.colors=read<decltype(quad.colors)>(memory,descriptor+0x24);
    quad.inputs=read<decltype(quad.inputs)>(memory,0x4f3238u);
    quad.inputs[0]=0.f;
    quad.inputs[3]=scalar(descriptor+0x40);
    quad.inputs[1]=0.f;
    if(byte(descriptor)) {
        quad.inputs[1]=multiply(scalar(0x4f3290u+word(0x4c66f8u)*4u),scalar(descriptor+0x3c));
    } else if(!byte(draw_record+0x14)) {
        const auto remaining=subtract(one,scalar(draw_record+0x18));
        const auto opacity=multiply(remaining,scalar(0x4f3290u+word(0x4c66f8u)*4u));
        quad.inputs[1]=multiply(opacity,scalar(descriptor+0x3c));
    }
    return {quad,height};
}
} // namespace halo2
#endif

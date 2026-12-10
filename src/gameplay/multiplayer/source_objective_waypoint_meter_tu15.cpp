#include "halo2/source_objective_waypoint_tu15.hpp"

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "gameplay/multiplayer/source_objective_waypoint_draw_tu15_internal.hpp"

namespace halo2 {
namespace {
using namespace source_objective_waypoint_draw_tu15_detail;

std::array<float,8> rectangle(float left,float top,float right,float bottom) {
    return {left,top,right,top,right,bottom,left,bottom};
}
}

std::optional<std::array<SourceObjectiveQuadTu15,9>> source_objective_waypoint_meter_tu15(
    const SourcePhysicsContactMemory& memory,std::uint32_t descriptor,std::uint32_t draw_record,
    float arrow_height,std::int32_t admitted_icons) {
    const auto word=[&](std::uint32_t at){return read<std::uint32_t>(memory,at);};
    const auto integer=[&](std::uint32_t at){return read<std::int32_t>(memory,at);};
    const auto byte=[&](std::uint32_t at){return read<std::uint8_t>(memory,at);};
    const auto scalar=[&](std::uint32_t at){return read<float>(memory,at);};
    const auto hud=word(0x51df94u);
    if(!hud)return std::nullopt;
    const auto style_index=integer(descriptor+4u);
    if(style_index<0 || style_index>=integer(hud+0x408u) || !byte(descriptor+1u))return std::nullopt;
    const auto style=word(hud+0x40cu)+std::uint32_t(style_index)*0x24u;
    if(word(style+4u)==0xffffffffu)return std::nullopt;
    SourceObjectiveQuadTu15 piece;
    piece.shader=word(style+0xcu);
    if(piece.shader==0xffffffffu)return std::nullopt;
    piece.bitmap=word(style+0x20u);
    if(piece.bitmap==0xffffffffu || byte(draw_record+0x14u) || !admitted_icons)return std::nullopt;

    const auto scale=scalar(draw_record+0x20u),normal_span=scalar(0x4500b4u);
    const auto one=scalar(0x46a0d0u),half=scalar(0x46a0ccu);
    const auto center_x=scalar(draw_record+8u);
    const auto vertical_half_span=multiply(scale,normal_span);
    const auto center_y=subtract(scalar(draw_record+0xcu),add(add(vertical_half_span,arrow_height),one));
    const auto horizontal_span=admitted_icons>1?scalar(0x46a984u):normal_span;
    const auto horizontal_half_span=add(multiply(scale,horizontal_span),one);
    const auto vertical_border=add(vertical_half_span,one);
    const auto left=subtract(center_x,horizontal_half_span),right=add(horizontal_half_span,center_x);
    const auto top=subtract(center_y,vertical_border),bottom=add(vertical_border,center_y);
    const auto positive=scalar(0x46a11cu),negative=scalar(0x46a448u);

    piece.colors=read<decltype(piece.colors)>(memory,descriptor+0x24u);
    piece.inputs=read<decltype(piece.inputs)>(memory,0x4f3238u);
    const auto opacity=scalar(0x4f3290u+word(0x4c66f8u)*4u);
    const auto fade=byte(descriptor)?opacity:multiply(subtract(one,scalar(draw_record+0x18u)),opacity);
    piece.inputs[0]=0.f;
    piece.inputs[1]=multiply(fade,scalar(descriptor+0x3cu));
    piece.inputs[3]=scalar(descriptor+0x40u);

    std::array<SourceObjectiveQuadTu15,9> quads;
    const std::array<Vec2,4> corners{{{left,top},{right,top},{right,bottom},{left,bottom}}};
    piece.uv={0.f,one,0.f,half};
    for(unsigned index=0;index<corners.size();++index) {
        const auto [x,y]=corners[index];
        const auto outer_x=add(index==1 || index==2?positive:negative,x);
        const auto outer_y=add(index<2?negative:positive,y);
        quads[index]=piece;
        quads[index].positions={outer_x,outer_y,x,outer_y,x,y,outer_x,y};
    }
    piece.uv={0.f,one,half,one};
    const auto outer_top=subtract(top,positive),outer_bottom=add(bottom,positive);
    const auto outer_left=subtract(left,positive),outer_right=add(right,positive);
    const auto lower_left_end=add(subtract(center_x,vertical_half_span),one);
    const auto lower_right_end=add(vertical_half_span,center_x);
    const std::array<std::array<float,8>,5> edges{
        rectangle(left,outer_top,right,top),rectangle(right,top,outer_right,bottom),
        rectangle(left,top,outer_left,bottom),rectangle(left,outer_bottom,lower_left_end,bottom),
        rectangle(right,outer_bottom,lower_right_end,bottom)};
    for(unsigned index=0;index<edges.size();++index) {
        quads[index+corners.size()]=piece;
        quads[index+corners.size()].positions=edges[index];
    }
    return quads;
}
} // namespace halo2
#endif

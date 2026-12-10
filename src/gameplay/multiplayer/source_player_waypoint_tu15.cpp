#include "halo2/source_objective_presentation_tu15.hpp"

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "gameplay/multiplayer/source_objective_waypoint_draw_tu15_internal.hpp"
#include "gameplay/multiplayer/source_objective_waypoint_record_tu15_internal.hpp"
#include "gameplay/multiplayer/source_objective_voice_tu15_internal.hpp"
#include "halo2/detail/native_tu15_arithmetic_environment.hpp"
#include "halo2/native_campaign_object_marker_request_tu15.hpp"
#include "halo2/native_campaign_object_world_point_tu15.hpp"
#include <bit>
#include <stdexcept>

namespace halo2 {
namespace {
using namespace source_waypoint_record_tu15_detail;
using source_objective_waypoint_draw_tu15_detail::divide;
using source_objective_waypoint_draw_tu15_detail::from_int;
using source_objective_waypoint_draw_tu15_detail::subtract;

constexpr Color red{one,0,0}; // 44AB0C
constexpr Color yellow{one,one,0}; // 44AB4C
constexpr Color blue{0,0,one}; // 44AB2C
constexpr Color white{one,one,one}; // 44AADC

std::array<std::uint32_t,3> marker_position(const SourcePhysicsContactMemory& memory,std::uint32_t object,
    NativeTu15PhysicsFrameFp& fp) {
    const auto marker=native_campaign_object_marker_request_value_tu15(memory,object,false,0x04000095u,fp);
    return {marker.value.world[10],marker.value.world[11],marker.value.world[12]};
}

std::uint32_t object_body(const SourcePhysicsContactMemory& memory,std::uint32_t object) {
    const auto pool=read<std::uint32_t>(memory,0x4ecbd0u);
    return read<std::uint32_t>(memory,read<std::uint32_t>(memory,pool+0x44u)+(object&0xffffu)*12u+8u);
}

// 160E50 selects the first registry row with this signed Oddball index.
std::uint32_t oddball_row(const SourcePhysicsContactMemory& memory,std::uint32_t game,std::int16_t index) {
    const auto count=read<std::int32_t>(memory,game+0xc18u);
    for(int i=0;i<count;++i) {
        const auto row=game+0xc1cu+std::uint32_t(i)*16u;
        if(read<std::int16_t>(memory,row+4u)==index)return row;
    }
    return 0;
}

Color oddball_color(const SourcePhysicsContactMemory& memory,std::uint32_t row,std::uint32_t players,
    bool teams,Color view_color) {
    if(!row)return neutral_color;
    const auto owner=read<std::uint32_t>(memory,row+0xcu);
    if(owner==no_datum)return neutral_color;
    if(!teams)return view_color;
    return team_color(memory,read<std::int8_t>(memory,players+(owner&0xffffu)*0x21cu+0xc0u));
}

// 1A8FD0 selects the first held weapon whose authored engine subtype is 2.
std::optional<Icon> carried_oddball_icon(const SourcePhysicsContactMemory& memory,std::uint32_t game,
    std::uint32_t players,std::uint32_t unit,Color view_color) {
    if(unit==no_datum)return {};
    const auto body=object_body(memory,unit);
    const auto tags=read<std::uint32_t>(memory,0x4f0414u);
    for(unsigned slot=0;slot<4;++slot) {
        const auto weapon=read<std::uint32_t>(memory,body+0x218u+slot*4u);
        if(weapon==no_datum)continue;
        const auto weapon_body=object_body(memory,weapon);
        const auto tag=read<std::uint32_t>(memory,weapon_body);
        const auto definition=read<std::uint32_t>(memory,tags+(tag&0xffffu)*16u+8u);
        if(read<std::int16_t>(memory,definition+0x290u)!=2)continue;
        const auto index=read<std::int16_t>(memory,weapon_body+0x17eu);
        const auto color=oddball_color(memory,oddball_row(memory,game,index),players,true,view_color);
        return Icon{5,color,color};
    }
    return {};
}

void append_standalone_oddballs(const SourcePhysicsContactMemory& memory,std::uint32_t game,
    std::uint32_t players,std::uint32_t viewer,std::int16_t count,std::int16_t indicator,bool teams,Color view_color,
    NativeTu15PhysicsFrameFp& fp,std::vector<SourceObjectiveWaypointTu15>& waypoints) {
    if(indicator!=0 && indicator!=1)return;
    for(int i=0;i<count;++i) {
        const auto row=oddball_row(memory,game,std::int16_t(i));
        if(!row)continue;
        const auto owner=read<std::uint32_t>(memory,row+0xcu);
        if(owner!=no_datum) {
            if(indicator==1 || !viewer)continue;
            const auto carrier=players+(owner&0xffffu)*0x21cu;
            if(read<std::int8_t>(memory,carrier+0xc0u)==read<std::int8_t>(memory,viewer+0xc0u))continue;
        }
        const auto ball=read<std::uint32_t>(memory,row);
        const auto body=object_body(memory,ball);
        Descriptor descriptor;
        descriptor.unclamped_opacity=1;
        // FCE50 uses the inventory owner's marker for a held ball and BBE00
        // for a loose ball, including its actual attachment transform.
        descriptor.position=read<std::uint8_t>(memory,body+0x12cu)&1u
            ?marker_position(memory,read<std::uint32_t>(memory,body+0x154u),fp)
            :native_campaign_object_world_point_value_tu15(memory,ball,fp);
        descriptor.height=descriptor.maximum_lift=0x3dcccccdu; // 46A178
        descriptor.ignored_object=ball;
        const auto color=oddball_color(memory,row,players,teams,view_color);
        descriptor.arrow_primary=descriptor.arrow_secondary=descriptor.icon_primary=descriptor.icon_secondary=color;
        descriptor.icon_style=5;
        append(waypoints,descriptor);
    }
}

Color status_color(std::int8_t status,Color view_color) {
    switch(status) {
    case 0: return view_color;
    case 1: return yellow;
    case 2: return white;
    case 4: return blue;
    case 5: return neutral_color;
    default: return red;
    }
}

bool opposing_memberships(std::int8_t viewer,std::int8_t target,std::optional<std::uint16_t> role_memberships) {
    if(viewer==target)return false;
    if(!role_memberships || !*role_memberships)return true;
    // 198680 uses x86 shift counts, including signed membership bytes.
    const auto viewer_bit=1u<<(std::uint32_t(viewer)&31u);
    const auto target_bit=1u<<(std::uint32_t(target)&31u);
    return (*role_memberships&(viewer_bit|target_bit))!=0;
}

std::uint32_t text_height(std::optional<std::array<std::int16_t,3>> font_metrics) {
    const auto height=font_metrics?int((*font_metrics)[0])+(*font_metrics)[1]+(*font_metrics)[2]:10;
    const auto metrics=std::bit_cast<std::int16_t>(std::uint16_t(height));
    return std::bit_cast<std::uint32_t>(from_int(metrics));
}

std::optional<Descriptor> player_waypoint(const SourcePhysicsContactMemory& memory,std::uint32_t game,
    std::uint32_t target,std::uint32_t unit,Color view_color,std::uint32_t text_height,bool talking,
    NativeTu15PhysicsFrameFp& fp) {
    const auto status=game+0x558u+(target&0xffffu)*24u;
    Descriptor descriptor;
    descriptor.height=0x3d4ccccdu; // Original 46A12C.
    descriptor.text_height=text_height;
    descriptor.ignored_object=unit;
    descriptor.emblem_player=target;
    if(unit!=no_datum) {
        const auto state=read<std::int8_t>(memory,status+0x14u);
        descriptor.position=marker_position(memory,unit,fp);
        descriptor.unclamped_opacity=state!=0;
        // 1651AB queries the marked slot's voice activity. A speaking player
        // reaches 165222 and receives its white accent and visibility byte.
        descriptor.always_opacity=talking || state!=0;
        descriptor.arrow_primary=view_color;
        descriptor.arrow_secondary=talking?white:status_color(state,view_color);
        descriptor.icon_style=3;
        return descriptor;
    }

    if(!read<std::uint8_t>(memory,status))return {};
    const auto ticks=read<std::int16_t>(memory,status+0x10u);
    if(!ticks)return {};
    const auto remaining=read<std::int16_t>(memory,status+0x12u);
    descriptor.position=read<decltype(descriptor.position)>(memory,status+4u);
    descriptor.arrow_primary=descriptor.arrow_secondary=descriptor.icon_primary=descriptor.icon_secondary=red;
    descriptor.meter_fraction=std::bit_cast<std::uint32_t>(subtract(1.f,divide(from_int(remaining),from_int(ticks))));
    descriptor.icon_style=4;
    return descriptor;
}
}

bool source_waypoint_record_tu15_detail::write_ctf_ally_waypoint(
    SourcePhysicsContactMemory& memory,std::uint32_t destination,std::uint32_t target,
    const std::array<std::uint32_t,2>& font_headers,SourcePhysicsFactoryFloatingPoint control) {
    const auto word=[&](std::uint32_t address){return read<std::uint32_t>(memory,address);};
    const auto game=word(0x4f63b8u);
    const auto players=word(word(0x4f54f4u)+0x44u);
    const auto unit=word(players+(target&0xffffu)*0x21cu+0x2cu);
    const auto view=word(0x4c66f8u);
    const auto viewer=view==no_datum?no_datum:word(word(0x4f54f0u)+0xcu+view*4u);
    const auto color=viewer==no_datum?spartan_view_color:
        viewer_color(read<std::uint8_t>(memory,players+(viewer&0xffffu)*0x21cu+0x88u));
    const auto font=font_headers[read<std::int32_t>(memory,0x4c686cu)<=1];
    std::optional<std::array<std::int16_t,3>> metrics;
    if(font)metrics=read<std::array<std::int16_t,3>>(memory,font+4u);
    NativeTu15PhysicsFrameFp fp{control.x87_control_word,0,control.mxcsr};
    detail::NativeTu15ArithmeticEnvironment environment(fp);
    const auto talking=unit!=no_datum && original_waypoint_talker(memory,target&0xffffu);
    const auto record=player_waypoint(memory,game,target,unit,color,text_height(metrics),talking,fp);
    if(!record)return false;
    const auto bytes=std::as_bytes(std::span(&*record,1));
    memory.write(destination,bytes.first(2));
    memory.write(destination+4u,bytes.subspan(4));
    return true;
}

void source_append_objective_player_waypoints_tu15(const SourcePhysicsContactMemory& memory,std::uint32_t player,
    std::optional<std::array<std::int16_t,3>> font_metrics,SourcePhysicsFactoryFloatingPoint control,
    std::vector<SourceObjectiveWaypointTu15>& waypoints,std::optional<std::uint16_t> online_talkers) {
    const auto word=[&](std::uint32_t address){return read<std::uint32_t>(memory,address);};
    const auto game=word(0x4f63b8u);
    if(!game)return;
    const auto type=word(game+0xc14u);
    const bool oddball=type==3u;
    const bool juggernaut=type==7u;
    if(type!=2u && !oddball && type!=4u && !juggernaut && type!=8u)return;
    if(!oddball && player==no_datum)return;
    const auto engine=word(0x56dfa0u+type*4u);
    if(engine) {
        const auto methods=word(engine);
        if(type==2u && word(methods+14u*4u)!=0x25bb60u)
            throw std::runtime_error("Slayer waypoint has a different registered slot 14 owner");
        if(oddball && word(methods+14u*4u)!=0x2c6550u)
            throw std::runtime_error("Oddball waypoint has a different registered slot 14 owner");
        if(juggernaut && word(methods+14u*4u)!=0x198790u)
            throw std::runtime_error("Juggernaut waypoint has a different registered slot 14 owner");
        if(word(methods+27u*4u)!=(juggernaut?0x198680u:0x25bc70u))
            throw std::runtime_error("Objective player waypoint has a different registered membership predicate");
    }
    if(oddball && !engine)return;
    const auto pool=word(0x4f54f4u);
    const auto rows=word(pool+0x44u);
    const auto count=word(pool+0x38u);
    const auto index=player&0xffffu;
    if(count>16 || (player!=no_datum && index>=count) || word(pool+0x24u)!=0x21cu)
        throw std::runtime_error("Objective player waypoint requires the original player pool layout");
    const auto viewer=player==no_datum?0u:rows+index*0x21cu;
    const auto role_bank=juggernaut?word(0x51df9cu):0u;
    if(juggernaut && (read<std::uint16_t>(memory,role_bank)&(1u<<index)))return;
    const auto color=viewer?viewer_color(read<std::uint8_t>(memory,viewer+0x88u)):spartan_view_color;
    NativeTu15PhysicsFrameFp fp{control.x87_control_word,0,control.mxcsr};
    detail::NativeTu15ArithmeticEnvironment environment(fp);
    std::int16_t indicator{};
    if(oddball) {
        const auto options=word(0x4f3218u);
        const auto teams=bool(read<std::uint8_t>(memory,options+0x184u)&1u);
        indicator=read<std::int16_t>(memory,options+0x236u);
        append_standalone_oddballs(memory,game,rows,viewer,read<std::int16_t>(memory,options+0x230u),
            indicator,teams,color,fp,waypoints);
        if(!teams)return;
    }
    if(!viewer || word(viewer+0x2cu)==no_datum)return;

    const auto bitmap=word(word(pool+0x48u));
    const auto membership=read<std::int8_t>(memory,viewer+0xc0u);
    const auto role_memberships=juggernaut && engine
        ?std::optional(read<std::uint16_t>(memory,role_bank+2u)):std::nullopt;
    const auto label_height=text_height(font_metrics);

    // 1A8E50 skips retired rows. Registered slot 27 identifies opponents
    // before the remaining players reach 164FD0.
    for(unsigned slot=0;slot<count;++slot) {
        if(!(bitmap&(1u<<slot)))continue;
        const auto row=rows+slot*0x21cu;
        if(read<std::uint8_t>(memory,row+2u)&2u)continue;
        const auto target=(std::uint32_t(read<std::uint16_t>(memory,row))<<16u)|slot;
        if(target==player || (engine && opposing_memberships(
            membership,read<std::int8_t>(memory,row+0xc0u),role_memberships)))continue;
        const auto unit=word(row+0x2cu);
        // A retained original online world must supply its actual voice
        // owner before a live player can enter the 53780 branch.
        if(unit!=no_datum && !online_talkers && retained_online_voice(memory))
            throw std::runtime_error("Objective player waypoint requires its actual online voice owner");
        const bool talking=(online_talkers.value_or(0)&(1u<<slot))!=0;
        if(auto descriptor=player_waypoint(memory,game,target,unit,color,label_height,talking,fp)) {
            const auto ball=oddball && indicator!=3?carried_oddball_icon(memory,game,rows,unit,color):std::nullopt;
            if(ball) {
                descriptor->unclamped_opacity=1;
                ++descriptor->icon_count;
            }
            append(waypoints,*descriptor,ball);
        }
    }
}
} // namespace halo2
#else
#include "gameplay/multiplayer/source_objective_waypoint_record_tu15_internal.hpp"
#include <stdexcept>
namespace halo2 {
bool source_waypoint_record_tu15_detail::write_ctf_ally_waypoint(
    SourcePhysicsContactMemory&,std::uint32_t,std::uint32_t,const std::array<std::uint32_t,2>&,
    SourcePhysicsFactoryFloatingPoint) {
    throw std::runtime_error("Native player waypoint requires the original x87 and SSE backend");
}
void source_append_objective_player_waypoints_tu15(const SourcePhysicsContactMemory&,std::uint32_t,
    std::optional<std::array<std::int16_t,3>>,SourcePhysicsFactoryFloatingPoint,std::vector<SourceObjectiveWaypointTu15>&,
    std::optional<std::uint16_t>) {
    throw std::runtime_error("Native player waypoint requires the original x87 and SSE backend");
}
}
#endif

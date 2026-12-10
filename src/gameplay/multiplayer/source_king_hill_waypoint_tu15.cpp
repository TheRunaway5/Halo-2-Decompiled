#include "halo2/source_objective_presentation_tu15.hpp"
#include "halo2/native_campaign_object_world_point_tu15.hpp"
#include "halo2/source_king_visual.hpp"
#include <bit>
#include <stdexcept>

namespace halo2 {
namespace {
std::uint32_t read_word(const SourcePhysicsContactMemory& memory,std::uint32_t address,unsigned width=4) {
    std::array<std::byte,4> bytes{};
    memory.read(address,std::span(bytes).first(width));
    std::uint32_t result{};
    for(unsigned i=0;i<width;++i)result|=std::to_integer<std::uint32_t>(bytes[i])<<(8u*i);
    return result;
}

// 83050 takes the team RGB table from matg's mulg universal row.
std::optional<SourceKingColor> king_team_color(const SourcePhysicsContactMemory& memory,std::int8_t membership) {
    const auto globals=read_word(memory,0x4ecc1cu);
    const auto datum=read_word(memory,globals+0x16cu);
    if(datum==0xffffffffu)return {};
    const auto tags=read_word(memory,0x4f0414u);
    const auto mulg=read_word(memory,tags+(datum&0xffffu)*16u+8u);
    const auto universal=read_word(memory,mulg+4u);
    if(membership<0)return {};
    const auto count=std::bit_cast<std::int32_t>(read_word(memory,universal+0x10u));
    if(membership>=count)return {};
    const auto row=read_word(memory,universal+0x14u)+std::uint32_t(membership)*12u;
    return SourceKingColor{read_word(memory,row),read_word(memory,row+4u),read_word(memory,row+8u)};
}
} // namespace

std::optional<SourceObjectiveWaypointTu15> source_king_hill_waypoint_tu15(
    const SourcePhysicsContactMemory& memory,std::uint32_t player,SourcePhysicsFactoryFloatingPoint fp) {
    if(player==0xffffffffu)return {};
    const auto globals=read_word(memory,0x4f63b8u);
    if(!globals || read_word(memory,globals+0xc14u)!=4u)return {};
    const auto engine=read_word(memory,0x56dfa0u+4u*4u);
    if(!engine)return {};
    if(read_word(memory,read_word(memory,engine)+14u*4u)!=0x2c7630u)
        throw std::runtime_error("King waypoint has a different registered slot 14 owner");

    // 2C7652 passes the registered King bank to 2C8490. Its signed count
    // rejects missing geometry before it asks for any player or palette data.
    const auto hill=read_word(memory,0x52d8a0u);
    if(!hill)throw std::runtime_error("King waypoint has no initialized hill bank");
    SourceKingState state;
    state.marker_count=std::bit_cast<std::int32_t>(read_word(memory,hill+0x60u));
    if(state.marker_count<4 || (state.marker_count&1))return {};
    for(unsigned i=0;i<3;++i)state.center[i]=std::bit_cast<float>(read_word(memory,hill+0x164u+i*4u));
    state.radius=std::bit_cast<float>(read_word(memory,hill+0x170u));
    state.occupants=std::uint16_t(read_word(memory,hill+0x1a8u,2));

    SourceKingColorInput color;
    color.hill_occupants=state.occupants;
    color.local_player=player;
    // Projection uses the actual rendering view. The record producer uses
    // its index only to resolve this view's player and to distinguish NONE.
    color.render_view=0;
    const auto options=read_word(memory,0x4f3218u);
    color.team_mode=(read_word(memory,options+0x184u,1)&1u)!=0;
    const auto pool=read_word(memory,0x4f54f4u);
    const auto capacity=read_word(memory,pool+0x20u),high_water=read_word(memory,pool+0x38u);
    const auto slot=player&0xffffu;
    if(capacity>color.players.size() || high_water>capacity || slot>=capacity || read_word(memory,pool+0x24u)!=0x21cu)
        throw std::runtime_error("King waypoint has a different original player pool layout");
    const auto rows=read_word(memory,pool+0x44u);
    const auto bitmap=read_word(memory,pool+0x48u);
    color.occupied_players=std::uint16_t(read_word(memory,bitmap)&((1u<<high_water)-1u));
    // Color's 1A8F10 skips NONE units. It does not use the ordinary-player
    // flag-bit gate. Raw recipient lookup deliberately ignores the salt.
    const auto slots=color.occupied_players|(1u<<slot);
    for(unsigned i=0;i<capacity;++i)if(slots&(1u<<i)) {
        const auto row=rows+i*0x21cu;
        color.players[i]={read_word(memory,row+0x2cu),
            std::bit_cast<std::int8_t>(std::uint8_t(read_word(memory,row+0xc0u,1))),
            std::uint8_t(read_word(memory,row+0x88u,1))};
    }

    auto position_fp=NativeTu15PhysicsFrameFp{fp.x87_control_word,0,fp.mxcsr};
    const SourceKingPosition position=[&](std::uint32_t unit) {
        return std::bit_cast<std::array<float,3>>(native_campaign_object_world_point_value_tu15(memory,unit,position_fp));
    };
    SourceObjectiveWaypointTu15 waypoint;
    if(!source_king_hill_marker_with_team_color(state,0,player,color,
        [&](std::int8_t membership){return king_team_color(memory,membership);},position,waypoint.bytes))return {};
    return waypoint;
}
} // namespace halo2

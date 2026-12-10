#include "halo2/source_objective_presentation_tu15.hpp"
#include "halo2/raw_datum_pool.hpp"
#include "gameplay/multiplayer/source_objective_waypoint_record_tu15_internal.hpp"
#include <stdexcept>

namespace halo2 {

std::vector<SourceObjectiveWaypointTu15> source_territory_waypoints_tu15(
    const SourcePhysicsContactMemory& memory,std::uint32_t player) {
    using namespace source_waypoint_record_tu15_detail;
    const auto word=[&](std::uint32_t address){return read<std::uint32_t>(memory,address);};
    const auto globals=word(0x4f63b8u);
    if(!globals || word(globals+0xc14u)!=8u)return {};
    const auto engine=word(0x56dfa0u+8u*4u);
    if(!engine)return {};
    if(word(word(engine)+14u*4u)!=0x2c9720u)
        throw std::runtime_error("Territory waypoint has a different registered slot 14 owner");

    const auto bank=word(0x52d8a4u);
    if(!bank)throw std::runtime_error("Territory waypoint has no initialized territory bank");
    const auto count=read<std::int16_t>(memory,bank+0x114u);
    if(count<=0)return {};
    if(count>8)throw std::runtime_error("Territory waypoint exceeds the original eight regions");

    std::array<std::byte,4> lookup_bytes{};
    const SourceRawDatumPoolServices lookup{.read=[&](std::uint32_t address,std::size_t size) {
        auto bytes=std::span(lookup_bytes).first(size);
        memory.read(address,bytes);
        return std::span<const std::byte>(bytes);
    }};
    std::vector<SourceObjectiveWaypointTu15> waypoints;
    waypoints.reserve(count);
    for(unsigned index=0;index<unsigned(count);++index) {
        const auto marker=read<std::int16_t>(memory,bank+0x60u+index*2u);
        if(marker==-1)continue;
        const auto scenario=word(0x4ecc20u);
        if(marker<0 || unsigned(marker)>=word(scenario+0x118u))
            throw std::runtime_error("Territory waypoint lost its authored scenario marker");
        const auto owner=word(bank+0x70u+index*4u);
        const auto players=word(0x4f54f4u);
        const auto owner_row=source_raw_datum_lookup(players,owner,lookup);

        // 2C9690 uses neutral gray with no viewer or valid owner. In FFA
        // it selects the current view's species color instead of a team tint.
        Color color=neutral_color;
        if(player!=no_datum && owner_row) {
            if(read<std::uint8_t>(memory,word(0x4f3218u)+0x184u)&1u) {
                color=team_color(memory,read<std::int8_t>(memory,owner_row+0xc0u));
            } else {
                const auto viewer=word(players+0x44u)+(player&0xffffu)*0x21cu;
                const auto appearance=read<std::uint8_t>(memory,viewer+0x88u);
                color=viewer_color(appearance);
            }
        }

        Descriptor descriptor;
        descriptor.position=read<decltype(descriptor.position)>(memory,word(scenario+0x11cu)+unsigned(marker)*32u);
        descriptor.height=owner_row?0x3ecccccd:0; // Original 46A240, only with a valid full owner datum.
        descriptor.maximum_lift=0x3dcccccdu; // 46A178
        descriptor.arrow_primary=descriptor.arrow_secondary=descriptor.icon_primary=descriptor.icon_secondary=color;
        descriptor.icon_style=7;
        descriptor.icon_brightness=one;
        append(waypoints,descriptor);
    }
    return waypoints;
}
} // namespace halo2

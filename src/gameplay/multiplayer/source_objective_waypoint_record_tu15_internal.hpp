#pragma once
#include "halo2/source_objective_presentation_tu15.hpp"
#include <cstring>

namespace halo2::source_waypoint_record_tu15_detail {
using Color = std::array<std::uint32_t,3>;
inline constexpr std::uint32_t no_datum=0xffffffffu;
inline constexpr std::uint32_t one=0x3f800000u;
inline constexpr Color neutral_color{0x3f000000u,0x3f000000u,0x3f000000u}; // 44AAEC
inline constexpr Color spartan_view_color{0x3eeaeaebu,0x3f3ababbu,one}; // 4751E4
inline constexpr Color elite_view_color{0x3f4ececfu,0x3f0f8f90u,0x3f5ededfu}; // 4751F4

template<class Value>Value read(const SourcePhysicsContactMemory& memory,std::uint32_t address) {
    Value value{};
    memory.read(address,std::as_writable_bytes(std::span(&value,1)));
    return value;
}

inline Color viewer_color(std::uint8_t appearance) {
    return appearance==1 || appearance==3 ? elite_view_color : spartan_view_color;
}

inline Color team_color(const SourcePhysicsContactMemory& memory,std::int8_t membership) {
    constexpr Color fallback{one,0x3ed1eb85u,0x3f333333u}; // 474C94 -> 44AB6C
    const auto word=[&](std::uint32_t address){return read<std::uint32_t>(memory,address);};
    const auto palette=word(word(0x4ecc1cu)+0x16cu);
    if(palette==no_datum)return fallback;
    const auto mulg=word(word(0x4f0414u)+(palette&0xffffu)*16u+8u);
    const auto universal=word(mulg+4u);
    if(membership<0 || membership>=read<std::int32_t>(memory,universal+0x10u))return fallback;
    return read<Color>(memory,word(universal+0x14u)+std::uint32_t(membership)*12u);
}

struct Icon {
    std::uint32_t style{};
    Color primary{},secondary{};
    std::uint32_t brightness{},emblem_player{no_datum};
};
static_assert(sizeof(Icon)==0x24);

struct Descriptor {
    std::uint8_t unclamped_opacity{},always_opacity{};
    std::uint16_t padding{};
    std::uint32_t arrow_style{1};
    std::array<std::uint32_t,3> position{};
    std::uint32_t height{},maximum_lift{},text_height{},ignored_object{no_datum};
    Color arrow_primary{},arrow_secondary{};
    std::uint32_t opacity{one},meter_fraction{one},icon_count{1},icon_style{};
    Color icon_primary{},icon_secondary{};
    std::uint32_t icon_brightness{},emblem_player{no_datum};
};
static_assert(sizeof(Descriptor)==0x6c);
static_assert(offsetof(Descriptor,icon_count)==0x44);
static_assert(offsetof(Descriptor,icon_brightness)==0x64);

// The player descriptor child at 24B20D, including the original voice query.
bool write_ctf_ally_waypoint(SourcePhysicsContactMemory&,std::uint32_t destination,
    std::uint32_t target,const std::array<std::uint32_t,2>& font_headers,SourcePhysicsFactoryFloatingPoint);

inline void append(std::vector<SourceObjectiveWaypointTu15>& waypoints,const Descriptor& descriptor,
    const std::optional<Icon>& second={}) {
    auto& waypoint=waypoints.emplace_back();
    std::memcpy(waypoint.bytes.data(),&descriptor,sizeof(descriptor));
    if(second)std::memcpy(waypoint.bytes.data()+sizeof(descriptor),&*second,sizeof(Icon));
}
}

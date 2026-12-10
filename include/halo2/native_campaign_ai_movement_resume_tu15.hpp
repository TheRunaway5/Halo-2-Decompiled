#pragma once
#include "halo2/native_campaign_ai_area_perform_tu15.hpp"
#include <array>
#include <bit>

namespace halo2 {
// The ordinary TU1.5 actor path enters via 1FBED6 with a 1FBEDB return.
bool native_campaign_ai_waypoint_call_tu15(const SourcePhysicsContactMemory &,
    const SourcePhysicsContactRuntimeCall &,const SourcePhysicsWorldRuntimeAbi &);
namespace campaign_ai_movement_resume_detail {
inline std::uint32_t read(const SourcePhysicsContactMemory &memory,std::uint32_t address,unsigned width=4) {
    std::array<std::byte,4> bytes{};
    memory.read(address,std::span(bytes).first(width));
    std::uint32_t value{};
    for(unsigned i=0;i<width;++i)value|=std::to_integer<std::uint32_t>(bytes[i])<<(i*8u);
    return value;
}
inline std::int8_t signed_byte(std::uint32_t value){return std::bit_cast<std::int8_t>(std::uint8_t(value));}
inline std::int16_t signed_word(std::uint32_t value){return std::bit_cast<std::int16_t>(std::uint16_t(value));}
}

// Admits the source 1FBB80 ground-vehicle branch at a final waypoint.
inline bool native_campaign_ai_ground_vehicle_waypoint_tu15_admits(
    const SourcePhysicsContactMemory &memory,std::uint32_t datum) {
    using campaign_ai_movement_resume_detail::signed_byte;
    using campaign_ai_movement_resume_detail::signed_word;
    const auto r=[&](std::uint32_t at,unsigned width=4){return campaign_ai_movement_resume_detail::read(memory,at,width);};
    constexpr std::uint32_t none=0xffffffffu;
    const auto row=r(r(0x5020c8u)+0x44u)+(datum&0xffffu)*0x888u;
    if(r(row+0x270u,2) || r(row+0x229u,1) || r(row+0x605u,1) || r(row+0x456u,1) || !r(row+0x5d2u,1) ||
       r(row+0x504u,2)!=1u || !r(row+0x50cu,1) || !r(row+0x538u,1) ||
       signed_byte(r(row+0x53au,1))<int(signed_byte(r(row+0x539u,1)))-1 ||
       signed_word(r(row+0x41cu,2))>=3 || signed_word(r(row+0x5e8u,2))>5)return false;
    const auto unit=r(row+0x18u);
    if(unit==none)return false;
    const auto rows=r(r(0x4ecbd0u)+0x44u),header=rows+(unit&0xffffu)*12u;
    if(r(header+3u,1)!=1u)return false;
    const auto body=r(header+8u);
    if(r(body+0xaau,1)!=1u)return false;
    if(signed_word(r(row+0x61eu,2))<=0 && !r(row+0x480u,1) &&
       (r(body+0x212u,1)!=0xffu || (r(row+0x268u,1) && r(row+0x274u)!=none)))return false;
    auto character=r(row+0x54u);
    if(character==none)return true;
    if(r(row+0x858u)!=none)return false;
    const auto squad=r(row+0x30u);
    if(squad!=none) {
        const auto squad_rows=r(r(0x52be7cu)+0x44u);
        if(r(squad_rows+(squad&0xffffu)*0x98u+0x2au,2)!=0xffffu)return false;
    }
    const auto tags=r(0x4f0414u);
    do {
        const auto tag=r(tags+(character&0xffffu)*16u+8u);
        if(!tag || std::bit_cast<std::int32_t>(r(tag+0xacu))>0)return false;
        character=r(tag+8u);
    } while(character!=none);
    return true;
}
// Ordinary 1FBB80 biped dispatch whose active navigation selects link type 6.
bool native_campaign_ai_biped_link_waypoint_tu15_admits(
    const SourcePhysicsContactMemory &,std::uint32_t actor);
// 1EBBD0: ECX actor, XMM0.low REAL radius, RET. 1FB4F0: EAX actor,
// stack REAL radius, AL reached, RET4. The arrival test consumes actual
// actor points/path progress and unit velocity; it does not move a unit.
// 200A40: EAX actor, stack action-request byte, RET4. Ordinary command
// modes are native; navigation-link/action children refuse by source name.
// 1FB3C0: EAX actor, AL waypoint advanced, RET. The final waypoint can
// launch the original request-one movement resume.
// 218EB0/218F60 expose their native difference calculations for proof.
// 26C7A0 and 26C800 expose the projected point and optional direction for
// the flying route. Their typed caller consumes AL and the retained FP state.
void native_campaign_ai_movement_resume_call_tu15(SourcePhysicsContactMemory &,
    std::uint32_t entry,SourcePhysicsWorldRuntimeAbi &,
    const NativeCampaignAiPerformServicesTu15 & = {},
    const SourcePhysicsContactRecordObserver & = {});
}

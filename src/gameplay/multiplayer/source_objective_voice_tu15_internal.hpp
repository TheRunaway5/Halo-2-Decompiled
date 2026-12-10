#pragma once

#include "gameplay/multiplayer/source_objective_waypoint_record_tu15_internal.hpp"
#include <stdexcept>

namespace halo2::source_waypoint_record_tu15_detail {

// Call gate at 16518A. The service at 53780 is also used by other callers
// whose enclosing mode check differs.
inline bool retained_online_voice(const SourcePhysicsContactMemory& memory) {
    return read<std::uint8_t>(memory,0x4d61d8u) && read<std::uint8_t>(memory,0x48377cu) &&
        read<std::uint32_t>(memory,0x4d60a8u)==1u;
}

inline std::uint32_t voice_session(const SourcePhysicsContactMemory& memory) {
    const auto mode=read<std::uint32_t>(memory,0x4d60acu);
    if((mode!=1u && mode!=2u) || !read<std::uint8_t>(memory,0x535f00u))return 0;
    const auto owner=read<std::uint32_t>(memory,mode==1u?0x535f34u:0x535f3cu);
    if(!read<std::uint32_t>(memory,owner+0x741cu) || read<std::uint32_t>(memory,owner+0x4cu)==no_datum)
        return 0;
    return owner;
}

inline bool remote_talker(const SourcePhysicsContactMemory& memory,std::uint32_t slot) {
    const auto word=[&](std::uint32_t address){return read<std::uint32_t>(memory,address);};
    // 55DE0 calls 33CEF8/33CA7E for remote voice. The optional decoder
    // component is registered at +0x48 by 5649A using startup table 535EEC.
    if(!(read<std::uint8_t>(memory,0x483784u)&4u))return false;
    const auto component=word(word(0x483788u)+0x48u);
    if(!component)return false;
    if(word(word(component)+0x48u)!=0x33dbc3u)
        throw std::runtime_error("Original objective voice has an unowned remote activity method");

    // 33DBC3 calls the 33D73F roster lookup with the sign-extended
    // player slot as the two-dword key. The third forwarded dword is unused.
    const auto high=(slot&0x80000000u)?0xffffffffu:0u;
    const auto count=word(component+0x14u);
    if(!count)return false;
    const auto roster=word(component+0x20u);
    for(std::uint32_t i=0;i<count;++i) {
        const auto row=word(roster+i*4u);
        if(word(row)==slot && word(row+4u)==high)
            return word(row+0x4cu)!=0;
    }
    return false;
}

inline bool original_waypoint_talker(const SourcePhysicsContactMemory& memory,std::uint32_t slot) {
    if(!retained_online_voice(memory))return false;
    const auto word=[&](std::uint32_t address){return read<std::uint32_t>(memory,address);};
    // 54D10 intersects registered players with the selected session's
    // local peer ID. 54C10 then resolves the matched local voice seat.
    if(const auto session=voice_session(memory);session && slot<16u) {
        const auto row=session+0x1120u+slot*0x13cu;
        if((word(session+0x111cu)&(1u<<slot)) && word(row+0xcu)==word(session+0x72d8u)) {
            const auto seat=word(row+0x14u);
            return seat!=no_datum && read<std::uint8_t>(memory,0x483804u+seat)!=0;
        }
    }
    return remote_talker(memory,slot);
}

} // namespace halo2::source_waypoint_record_tu15_detail

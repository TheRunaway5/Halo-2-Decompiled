#pragma once
#include "halo2/cache.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <span>
#include <vector>

namespace halo2 {
// Native snapshot presentation history. The host observes the original
// 18CEFC caller even when no SDL device or local player exists.
inline constexpr std::size_t multiplayer_sound_event_capacity=64;
struct MultiplayerSoundEventTu15 {
    std::uint64_t serial{},tick{};
    std::uint32_t sound=0xffffffffu;
    std::array<std::byte,160> raw{};
    bool operator==(const MultiplayerSoundEventTu15 &)const=default;
};

// The caller reuses stack storage. Only transfer operands consumed by
// source_impulse and its location/effect owners. In particular +08, +54
// and the unused parts of the location can contain host-local addresses.
inline std::optional<std::array<std::byte,160>> multiplayer_sound_payload_tu15(
        std::span<const std::byte,160> bytes,bool include_unit_marker=false) {
    const Bytes raw(bytes);
    const auto flags=raw.u32(0),type=include_unit_marker?1u:std::to_integer<unsigned>(bytes[15])&15u;
    const auto location=raw.u16(0xc);
    const auto finite=[&](unsigned offset){return std::isfinite(raw.f32(offset));};
    // Zoom and loop controllers have their own replicated records. Centered
    // cues require an attached unit. FP channel clocks own relative sounds.
    if((flags&0x10u) || type>1 || (!type && !(flags&8u)) ||
       !finite(0x10) || raw.f32(0x10)<0 || !finite(0x14))return {};
    if((flags&8u) && (raw.u32(0x50)==0xffffffffu || !(raw.u32(0x50)>>16) ||
        (raw.u32(0x50)&65535u)>=2048))return {};
    std::array<std::byte,160> result{};
    const auto copy=[&](unsigned offset,unsigned size) {
        std::copy_n(bytes.begin()+offset,size,result.begin()+offset);
    };
    copy(0,4);
    copy(0xc,2);
    result[15]=std::byte(type);
    copy(0x10,8);
    if(type) {
        for(auto offset:{0x18,0x1c,0x20,0x28,0x2c,0x30})if(!finite(offset))return {};
        copy(0x18,12);
        copy(0x28,12);
        if(bytes[0xe]!=std::byte{}) {
            if(!finite(0x3c))return {};
            result[0xe]=std::byte{1};
            copy(0x3c,4);
        }
        if(flags&0x100u) {
            copy(0x24,4);
            if(location&0x10u)copy(0x48,2);
            if(location&0x20u)copy(0x4a,2);
            if(location&0x40u){if(!finite(0x4c))return {};copy(0x4c,4);}
        }
    }else if(location&0x1000u)copy(0x38,4);
    if(location&4u){if(!finite(0x40))return {};copy(0x40,4);}
    if(location&8u){if(!finite(0x44))return {};copy(0x44,4);}
    if(flags&8u)copy(0x50,4);
    // 12B010 compares the original callback identity for repeat admission.
    // Clients treat it as an opaque Xbox token and never call through it.
    if(flags&0x20u)copy(0x58,4);
    if(flags&0x80u){if(!finite(0x94))return {};copy(0x94,4);}
    if(flags&0x100u){copy(4,2);copy(0x98,4);}
    if(flags&0x400u){copy(0x9c,1);copy(0x9e,1);}
    return result;
}

inline void validate_multiplayer_sound_events_tu15(std::span<const MultiplayerSoundEventTu15> events,
        std::uint64_t tick) {
    if(events.size()>multiplayer_sound_event_capacity)throw FormatError("World sound journal exceeds retention");
    std::uint64_t previous{},last_tick{};
    for(const auto &e:events) {
        if(!e.serial || (previous && e.serial!=previous+1) || e.tick>tick || e.tick<last_tick ||
           e.sound==0xffffffffu || !std::uint16_t(e.sound>>16) ||
           multiplayer_sound_payload_tu15(e.raw)!=e.raw)
            throw FormatError("Invalid replicated multiplayer sound request");
        previous=e.serial;last_tick=e.tick;
    }
}

struct MultiplayerSoundCursorTu15 {
    std::uint64_t serial{},missing_prefix{};
    bool baselined{};
    // A first receipt establishes the join cut. Subsequent snapshots may
    // overlap, omit a tick or append new events at the same completed tick.
    std::span<const MultiplayerSoundEventTu15> consume(std::span<const MultiplayerSoundEventTu15> events) {
        if(!baselined) {
            baselined=true;
            if(!events.empty())serial=events.back().serial;
            return {};
        }
        while(!events.empty() && events.front().serial<=serial)events=events.subspan(1);
        if(!events.empty()) {
            missing_prefix+=events.front().serial-serial-1;
            serial=events.back().serial;
        }
        return events;
    }
};
}

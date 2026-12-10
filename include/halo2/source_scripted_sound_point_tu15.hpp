#pragma once
#include "halo2/math.hpp"
#include "halo2/source_loop_sound_request_tu15.hpp"
#include <array>
#include <optional>
#include <span>

namespace halo2 {
class PhysicsLiveWorldTu15;
struct SoundObjectRequestConstants;
// Original18CC0C..18CC36 selects marker04000095 through wholeBAD60.
// Resolve its completed WORLD matrix, including relative animation and the
// original missing-marker fallback. The caller supplies a live full handle.
Vec3 source_scripted_sound_point_tu15(PhysicsLiveWorldTu15 &,std::uint32_t object);
std::optional<SourceAttachedSoundLocationTu15> source_scripted_sound_location_tu15(
    PhysicsLiveWorldTu15 &,std::uint32_t sound,std::uint32_t object,float control,
    const SoundObjectRequestConstants &);
bool source_update_scripted_sound_location_tu15(PhysicsLiveWorldTu15 &,
    std::uint32_t sound,std::uint32_t object,std::span<const std::byte,40> marker,
    std::span<std::byte,68> location,const SoundObjectRequestConstants &);
}

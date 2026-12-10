#pragma once

#include "audio/native_tu15_sound_kernel.hpp"

namespace halo2::native_tu15_sound {

inline std::uint32_t binding_pitch_range(const M &memory,std::uint32_t binding,std::uint32_t definition) {
    const auto first=s16(memory,definition+8u);
    return first+s8(memory,binding+0x9cu);
}

// The signed binding selectors index the gestalt's pitch-range, permutation,
// and chunk blocks in order. The map admits only selections inside the blocks.
template<bool CheckBounds=false>
std::uint32_t binding_chunk_row(const M &memory,std::uint32_t binding,std::uint32_t range,std::uint32_t gestalt) {
    if constexpr(CheckBounds)
        if(!gestalt || range>=u32(memory,gestalt+0x20u))return 0;
    const auto ranges=u32(memory,gestalt+0x24u);
    if constexpr(CheckBounds)
        if(!ranges)return 0;
    const auto first_permutation=s16(memory,ranges+range*12u+8u);
    const auto permutation=first_permutation+s8(memory,binding+0x9du);
    if constexpr(CheckBounds)
        if(permutation>=u32(memory,gestalt+0x28u))return 0;
    const auto permutations=u32(memory,gestalt+0x2cu),chunks=u32(memory,gestalt+0x44u);
    if constexpr(CheckBounds)
        if(!permutations || !chunks)return 0;
    const auto first_chunk=s16(memory,permutations+permutation*16u+0xcu);
    const auto chunk=first_chunk+s16(memory,binding+0x9eu);
    if constexpr(CheckBounds)
        if(chunk>=u32(memory,gestalt+0x40u))return 0;
    return chunks+chunk*12u;
}

} // namespace halo2::native_tu15_sound

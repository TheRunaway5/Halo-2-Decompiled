#include "halo2/native_tu15_renderer_palette.hpp"
#include "halo2/texture.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>

namespace halo2 {
void mount_native_tu15_renderer_palette_data(SourceRuntimeMemory& memory) {
    constexpr std::uint32_t colors=0x474da8u,output=0x4915dcu,cache=0x4915f0u;
    const auto palette=tu15_bump_palette();
    constexpr std::array<std::byte,4> initial_output{};
    constexpr std::array<std::byte,384> initial_cache{};
    const auto missing=[&](std::uint32_t address,std::size_t size) {
        return memory.find_unowned_range(address,address+std::uint32_t(size),size,1).has_value();
    };
    const auto mount_colors=missing(colors,palette.size());
    const auto mount_output=missing(output,initial_output.size());
    const auto mount_cache=missing(cache,initial_cache.size());
    if(!mount_colors && !std::ranges::equal(memory.view(colors,palette.size()),palette))
        throw std::invalid_argument("Native renderer palette backing differs from the authored colors");
    if(!mount_output)memory.validate_mutable_view(output,initial_output.size());
    if(!mount_cache)memory.validate_mutable_view(cache,initial_cache.size());
    if(mount_colors)
        memory.mount(colors,palette,SourceRuntimeMemory::Access::ReadOnly,
            "source12560 authored fixed palette, identical in MCC and TU1.5");
    if(mount_output)
        memory.mount(output,initial_output,SourceRuntimeMemory::Access::ReadWrite,
            "source12560 cold palette resource output");
    if(mount_cache)
        memory.mount(cache,initial_cache,SourceRuntimeMemory::Access::ReadWrite,
            "source12560 cold post-palette renderer cache clear");
}
}

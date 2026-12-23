#include "halo2/source_renderer_cache_pools_tu15.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>

namespace halo2 {
namespace {
std::uint32_t word(const SourceRuntimeMemory& memory, std::uint32_t address) {
    const auto bytes = memory.view(address, 4);
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i) value |= std::to_integer<std::uint32_t>(bytes[i]) << (i * 8);
    return value;
}
template<std::size_t N> void name(SourceRuntimeMemory& memory, std::uint32_t address,
    const std::array<char, N>& literal) {
    memory.mount(address, std::as_bytes(std::span(literal)), SourceRuntimeMemory::Access::ReadOnly,
        "TU1.5 renderer cache pool name with authored alignment padding");
}
NativeRuntimeAddress pool(const SourceRuntimeMemory& memory, std::uint32_t cell,
    std::uint32_t bytes, std::uint32_t count, std::uint32_t stride, bool embedded) {
    const auto base = word(memory, cell), header = base + (embedded ? 0x70u : 0u);
    if (!base || word(memory, header + 0x20) != count || word(memory, header + 0x24) != stride ||
        word(memory, header + 0x2c) != 0x64407440u || word(memory, header + 0x44) != header + 0x4cu ||
        word(memory, header + 0x48) != header + 0x4cu + count * stride)
        throw std::invalid_argument("Original renderer cache pool is not fully constructed");
    memory.validate_mutable_view(base, bytes);
    const auto address = memory.native_address(base, bytes);
    if (address.value <= 0xffffffffu)
        throw std::invalid_argument("Renderer cache pool lacks native64 backing");
    return address;
}
}
void mount_native_tu15_renderer_cache_pools_data(SourceRuntimeMemory& memory) {
    memory.mount(0x474ce8, std::array{std::byte{0xec}, std::byte{0xab}, std::byte{0x44}, std::byte{}},
        SourceRuntimeMemory::Access::ReadWrite, "Source12560 authored default render vector binding");
    // Scalar startup already owns this shared immutable zero vector. Require
    // its complete original bytes instead of introducing an overlapping bank.
    if (!memory.is_read_only(0x44abec, 12) ||
        !std::ranges::all_of(memory.view(0x44abec, 12), [](auto byte) { return byte == std::byte{}; }))
        throw std::invalid_argument("Renderer success suffix shared default vector differs");
    memory.mount(0x4c3ad4, std::array<std::byte, 16>{}, SourceRuntimeMemory::Access::ReadWrite,
        "Source12560 cold default render vector and selector fields");
    // These exact extents are loader-zeroed in the authenticated TU1.5 image.
    for (const auto address : {0x4f2d24u, 0x4f2d5cu})
        memory.mount(address, std::array<std::byte, 8>{}, SourceRuntimeMemory::Access::ReadWrite,
            "TU1.5 renderer object and predicted-object cold pool bindings");
    for (const auto address : {0x4f2d34u, 0x4f2d6cu})
        memory.mount(address, std::array<std::byte, 4>{}, SourceRuntimeMemory::Access::ReadWrite,
            "TU1.5 renderer cache cold pool binding");
    // Original130980 reads this policy and increments its failed-request
    // counter. Both .data words are loader-zero, writable working storage.
    memory.mount(0x4f2d74u, std::array<std::byte, 8>{}, SourceRuntimeMemory::Access::ReadWrite,
        "TU1.5 model resource request policy and failure counter");
    // Complete130F90 reads the authored .data policy byte before any request
    // guard. Its original initial value is enabled; retain writable ownership.
    memory.mount(0x48c754u, std::array{std::byte{1}}, SourceRuntimeMemory::Access::ReadWrite,
        "TU1.5 geometry cache pressure policy enable byte");
    // Original4057F0 reads this cold SDK pointer even for CPU resources whose
    // own submitted-fence word is zero. Retain only its original null cell;
    // no SDK device or GPU completion is fabricated. A nonzero fence still
    // requires its actual device owner before the original dereference.
    memory.mount(0x411568u, std::array<std::byte, 4>{}, SourceRuntimeMemory::Access::ReadWrite,
        "TU1.5 cold SDK device binding for native CPU resource queries");
    // Complete BF640 copies its matching255-node pose to two distinct banks:
    // count*32 orientations at4E8BC0 (already owned) and count*52 matrices here.
    // Source callbacks produce the matrices; retain only the loader-zero bank.
    memory.mount(0x4e57e8u, std::array<std::byte,255u*52u>{}, SourceRuntimeMemory::Access::ReadWrite,
        "TU1.5 cold BF640 render-pose matrix scratch");
    name(memory, 0x45f218, std::array<char, 20>{"xbox texture cache"});
    name(memory, 0x45f22c, std::array<char, 24>{"xbox predicted texture"});
    name(memory, 0x45f244, std::array<char, 16>{"xbox texture"});
    name(memory, 0x45f254, std::array<char, 20>{"xbox geometry cache"});
    name(memory, 0x45f268, std::array<char, 24>{"xbox predicted geometry"});
    name(memory, 0x45f280, std::array<char, 16>{"xbox geometry"});
}
NativeTu15RendererCachePoolViews native_tu15_renderer_cache_pool_views(const SourceRuntimeMemory& memory,
    NativeTu15RendererCachePools* allocations) {
    const auto allocation=[&](std::uint32_t cell,std::uint32_t bytes,bool embedded=false) {
        return NativeTu15RendererCachePool{cell,word(memory,cell),bytes,embedded};
    };
    const NativeTu15RendererCachePools extents{{
        allocation(0x4f2d5c,0x188c),allocation(0x4f2d60,0xb68),allocation(0x4f2d6c,0x30fc,true),
        allocation(0x4f2d24,0x508c),allocation(0x4f2d28,0x6a8),allocation(0x4f2d34,0x30fc,true)}};
    for (unsigned i = 0; i < extents.size(); ++i)
        for (unsigned j = 0; j < i; ++j)
            if (extents[i].base < std::uint64_t(extents[j].base) + extents[j].bytes &&
                extents[j].base < std::uint64_t(extents[i].base) + extents[i].bytes)
                throw std::invalid_argument("Independent renderer cache pool allocations overlap");
    const auto bind=[&](unsigned i,std::uint32_t count,std::uint32_t stride) {
        const auto& e=extents[i];
        return pool(memory,e.cell,e.bytes,count,stride,e.embedded);
    };
    NativeTu15RendererCachePoolViews views{
        bind(0,0x200,0xc),bind(1,0x15e,8),bind(2,0x200,0x18),
        bind(3,0x200,0x28),bind(4,0xc8,8),bind(5,0x200,0x18)};
    if(allocations)*allocations=extents;
    return views;
}
}

#pragma once
#include "halo2/cache.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::multiplayer_detail {
// Admit the complete live bank even when this view will consume the
// corresponding presented nodes. The caller owns the full-salt lookup.
// No raw bank span is held across a callback, tick or presentation handoff.
struct WorldNodeBank {
    std::uint32_t first;
    std::span<const std::byte> bytes;
};
struct WorldNodeRange {
    std::uint32_t first;
    std::size_t bytes;
};
inline WorldNodeRange world_node_range(const SourceRuntimeMemory& bank,std::uint32_t body) {
    const auto short_at=[&](std::uint32_t at) {
        const auto b=bank.view(at,2);
        return std::bit_cast<std::int16_t>(std::uint16_t(std::to_integer<unsigned>(b[0])|
            (std::to_integer<unsigned>(b[1])<<8)));
    };
    const auto size=short_at(body+0x114u),offset=short_at(body+0x116u);
    if(size<=0 || size%0x34 || offset<0)
        throw FormatError("TU1.5 object has no complete current WORLD node bank");
    return {body+std::uint32_t(offset),std::size_t(size)};
}
inline WorldNodeBank world_node_bank(const SourceRuntimeMemory& bank,std::uint32_t body) {
    const auto [first,bytes]=world_node_range(bank,body);
    return {first,bank.view(first,bytes)};
}
// The retained main draw consumes the presented span. Check the live
// descriptor first, then require the complete committed physical extent.
// A real reader always uses world_node_bank and realizes the private pose.
inline void validate_world_node_bank(const SourceRuntimeMemory& bank,std::uint32_t body,
        bool private_input) {
    const auto [first,bytes]=world_node_range(bank,body);
    static const bool census=[] {
        const auto* value=std::getenv("HALO2_LOCATE_CENSUS");
        return value && *value;
    }();
    if(private_input && !census && !bank.direct_page(first,bytes) &&
       detail::SourceRuntimeRenderFields::pending_node_extent(bank,{first,bytes}))return;
    (void)bank.view(first,bytes);
}
}

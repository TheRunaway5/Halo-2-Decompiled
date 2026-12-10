#pragma once

#include "halo2/physics_contact_record.hpp"
#include <array>
#include <bit>
#include <limits>

namespace halo2::native_tu15_cache_reference_range {

inline constexpr std::uint32_t original_base = 0x80061000u;
inline constexpr std::uint32_t first_prepared_base = 0x90000000u;

inline std::uint32_t word(std::span<const std::byte> bytes) {
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < bytes.size(); ++i)
        value |= std::to_integer<std::uint32_t>(bytes[i]) << (8u * i);
    return value;
}

// The loader publishes the prepared allocation at 55658C and enables the
// original reference check only after the tag index is resident. Optional
// side-effect-free backing keeps original read order for other memory owners.
inline std::uint32_t base(const SourcePhysicsContactMemory &memory, bool active, std::uint32_t extent) {
    if (active) {
        if (const auto publication = memory.try_read_view(0x55658cu, 4)) {
            const auto address = word(*publication);
            if (address >= first_prepared_base && std::uint64_t(address) + extent <=
                                                     std::numeric_limits<std::uint32_t>::max())
                return address;
        }
    }
    return original_base;
}

inline bool at_or_after_prepared_base(std::uint32_t identity, std::uint32_t first) {
    return first == original_base || identity >= first;
}

inline bool contains_after_original_lower_bound(SourcePhysicsContactMemory &memory, std::uint32_t identity) {
    std::array<std::byte, 1> active{};
    std::array<std::byte, 4> length{};
    memory.read(0x556588u, active);
    memory.read(0x5565acu, length);
    const auto enabled = active.front() != std::byte{};
    const auto extent = enabled ? word(length) : 0;
    const auto first = base(memory, enabled, extent);
    return at_or_after_prepared_base(identity, first) &&
           std::bit_cast<std::int32_t>(identity) <= std::bit_cast<std::int32_t>(first + extent);
}

inline bool contains(SourcePhysicsContactMemory &memory, std::uint32_t identity) {
    if (std::bit_cast<std::int32_t>(identity) < std::bit_cast<std::int32_t>(original_base)) return false;
    return contains_after_original_lower_bound(memory, identity);
}

} // namespace halo2::native_tu15_cache_reference_range

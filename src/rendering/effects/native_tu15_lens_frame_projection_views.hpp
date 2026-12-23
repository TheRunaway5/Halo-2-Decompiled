#pragma once

#include "halo2/source_execution_lens.hpp"
#include <algorithm>
#include <iterator>

namespace halo2::native_lens_frame_projection {
// QueryMemory routes device inputs by complete operand. A larger range may
// be partly external even when external(start, length) would be false.
// Never let a native block hide a graphics read, recording or replay check.
inline bool ordinary_draw_range(std::uint32_t start, std::size_t size,
        std::span<const SourceLensDeviceRegion> regions, const SourceLensDeviceDomains *domains) noexcept {
    if (!size || size > (std::uint64_t{1} << 32) - start) return false;
    const auto overlaps = [&](std::uint32_t base, std::size_t bytes) {
        return bytes && (start < base ? base - start < size : start - base < bytes);
    };
    // The camera and its projection occupy adjacent 0x74 and 0xc0 ranges.
    if (overlaps(0x491e38u, 0x134) || overlaps(0x4c65c0u, 0x134)) return false;
    if (domains) {
        // These ordered mounts use the same immediate predecessor as
        // QueryMemory::external. Any additional start ends this borrow.
        const auto next = domains->upper_bound(start);
        if (next != domains->end() && next->first - start < size) return false;
        if (next == domains->begin()) return true;
        const auto current = std::prev(next);
        return !overlaps(current->first, current->second);
    }
    return std::none_of(regions.begin(), regions.end(),
        [&](const auto &r) { return overlaps(r.address, r.bytes); });
}
} // namespace halo2::native_lens_frame_projection

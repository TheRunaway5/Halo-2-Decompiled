#pragma once
// Pure domain model for campaign camera BSP leaf-to-cluster lookup (11E720).
#include <cstdint>

namespace halo2::native_campaign_camera_resolve_leaf_cluster {

namespace globals {
inline constexpr std::uint32_t kStructureBspPtr = 0x4ecc18u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kBspLeavesPtrOffset = 0x30u;
inline constexpr std::uint32_t kLeafStride = 0x8u;
inline constexpr std::uint32_t kInvalidLeafIndex = 0xffffffffu;
} // namespace layout

struct campaign_camera_resolve_leaf_cluster {
    enum class Outcome : unsigned {
        invalid_leaf = 0,
        resolved_cluster = 1,
    };
};

} // namespace halo2::native_campaign_camera_resolve_leaf_cluster

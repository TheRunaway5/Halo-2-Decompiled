#pragma once
// Pure domain model for campaign camera cluster PVS activation (3F440).
#include <cstdint>

namespace halo2::native_campaign_camera_activate_cluster_pvs {

namespace globals {
inline constexpr std::uint32_t kStructureBspPtr = 0x4ecc18u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kBspPvsPtrOffset = 0x58u;
inline constexpr std::uint32_t kBspClusterCountOffset = 0x9cu;
inline constexpr std::uint32_t kBspClustersPtrOffset = 0xa0u;
inline constexpr std::uint32_t kClusterStride = 0xb0u;
inline constexpr std::uint32_t kClusterActivationOffset = 0x84u;
inline constexpr std::uint32_t kInvalidCluster = 0xffffffffu;
} // namespace layout

inline constexpr std::uint32_t kActivateClusterTarget = 0x171440u;

struct campaign_camera_activate_cluster_pvs {
    enum class Outcome : unsigned {
        invalid_cluster = 0,
        seed_only_empty_bsp = 1,
        activated_none_in_pvs = 2,
        activated_pvs_clusters = 3,
    };
};

} // namespace halo2::native_campaign_camera_activate_cluster_pvs

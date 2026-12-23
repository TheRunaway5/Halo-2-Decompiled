#pragma once
// Pure domain model for campaign camera object transform block copy (16F550).
#include <cstdint>

namespace halo2::native_campaign_camera_copy_object_camera_block {

namespace globals {
inline constexpr std::uint32_t kObjectHeaderTablePtr = 0x4ecbd0u;
inline constexpr std::uint32_t kIdentityTransformPtr = 0x474d30u;
} // namespace globals

namespace layout {
inline constexpr std::uint32_t kObjectTableDataPtrOffset = 0x44u;
inline constexpr std::uint32_t kObjectHeaderDataPtrOffset = 0x8u;
inline constexpr std::uint32_t kObjectNodeMatricesOffsetField = 0x116u;
inline constexpr std::uint32_t kTransformDwordCount = 0xdu;
inline constexpr std::uint32_t kAllObjectTypesMask = 0xffffffffu;
} // namespace layout

inline constexpr std::uint32_t kObjectTryAndGetTarget = 0xbcdf0u;

struct campaign_camera_copy_object_camera_block {
    enum class Outcome : unsigned {
        copied_object_transform = 0,
        copied_fallback_identity = 1,
    };
};

} // namespace halo2::native_campaign_camera_copy_object_camera_block

#pragma once
// Pure native TU1.5 campaign activation domain constants for HS runtime header invalidation (D7360).
#include <cstdint>

namespace halo2::native_campaign_activation_invalidate_hs_runtime_header {

namespace globals {
inline constexpr std::uint32_t kHsRuntimeHeaderPtr = 0x4ecbf4u;
} // namespace globals

namespace values {
inline constexpr std::uint32_t kInvalidSentinel = 0xffffu;
} // namespace values

namespace campaign_activation_invalidate_hs_runtime_header {
enum class Outcome : unsigned {
    invalidated,
    branch_count,
};
} // namespace campaign_activation_invalidate_hs_runtime_header

} // namespace halo2::native_campaign_activation_invalidate_hs_runtime_header

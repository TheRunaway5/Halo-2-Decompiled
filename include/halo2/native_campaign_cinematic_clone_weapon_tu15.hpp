#pragma once

#include "halo2/physics_contact_record.hpp"

#include <cstdint>
#include <optional>

namespace halo2 {

enum class NativeCampaignCinematicCloneSource { title_update_15, mcc_pc, prepared_mcc_tu15 };

struct NativeCampaignCinematicCloneWeaponRequest {
    std::uint32_t definition;
    std::uint32_t parent;
    std::uint32_t parent_marker;
    std::uint32_t child_marker;
};

// Selection in 13ED30 / MCC 1806F45B0, over the retained TU1.5 runtime layout.
// Prepared MCC retains TU1.5's local-slot traversal with the prepared cache's
// MCC weapon-class IDs. The MCC PC reference selects from occupied player rows.
// A selected request identifies the actual placement and attachment inputs.
// The factory, linkage, and scale owners consume it after selection.
std::optional<NativeCampaignCinematicCloneWeaponRequest> native_campaign_cinematic_clone_weapon_request_tu15(
    const SourcePhysicsContactMemory &, NativeCampaignCinematicCloneSource,
    std::uint32_t parent, std::uint32_t parent_marker, std::uint32_t child_marker);

} // namespace halo2

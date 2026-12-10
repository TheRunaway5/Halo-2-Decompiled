#pragma once

#include "halo2/native_tu15_physics_frame.hpp"
#include <array>

namespace halo2 {

// 13A820..13A857: publish the new BSP with empty visibility masks before
// dispatching any new-BSP callbacks.
void native_campaign_bsp_reset_visibility_tu15(SourcePhysicsContactMemory &,
    const SourcePhysicsContactRecordObserver & = {});

struct NativeCampaignBspPlayerRelocationTu15 {
    NativeTu15PhysicsFrameFp &floating_point;
    // Real B95D0 placement, with only a position and the two zero arguments.
    std::function<void(std::uint32_t,const std::array<std::uint32_t,3> &)> place_object;
};

// Row 60, 14E1D0. Resolve any single-player transition displacement first,
// clear the pending row and saved clusters, then update player status (154E70).
void native_campaign_bsp_reset_players_tu15(SourcePhysicsContactMemory &,
    const SourcePhysicsContactRecordObserver & = {},
    const NativeCampaignBspPlayerRelocationTu15 * = nullptr);

}

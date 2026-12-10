#pragma once

#include "halo2/native_tu15_physics_frame.hpp"
#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original F9FC0 in the save predicate at 22CC4A.
void native_campaign_save_biped_motion_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

enum class NativeCampaignSaveBipedMotionStageTu15 { moving_biped_veto, next_safety_pending };

// Continues 22CC45 after the two preceding state flags clear. A miss
// leaves the parent at 22CC53, where it prepares the separate FA200 check.
NativeCampaignSaveBipedMotionStageTu15 native_campaign_save_biped_motion_stage_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// A selected salted biped datum. On a miss the caller retains its diagnostic.
std::optional<std::uint32_t> native_campaign_save_biped_motion_datum_tu15(
    const SourcePhysicsContactMemory &, NativeTu15PhysicsFrameFp &);

} // namespace halo2

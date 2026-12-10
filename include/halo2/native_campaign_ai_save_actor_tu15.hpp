#pragma once

#include "halo2/native_tu15_physics_frame.hpp"
#include "halo2/physics_world_runtime.hpp"

#include <optional>

namespace halo2 {

// Save-safety 1D2580 profile. Returns the first qualifying actor datum through
// the argument-zero route used by 22CBAC. The argument-one route is separate.
std::optional<std::uint32_t> native_campaign_ai_save_safety_actor_tu15(
    const SourcePhysicsContactMemory &, NativeTu15PhysicsFrameFp &, unsigned occupied_x87);

// For a selected actor, 22CBD0 records the actor's unit datum. A unit datum of
// NONE still records a completed actor veto. An empty actor advances the frame.
std::optional<std::uint32_t> native_campaign_ai_publish_save_actor_veto_tu15(
    SourcePhysicsContactMemory &, std::optional<std::uint32_t> actor,
    const SourcePhysicsContactRecordObserver & = {});

// Complete raw argument-zero selector on the actual 22CBAC call frame.
// The required owner at 1D2744 supplies the native BBE00 world point.
void native_campaign_ai_save_actor_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

enum class NativeCampaignAiSaveActorStageTu15 { actor_veto, next_safety_pending };

// Continue 22CBAA after the timer clears. A veto returns from 22CB90.
// A miss leaves the complete caller ABI at 22CBD9.
NativeCampaignAiSaveActorStageTu15 native_campaign_ai_save_safety_actor_stage_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2

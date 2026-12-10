#pragma once

#include "halo2/native_tu15_physics_frame.hpp"
#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original FA200 at the campaign save predicate's 22CC58 call.
void native_campaign_save_biped_records_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

enum class NativeCampaignSaveBipedRecordsStageTu15 { biped_record_veto, safe };

// Continues the original final guard at 22CC53 to the complete parent return.
NativeCampaignSaveBipedRecordsStageTu15 native_campaign_save_biped_records_stage_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Returns the first matching salted datum. The caller owns diagnostic stores.
std::optional<std::uint32_t> native_campaign_save_biped_records_datum_tu15(
    const SourcePhysicsContactMemory &, NativeTu15PhysicsFrameFp &);

} // namespace halo2

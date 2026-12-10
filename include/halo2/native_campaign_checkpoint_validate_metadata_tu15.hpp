#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

bool native_campaign_checkpoint_saved_options_valid_tu15(const SourcePhysicsContactMemory &, std::uint32_t options);
bool native_campaign_checkpoint_options_match_tu15(const SourcePhysicsContactMemory &,
    std::uint32_t current, std::uint32_t saved);

// The durable loader and its metadata comparison both call 127030. The build
// and arena checks happen before the original path and options providers.
void native_campaign_checkpoint_validate_metadata_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

bool native_campaign_checkpoint_metadata_matches_tu15(const SourcePhysicsContactMemory &,
    std::uint32_t current, std::uint32_t saved);

} // namespace halo2

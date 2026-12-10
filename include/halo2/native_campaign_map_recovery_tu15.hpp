#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

bool native_campaign_map_recovery_tu15_owns_entry(std::uint32_t entry);
void native_campaign_map_recovery_tu15_run(SourcePhysicsContactMemory &memory,
    std::uint32_t entry,SourcePhysicsWorldRuntimeAbi &abi,SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services,const SourcePhysicsContactRecordObserver &observe);

struct NativeCampaignPreparedCacheReservationTu15 {
    std::uint32_t address, bytes;
};
void native_campaign_activate_prepared_cache_tags_tu15(SourcePhysicsContactMemory &,
    NativeCampaignPreparedCacheReservationTu15, SourcePhysicsWorldRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver &);

} // namespace halo2

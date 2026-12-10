#pragma once

#include "halo2/source_runtime_memory.hpp"

namespace halo2 {

// Original process startup row 66 (22C980). The current native game arena
// already owns the allocation. The new-map owner sets the initial timer.
void native_campaign_save_timer_initialize_tu15(SourceRuntimeMemory &,
    const SourcePhysicsContactRecordObserver & = {});

// Original new-map row 66 (22C9C0). Reuses the existing allocation and
// clears this map's successful-save timestamp and pending request mode.
void native_campaign_save_timer_new_map_tu15(SourceRuntimeMemory &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2

#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCampaignCloneLinkStageTu15 { rejected, local_basis_pending };

// Run the original BB3E0 eligibility checks, link publication, and
// parent-node-relative frame calculation. If accepted, the physical BB200
// call for the child-local basis is ready at its original stack address.
NativeCampaignCloneLinkStageTu15 native_campaign_clone_attachment_link_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2

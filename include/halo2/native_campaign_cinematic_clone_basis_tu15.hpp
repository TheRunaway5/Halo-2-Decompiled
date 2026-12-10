#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCampaignCloneBasisStageTu15 { position_pending, perpendicular_pending };
enum class NativeCampaignCloneBasisSpaceTu15 { world_pose, parent_node_pose };

// Execute BB200 in the original unnamed-child attachment caller, including
// its physical 30BD0 magnitude spills and basis publication. A normal return
// leaves the actual B9460 call frame. The alternate up-vector tail leaves the
// original 11FA50 frame in place for its native owner.
NativeCampaignCloneBasisStageTu15 native_campaign_clone_attachment_basis_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// The same BB200 owner, entered from BB3E0 at BB7BD, followed by the
// child-local B9460 call at BB7DF.
NativeCampaignCloneBasisStageTu15 native_campaign_clone_attachment_local_basis_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Execute the BB200 tail to 11FA50 on the original return frame, then
// prepare the relocation for the selected original caller.
void native_campaign_clone_attachment_perpendicular_tu15(
    NativeCampaignCloneBasisSpaceTu15, SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2

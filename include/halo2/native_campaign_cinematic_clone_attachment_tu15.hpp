#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCampaignCloneBirthStageTu15 { allocation_failed, attachment_pending };
enum class NativeCampaignCloneMarkerStageTu15 { named_matrix_pending, pose_basis_pending };

// Continue the actual B9B70 return at 13F03C. A positive result leaves the
// complete BAF10 call frame at its entry. A failed allocation returns from
// 13ED30 through its original epilogue.
NativeCampaignCloneBirthStageTu15 native_campaign_clone_after_birth_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// BAF10 through both actual BAD60 marker calls. The named-child path leaves
// the BB300 frame live. The unnamed path inverts the child marker and composes
// its pose, then leaves the BB200 frame live. BAD60 and active BA7E0 services
// must be bound to their genuine native owners.
NativeCampaignCloneMarkerStageTu15 native_campaign_clone_attachment_markers_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Prepare BB300's world pose through the actual BB3AA call to BB200.
// Only the named-marker BAF96 call within the cinematic clone is admitted.
bool native_campaign_clone_attachment_named_matrix_tu15(
    SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, SourcePhysicsWorldRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

// The actual BAF10 epilogue at BB1E5 after its hierarchy link returns.
void native_campaign_clone_attachment_finish_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Continue at 13F059 after a complete BAF10 return. Leaves B96B0's actual
// unit-scale, zero-seconds call frame live. Resume 13F06A after the real scale
// owner returns to finish the same clone caller.
void native_campaign_clone_scale_call_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});
// The B96B0 callee for the clone's genuine 13F065 call. Its active
// interpolation and node rebuild are dispatched at B9708 and B9757.
void native_campaign_clone_scale_owner_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});
void native_campaign_clone_finish_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2

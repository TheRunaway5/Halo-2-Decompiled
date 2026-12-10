#pragma once

#include "halo2/native_campaign_cinematic_clone_weapon_tu15.hpp"
#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Run the unnamed-child cinematic clone attachment from the actual BAF10
// entry to 13F059. The supplied required-owner service must provide native
// implementations at the real marker, node rebuild, and active world calls.
// The caller still owns B9B70 allocation, scale and the script result.
void native_campaign_clone_attach_unnamed_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Continue selected 13ED30 at 13F020. EAX is the selected weapon definition
// and ESP is the original clone frame. Runs native B9960 and leaves the
// genuine 13F037 -> B9B70 call frame at the factory entry.
void native_campaign_clone_birth_call_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Own the same selected continuation through the 13ED30 return. Required
// owners supply native B9B70 and the active marker, physics, interpolation and
// node-rebuild services at their original frames. Returns false on allocation failure.
bool native_campaign_clone_selected_unnamed_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Native entry for the clone's three evaluated HS operands. The stack has
// return PC, parent datum, parent marker, and child marker. Selection uses the
// requested player traversal and tag IDs; the original TU1.5 frame then
// supplies the live placement and attachment operands. Returns false when
// selection or allocation produces no weapon. The authored HS result is void.
bool native_campaign_clone_weapon_unnamed_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    NativeCampaignCinematicCloneSource, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2

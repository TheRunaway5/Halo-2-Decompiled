#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCheckpointSignedFilePhaseTu15 { begin, open_returned, header_returned, file_closed };

// 2B74D0 signed-read callback from the original 1AB3C0 queue owner. The
// initial pass opens the save and starts its signature. Subsequent passes
// stream the payload, then compare its digest with the file's trailer.
// File operations and the keyed signature belong to the supplied services.
void native_campaign_checkpoint_signed_file_start_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {},
    NativeCheckpointSignedFilePhaseTu15 = NativeCheckpointSignedFilePhaseTu15::begin);

} // namespace halo2

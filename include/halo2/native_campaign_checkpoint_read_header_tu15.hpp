#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCheckpointReadHeaderPhaseTu15 { begin, read_submitted };

// 1272A0 reads the leading header of the original durable campaign save.
// The original 126BDC caller supplies EDI (save selector), EAX (arena size),
// ECX (header size), and the header output address. The 21DEC0 file service
// supplies both completion and result bytes. The caller still validates the
// returned header before loading the full arena.
void native_campaign_checkpoint_read_header_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {},
    NativeCheckpointReadHeaderPhaseTu15 = NativeCheckpointReadHeaderPhaseTu15::begin);

} // namespace halo2

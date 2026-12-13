#pragma once
#include "halo2/source_runtime_image.hpp"

namespace halo2 {
// Cold, individually declared data for the existing TU1.5 world constructor.
// No file is opened and no constructor is run. The ordinary world executor
// still owns its stack, TLS, native heap/arena services and selective startup
// calls. Logical 32-bit source identities remain distinct from host addresses.
// An undeclared operand remains an error; this is not a sparse XBE image.
SourceRuntimeMemory native_tu15_world_memory(const SourceRuntimeKernelTickCount&);
// Bind the original save diagnostic in a native cold bank or a quiescent
// native checkpoint replacement. Preserve an exact restored owner and value.
void native_tu15_bind_campaign_save_diagnostic(SourceRuntimeMemory&);
// Add the three immutable decoder ranges absent from earlier native banks.
// The normal immutable checkpoint comparison validates existing owners.
void native_tu15_admit_animation_decoders(const SourceRuntimeMemory&,SourceRuntimeMemory::Checkpoint&);
// Admit required native object-type and animation-mask owners before restore.
// Offline image banks retain their existing whole-section ownership.
void native_tu15_validate_type_runtime_restore(const SourceRuntimeMemory&,
    const SourceRuntimeMemory::Checkpoint&);
}

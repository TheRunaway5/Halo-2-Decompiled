#pragma once
#include "halo2/physics_world_runtime.hpp"
#include "halo2/source_runtime_write_protection.hpp"

namespace halo2::native_live_prt {
inline constexpr std::uint32_t entry=0x23670u;
inline constexpr SourceRuntimeNativeWriteRange arena{0x494338u,4u+0x27000u};
// Includes the model caller's seven words and return address. The largest
// nested polynomial frame lies below the cache builder's 0x210-byte frame.
inline constexpr SourceRuntimeNativeWriteRange scratch(std::uint32_t sp) {
    return {sp-0x1000u,0x1020u};
}
bool enabled();
void build(SourceRuntimeMemory &,SourcePhysicsWorldRuntimeAbi &,SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &,const SourceRuntimeWriteSerial &,const void *inert_receipt);
}

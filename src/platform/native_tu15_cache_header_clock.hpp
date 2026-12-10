#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

template<class ReadWord>
bool native_tu15_cache_header_clock_frame(const SourcePhysicsWorldRuntimeAbi& abi, ReadWord read) {
    const auto& gp = abi.gp;
    const auto stack = gp[4];
    const auto output = stack + 12u;
    if (read(stack) != 0x125270u || read(stack + 4u) != output ||
        gp[0] != output || (gp[3] & 0xffu) != 0 ||
        read(0x41b668u) != 0x80000080u)
        return false;

    // The validator saves EBX and reserves eight bytes below its caller.
    const auto caller = read(stack + 20u);
    switch (caller) {
    case 0x12533au: return gp[6] == 0x556590u; // Cached-tag load.
    case 0x1a4791u: return gp[6] == 0x56a338u; // Single-player cache probe.
    case 0x1a3c76u: return read(stack + 40u) == 0x800u; // File header probe.
    case 0x1a4e62u: return read(stack + 40u) == 0x800u && gp[6] == gp[7] + 4u;
    default: return false;
    }
}

} // namespace halo2

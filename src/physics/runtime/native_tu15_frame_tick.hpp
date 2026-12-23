#pragma once
#include "halo2/physics_world_runtime.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2 {
class SourceRuntimeMemory;
class SourceRuntimeWriteSerial;
namespace native_frame_updates { struct Binding; }
namespace native_frame_tick {
enum class Phase { update, move, late };
struct Owner {
    SourceRuntimeMemory& bank;
    const SourceRuntimeWriteSerial& serial;
    const void *receipts;
    std::uint32_t& cursor;
    // Covers register residue through the deepest paired child call.
    // Recursion below this extent resumes at the normal ABI boundary.
    std::uint32_t low,high;
    // Additional state outputs must be disjoint from receipt anchors.
    // Omitted by owners granting permission only for their own scratch.
    bool (*unwatched)(const void*,std::uint32_t,std::size_t) noexcept{};
};
bool run(const Owner&,Phase,SourcePhysicsWorldRuntimeAbi&,SourcePhysicsFactoryFloatingPoint,
         const SourcePhysicsWorldRuntimeServices&,const native_frame_updates::Binding *updates=nullptr);
}
}

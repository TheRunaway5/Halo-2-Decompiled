#pragma once
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstring>

namespace halo2::native_frame_tick {
// Independently compiled owners can use different derived state types.
// Keep the active FP controls and transfer the live register file on
// both normal return and a stopped child. Do not copy service bindings.
inline void copy_live_state(physics_world_runtime_detail::WorldState &to,
                            const physics_world_runtime_detail::WorldState &from) {
    to.gp = from.gp;
    to.flags = from.flags;
    to.other_flags = from.other_flags;
    to.fs_base = from.fs_base;
    to.active_mmx = from.active_mmx;
    std::memcpy(&to.fp, &from.fp, sizeof(to.fp));
    to.fp.status = from.fp.word();
    std::memcpy(to.xmm, from.xmm, sizeof(to.xmm));
}
} // namespace halo2::native_frame_tick

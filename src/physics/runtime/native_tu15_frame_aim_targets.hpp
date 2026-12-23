#pragma once

namespace halo2 {
namespace physics_world_runtime_detail { struct WorldState; }
namespace native_frame_aim_targets {
// Only the live 1ADF60 owner can prepare calls. A prefix of rejected
// roots can finish before the first intact scalar or prepared call.
enum class Action { scalar, entered, finished };
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    Action (*prepare)(const void *, physics_world_runtime_detail::WorldState &);
};
} // namespace native_frame_aim_targets
} // namespace halo2

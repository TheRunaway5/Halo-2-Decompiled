// Compiled only by tools/validate_native_frame_instance_query_tu15.py.
#include "physics/runtime/native_tu15_collision_ray.hpp"
#include "physics/runtime/native_tu15_frame_instance_query_entry.hpp"

namespace halo2::native_split_physics_live_support_tu15_generated {
using namespace physics_world_runtime_detail;
#include "instance_state.inc"

// The generated dispatch table sends 30A1CB to the external World owner.
// Stop at that boundary, with the callee's complete, observable ABI.
static void dispatch(WorldState &state, std::uint32_t target, std::uint32_t site, bool tail) {
    if (site != 0x30a1cb || target != 0x309940 || tail)
        throw std::logic_error("Unexpected MOPP child");
    state.required(site, target, tail);
}
#include "instance_support.inc"
} // namespace halo2::native_split_physics_live_support_tu15_generated

namespace halo2 {
void run_ordinary_query(SourcePhysicsContactMemory &memory, SourcePhysicsContactRuntimeAbi &abi,
                        SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsContactRuntimeServices &services,
                        const SourcePhysicsContactRecordObserver &observe) {
    native_split_physics_live_support_tu15_generated::source_run_physics_live_support_tu15(
        memory, 0x2e9640, abi, fp, services, observe);
}
}
#include "instance_tick.inc"

#pragma once

#include "physics/runtime/native_tu15_frame_update_calls.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"

namespace halo2::native_frame_updates {
// State::required saves the caller, starts a separately scoped child and
// imports the child's result even when it stops at an observable write.
// The admitted caller already has the exact masked controls of that save.
// Keep the scope for the host FP environment, and transfer unchanged
// controls and register files without two intermediate ABI packets.
template<class Child, class Run>
void deliver(State &parent, FP active, Run run) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto &caller = static_cast<physics_contact_runtime_detail::State &>(parent);
    std::optional<SourcePhysicsContactRuntimeAbi> changed;
    try {
        physics_step_detail::FpScope scope(active);
        Child child{parent.memory, parent.observe, parent.services, parent.image};
        native_frame_tick::copy_live_state(child, parent);
        const auto flags = child.fp.status & 0x3fu;
        try {
            run(child);
        } catch (...) {
            changed.emplace(child.save());
            throw;
        }
        const auto after = native_motion_transfer::controls();
        if (child.active_mmx || child.fp.count > 8 ||
            after.x87_control_word != active.x87_control_word || after.mxcsr != active.mxcsr ||
            (child.fp.word() & 0x3fu) != flags) {
            changed.emplace(child.save());
        } else {
            native_frame_tick::copy_live_state(parent, child);
        }
    } catch (...) {
        if (changed) caller.load(*changed);
        throw;
    }
    if (changed) caller.load(*changed);
#else
    throw std::logic_error("TU1.5 update calls require the x86 FP backend");
#endif
}

// Each definition is appended to one authenticated unit. Its own private
// dispatch and any service replacements installed by a child stay in use.
#if defined(HALO2_FRAME_UPDATE_SCENE)
void scene(State &parent, FP active, Word target) {
    deliver<LiveState>(parent, active, [target](auto &child) {
        if (target == native_type_update::machine) run_1179c0(child);
        else run_10b840(child);
    });
}
#endif
#if defined(HALO2_FRAME_UPDATE_DEATH)
void death(State &parent, FP active) {
    deliver<LiveState>(parent, active, [](auto &child) { run_1030f0(child); });
}
#endif
#if defined(HALO2_FRAME_RAY_PROGRAM)
void ray_program(State &parent, FP active, const native_frame_mopp_ray::Program &args) {
    deliver<LiveState>(parent, active, [&](auto &child) {
        child.ray_input = &args;
        run_30aa70(child);
    });
}
#endif
#if defined(HALO2_FRAME_UPDATE_DAMAGE)
void object_damage(State &parent, FP active) {
    deliver<ObservedDamageState>(parent, active, [](auto &child) {
        child.selected_observation_pcs = true;
        run_d73e0(child);
    });
}
#endif
} // namespace halo2::native_frame_updates

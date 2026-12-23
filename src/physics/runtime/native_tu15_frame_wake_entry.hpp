#pragma once

// Installed only after SceneDeviceConstructor's authenticated wake tree.
// Keep its own LiveState and all original child bindings, even if an
// observer activates tracing or changes a child's policy mid-call.
#include "physics/runtime/native_tu15_frame_wake_scope.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"

namespace halo2::native_frame_wake {
// The hardware controls already match the source call. An integer child
// that leaves the complete environment unchanged does not need a restore.
// A callback or stopped child still receives the normal environment round trip.
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
struct WakeEnvironment {
    std::fenv_t saved{};
    const unsigned mxcsr;
    bool unchanged = false;
    explicit WakeEnvironment(unsigned mx) : mxcsr(mx) {
        if (std::fegetenv(&saved) != 0)
            throw std::runtime_error("Original physics step FP environment unavailable");
    }
    void completed() {
        std::fenv_t current{};
        unchanged = std::fegetenv(&current) == 0 && !std::memcmp(&current, &saved, sizeof(saved));
    }
    ~WakeEnvironment() {
        if (!unchanged) {
            std::fesetenv(&saved);
            _mm_setcsr(mxcsr);
        }
    }
};
#endif

void enter(State &parent, Input input, FP active) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    LiveState child{parent.memory, parent.observe, parent.services, parent.image};
    native_frame_tick::copy_live_state(child, parent);
    child.gp[0] = input.handle;

    // BDA50 and its three children are integer only. On an interrupted
    // access or changed hardware controls, publish the exact ABI through
    // the ordinary load path after restoring the caller's FP environment.
    std::optional<SourcePhysicsContactRuntimeAbi> changed;
    try {
        WakeEnvironment scope(active.mxcsr);
        try {
            run_bda50(child);
        } catch (...) {
            changed.emplace(child.save());
            throw;
        }
        const auto result = native_motion_transfer::controls();
        if (result.x87_control_word != active.x87_control_word || result.mxcsr != active.mxcsr ||
            child.fp.word() != child.fp.status)
            changed.emplace(child.save());
        else {
            native_frame_tick::copy_live_state(parent, child);
            scope.completed();
        }
    } catch (...) {
        if (changed) parent.load(*changed);
        throw;
    }
    if (changed) parent.load(*changed);
#else
    throw std::logic_error("TU1.5 wake transfer requires the x86 FP backend");
#endif
}
} // namespace halo2::native_frame_wake

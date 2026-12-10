#pragma once

#include "physics/vehicles/native_tu15_vehicle_wheel_stage.hpp"

namespace halo2::native_vehicle_descriptor_decrement_20fa84_detail {
using namespace native_vehicle_wheel_stage_detail;

inline constexpr std::uint32_t decrement = 0x20b184u, reread = 0x20b188u, branch = 0x20b18du;
inline constexpr std::uint32_t retry = 0x20b0c0u, advance = 0x20b193u;
inline constexpr std::uint32_t sites[]{decrement,reread,branch};

inline void decrement_count(MotionState &state) {
    const auto address=state.gp[7]+8u;
    const auto old=r(state.memory,address,2);
    auto flags=state.flags;
    const auto count=flags.increment(old,2,true);
    if (state.observe) {
        const SourcePhysicsContactRecordObserver after_write=[&](const auto &event) {
            state.flags=flags;
            state.observe(event);
        };
        w(state.memory,after_write,decrement,address,2,count);
    } else {
        w(state.memory,{},decrement,address,2,count);
        state.flags=flags;
    }
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
inline std::uint32_t update_descriptor(MotionState &state,Provider &io) {
    io.at(decrement);
    decrement_count(state);
    if (!io.admitted()) return reread;

    state.flags.minus(io.word(reread,state.gp[7]+8u,2),0u,2);
    io.at(branch);
    return !state.flags.zf && state.flags.sf==state.flags.of ? retry : advance;
}
#endif

inline std::uint32_t bridge(MotionState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference=[] {
        const auto *value=std::getenv("HALO2_REFERENCE_VEHICLE_DESCRIPTOR_DECREMENT_20FA84");
        return value && *value;
    }();
    if (!reference) return run_stage_with_exit(state,sites,update_descriptor);
#else
    (void)state;
#endif
    return 0;
}
} // namespace halo2::native_vehicle_descriptor_decrement_20fa84_detail

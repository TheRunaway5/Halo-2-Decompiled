#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/vehicles/native_tu15_vehicle_wheel_stage.hpp"

namespace halo2::native_vehicle_explicit_calls_detail {
using namespace native_vehicle_wheel_stage_detail;

inline bool reference() {
    static const bool enabled = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_VEHICLE_EXPLICIT_CALLS");
        return value && *value;
    }();
    return enabled;
}

template<std::uint32_t Site, class Dispatch>
bool call(MotionState &state,std::uint32_t target,Dispatch dispatch) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (reference()) return false;
    constexpr std::array sites{Site};
    return run_stage_with_exit(state,sites,[&](MotionState &live,Provider &io) {
        io.at(Site);
        native_two_bone_solve::push_word(live,Site,Site+image_delta+5u);
        dispatch(live,target,Site);
        return 1u;
    }) != 0;
#else
    (void)state;
    (void)target;
    (void)dispatch;
    return false;
#endif
}

inline constexpr std::uint32_t wheel_reload = 0x20a12cu;
inline constexpr std::uint32_t clear_wheel_index = 0x20a130u;
inline constexpr std::uint32_t wheel_join = 0x20a132u;

inline std::uint32_t reload_wheel(MotionState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (reference()) return 0;
    constexpr std::array sites{wheel_reload,clear_wheel_index};
    return run_stage(state,sites,wheel_join,[](MotionState &live,Provider &io) {
        live.gp[6] = io.word(wheel_reload,live.gp[4]+0x50u);
        io.at(clear_wheel_index);
        live.gp[3] = live.flags.logic(0u,4);
    });
#else
    (void)state;
    return 0;
#endif
}

} // namespace halo2::native_vehicle_explicit_calls_detail

#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/vehicles/native_tu15_vehicle_wheel_stage.hpp"

namespace halo2::native_vehicle_contact_release_call_20f8f4_detail {
using namespace native_vehicle_wheel_stage_detail;

inline constexpr std::uint32_t call_site = 0x20aff9u;
inline constexpr std::uint32_t return_site = 0x20affeu;
inline constexpr std::uint32_t advance_wheel = 0x20b000u;
inline constexpr std::uint32_t release_target = 0x20fcb0u;
inline constexpr std::uint32_t sites[]{0x20aff4u, 0x20aff6u, 0x20aff7u, 0x20aff9u, 0x20affeu};

inline void push_reference(MotionState &state, std::uint32_t pc, std::uint32_t value) {
    if (state.image == SourcePhysicsContactImage::TitleUpdate15)
        native_two_bone_solve::push_word(state, pc, value);
    else state.push(pc, value);
}

template<class Dispatch>
std::uint32_t bridge(MotionState &state, Dispatch dispatch) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_VEHICLE_CONTACT_RELEASE_CALL_20F8F4");
        return value && *value;
    }();
    if (!reference) return run_stage_with_exit(state, sites, [&](MotionState &live, Provider &io) {
        io.at(0x20aff4u);
        native_two_bone_solve::push_word(live, 0x20aff4u, 0u);
        if (!io.admitted()) return 0x20aff6u;
        io.at(0x20aff6u);
        native_two_bone_solve::push_word(live, 0x20aff6u, live.gp[2]);
        if (!io.admitted()) return 0x20aff7u;
        io.at(0x20aff7u);
        live.gp[0] = live.gp[5];

        // An observer can activate during the return-address write. The
        // original child must still run once with that committed return.
        io.at(call_site);
        native_two_bone_solve::push_word(live, call_site, return_site + image_delta);
        dispatch(live, release_target, call_site);
        if (!io.admitted()) return return_site;
        io.at(return_site);
        return advance_wheel;
    });
#else
    (void)state;
    (void)dispatch;
#endif
    return 0;
}

} // namespace halo2::native_vehicle_contact_release_call_20f8f4_detail

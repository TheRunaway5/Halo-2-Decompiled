#pragma once

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_object_bitmap_scan.hpp"

namespace halo2::native_world_object_distance {

template<class State>
bool enabled(const State &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_WORLD_OBJECT_DISTANCE");
        return value && *value && *value != '0';
    }();
    return !reference && state.selected_observation_pcs && state.image == SourcePhysicsContactImage::TitleUpdate15;
}

template<class State, class ValidateTarget>
void run(State &state, ValidateTarget &&validate_target) {
    using native_tu15_leaves::ordered_mul_ss;
    using native_world_leaves_detail::edx;
    using native_world_leaves_detail::ordered_add_ss;
    using physics_step_detail::r;

    native_world_object_bitmap_scan::Frame frame{state};
    auto &xmm = state.xmm;
    frame.at(0x231004u);
    validate_target(r(state.memory,0x231038u+frame.gp[edx]*4u,4));

    frame.at(0x23100bu);
    xmm[4] = xmm[2];
    frame.at(0x23100eu);
    xmm[4] = ordered_mul_ss(xmm[4],xmm[2]);
    frame.at(0x231012u);
    xmm[1] = ordered_mul_ss(xmm[1],xmm[1]);
    frame.at(0x231016u);
    xmm[2] = xmm[3];
    frame.at(0x231019u);
    xmm[1] = ordered_add_ss(xmm[1],xmm[4]);
    frame.at(0x23101du);
    xmm[2] = ordered_mul_ss(xmm[2],xmm[3]);
    frame.at(0x231021u);
    xmm[1] = ordered_add_ss(xmm[1],xmm[2]);
    frame.at(0x231025u);
    frame.flags.scalar_compare(xmm[1],xmm[0],false);
    frame.at(0x231028u);
    if (!frame.flags.cf && !frame.flags.zf) return;
    frame.at(0x23102eu);
    xmm[0] = xmm[1];
    frame.at(0x231031u);
}
} // namespace halo2::native_world_object_distance

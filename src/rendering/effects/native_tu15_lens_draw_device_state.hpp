#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_lens_draw_device_state {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::esp;
using physics_step_detail::r;
using physics_step_detail::w;

constexpr std::uint32_t device_global = 0x411568u;
constexpr std::uint32_t state_offset = 0x784u;

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LENS_DRAW_DEVICE_STATE");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 ||
        state.instruction_cursor || state.services.instruction)
        return 0;

    auto &gp = state.gp;
    native_two_bone_solve::push_word(state,0x4044b0u,gp[ecx]);
    if (state.services.instruction)
        return 0x4044b1u;
    state.flags.logic(gp[eax],4);
    native_two_bone_solve::push_word(state,0x4044b3u,gp[ebx]);
    if (state.services.instruction)
        return 0x4044b4u;
    gp[ebx] = r(state.memory,device_global);
    if (state.services.instruction)
        return 0x4044bau;
    gp[ecx] = r(state.memory,gp[ebx]+state_offset);
    if (state.services.instruction)
        return 0x4044c0u;
    w(state.memory,state.observe,0x4044c0u,gp[esp]+4u,4,gp[ecx]);
    if (state.services.instruction)
        return 0x4044c4u;
    w(state.memory,state.observe,0x4044c4u,gp[ebx]+state_offset,4,gp[eax]);
    if (state.services.instruction)
        return 0x4044cau;
    return state.flags.zf ? 0x4044ccu : 0x404532u;
}
} // namespace halo2::native_lens_draw_device_state

#pragma once
#include "native_campaign_ai_goal_port_tu15.hpp"

#ifdef HALO2_NATIVE_GOAL_EVALUATION_X86
#include "physics/runtime/native_tu15_collision_ray.hpp"

namespace halo2::campaign_ai_floor_probe {
using namespace goal_tu15;

// Bind the existing native world ray to the actual 276EAC call frame.
inline void cast_world_ray(
    const Port &port, u32 site, u32 entry, SourcePhysicsWorldRuntimeAbi &abi) {
    const auto sp = abi.gp[4];
    if (site != 0x276eacu || entry != 0x16c620u || port.r32(sp) != site + 5u ||
        !abi.floating_point || abi.x87_depth || abi.active_mmx)
        throw NativeCampaignAiPerformRequiredOwnerTu15(site, entry);
    const native_collision_ray_detail::Arguments args{
        sp, port.r32(sp + 4u), port.r32(sp + 8u), port.r32(sp + 12u),
        port.r32(sp + 16u), port.r32(sp + 20u), port.r32(sp + 24u)};
    NativeTu15PhysicsFrameFp fp{abi.floating_point->x87_control_word, abi.x87_status,
                                abi.floating_point->mxcsr};
    require_masked(fp, "Native floor collision");
    const auto top = fp.status & 0x3800u;
    u32 result{};
    std::string refusal;
    if (!native_collision_ray_detail::run_native(port.memory, args, port.observe, result, fp, refusal))
        throw std::runtime_error("Native floor collision 276EAC -> 16C620 requires " + refusal);
    if ((fp.status & 0x3800u) != top)
        throw std::runtime_error("Native floor collision changed the x87 stack depth");
    // Its private scratch and dead caller-clobbered registers are outside the
    // existing 16C620 provider contract.
    abi.gp[0] = result;
    abi.gp[4] = sp + 0x1cu;
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{fp.control_word, fp.mxcsr};
    abi.x87_status = fp.status;
}

inline NativeCampaignAiPerformCalleeTu15 bind_world_ray(const Port &port) {
    if (!dynamic_cast<SourceRuntimeMemory *>(&port.memory)) return {};
    return [port](u32 site, u32 entry, auto &state) {
        cast_world_ray(port, site, entry, state);
    };
}
}
#endif

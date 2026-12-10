#include "halo2/source_objective_waypoint_tu15.hpp"
#include "halo2/native_tu15_render_object_ownership.hpp"

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "gameplay/multiplayer/source_objective_waypoint_draw_tu15_internal.hpp"
#include "halo2/detail/native_tu15_arithmetic_environment.hpp"

namespace halo2 {
SourceObjectiveWaypointVisibilityRayTu15 source_objective_waypoint_visibility_ray_tu15(
    const SourcePhysicsContactMemory& memory,std::uint32_t descriptor,std::uint32_t origin,std::uint32_t endpoint) {
    using source_objective_waypoint_draw_tu15_detail::read;
    const auto word=[&](std::uint32_t at){return read<std::uint32_t>(memory,at);};
    constexpr std::uint32_t none=0xffffffffu;
    const auto user=word(0x4c66f8u);
    auto viewer=none;
    if(user!=none) {
        const auto player=word(word(0x4f54f0u)+0xcu+user*4u);
        if(player!=none) {
            const auto player_rows=word(word(0x4f54f4u)+0x44u);
            const auto unit=word(player_rows+(player&0xffffu)*0x21cu+0x2cu);
            viewer=native_tu15_render_root_owner(memory,unit);
        }
    }
    const auto target=word(descriptor+0x20u);
    return {read<Vec3>(memory,origin),read<Vec3>(memory,endpoint),0x16808c2du,viewer,target};
}

Vec3 source_objective_waypoint_ray_displacement_tu15(Vec3 origin,Vec3 endpoint,NativeTu15PhysicsFrameFp& fp) {
    detail::NativeTu15ArithmeticEnvironment environment(fp);
    using source_objective_waypoint_draw_tu15_detail::subtract;
    return {subtract(endpoint.x,origin.x),subtract(endpoint.y,origin.y),subtract(endpoint.z,origin.z)};
}
} // namespace halo2
#endif

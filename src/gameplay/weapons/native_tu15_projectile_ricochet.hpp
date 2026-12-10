#pragma once

#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_ricochet_tu15 {

using physics_world_runtime_detail::WorldState;
using physics_step_detail::f;
using physics_step_detail::r;
using physics_step_detail::u;
using physics_step_detail::w;

enum class Response { bounce, bounce_dud };

template<Response response>
bool matches_response(WorldState &state) {
    constexpr bool dud = response == Response::bounce_dud;
    state.instruction_literal(dud ? 0x100406u : 0x1006a5u);
    state.flags.minus(state.reg(0, 2, 0), dud ? 5u : 4u, 2);
    state.instruction_literal(dud ? 0x10040au : 0x1006a9u);
    return state.flags.zf;
}

inline float multiply(float a, float b) {
    return _mm_cvtss_f32(native_tu15_leaves::ordered_mul_ss(_mm_set_ss(a), _mm_set_ss(b)));
}

inline float add(float a, float b) {
    return _mm_cvtss_f32(native_world_leaves_detail::ordered_add_ss(_mm_set_ss(a), _mm_set_ss(b)));
}

inline float subtract(float a, float b) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto result = _mm_set_ss(a);
    asm volatile("subss %1,%0" : "+x"(result) : "x"(_mm_set_ss(b)));
    return _mm_cvtss_f32(result);
#else
    return _mm_cvtss_f32(_mm_sub_ss(_mm_set_ss(a), _mm_set_ss(b)));
#endif
}

// TU1.5 FFA60 reflects the impact velocity and adds its change to the
// remaining travel vector. The surrounding owner consumes the source ABI.
inline void apply(WorldState &state, Response response) {
    auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    auto read = [&](std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return r(state.memory, address, 4);
    };
    auto scalar = [&](std::uint32_t pc, std::uint32_t address) { return f(read(pc, address)); };
    auto store = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t bits) {
        at(pc);
        w(state.memory, state.observe, pc, address, 4, bits);
    };
    // The enclosing ABI also survives a guarded memory fault. Publish the
    // scalar scratch values before the next fallible source access.
    auto publish = [&](unsigned lane, float value) {
        state.xmm[lane] = _mm_set_ss(value);
        return value;
    };
    const auto frame = state.gp[4];
    const auto normal = state.gp[5] + 0x28u;
    const auto travel = state.gp[6];
    if (response == Response::bounce_dud) {
        // The incoming contact has already used this damage scale.
        // Carry a dud into any subsequent contact on the reflected path.
        store(0x100410u, state.gp[3] + 0x188u, u(_mm_cvtss_f32(state.xmm[5])));
    }

    const auto velocity = read(0x100418u, frame + 0x238u);
    state.gp[0] = velocity;
    const auto velocity_y = publish(0, scalar(0x10041fu, velocity + 4u));
    const auto projection_y = publish(0, multiply(velocity_y, scalar(0x100424u, normal + 4u)));
    const auto normal_x = publish(1, scalar(0x100429u, normal));
    const auto projection_x = publish(1, multiply(normal_x, scalar(0x10042eu, velocity)));
    const std::array incoming{
        publish(3, scalar(0x100432u, velocity)),
        publish(4, scalar(0x100436u, velocity + 4u)),
        publish(5, scalar(0x10043bu, velocity + 8u)),
    };
    const auto material = read(0x100440u, frame + 0x14u);
    state.gp[1] = material;
    constexpr std::uint32_t source_one = 0x46a0d0u;
    const auto parallel_one = publish(6, scalar(0x100444u, source_one));
    const auto parallel_retention = publish(6, subtract(parallel_one, scalar(0x10044cu, material + 0x50u)));
    at(0x100451u);
    const auto projection_xy = publish(0, add(projection_y, projection_x));
    const auto velocity_z = publish(1, scalar(0x100455u, velocity + 8u));
    const auto projection_z = publish(1, multiply(velocity_z, scalar(0x10045au, normal + 8u)));
    at(0x10045fu);
    const auto normal_speed = publish(0, add(projection_xy, projection_z));

    at(0x100463u);
    publish(1, normal_speed);
    const auto projected_x = publish(1, multiply(normal_speed, scalar(0x100466u, normal)));
    at(0x10046bu);
    publish(2, normal_speed);
    const auto projected_z = publish(0, multiply(normal_speed, scalar(0x10046eu, normal + 8u)));
    const auto projected_y = publish(2, multiply(normal_speed, scalar(0x100473u, normal + 4u)));
    at(0x100478u);
    publish(7, projected_z);
    const auto perpendicular_one = publish(0, scalar(0x10047bu, source_one));
    const auto perpendicular_retention = publish(0, subtract(perpendicular_one, scalar(0x100483u, material + 0x54u)));
    const std::array projected{projected_x, projected_y, projected_z};
    std::array<float, 3> tangent;
    constexpr std::array tangent_sites{0x10048cu, 0x100490u, 0x100488u};
    constexpr std::array damping_sites{0x100498u, 0x10049cu, 0x100494u};
    constexpr std::array component_order{2u, 0u, 1u};
    for (auto axis : component_order) {
        at(tangent_sites[axis]);
        tangent[axis] = publish(3 + axis, subtract(incoming[axis], projected[axis]));
    }
    for (auto axis : component_order) {
        at(damping_sites[axis]);
        tangent[axis] = publish(3 + axis, multiply(tangent[axis], parallel_retention));
    }

    // The frame publishes each component before rereading the old velocity
    // and remaining travel. Keep the order for observed or guarded memory.
    struct ComponentSites { std::uint32_t damping, reflection, scratch, incoming, travel, reload; };
    constexpr std::array sites{
        ComponentSites{0x1004a0u, 0x1004a4u, 0x1004a8u, 0x1004aeu, 0x1004b2u, 0x1004b6u},
        ComponentSites{0x1004bau, 0x1004beu, 0x1004c2u, 0x1004c8u, 0x1004cdu, 0x1004d2u},
        ComponentSites{0x1004d6u, 0x1004dau, 0x1004deu, 0x1004e4u, 0x1004e9u, 0x100501u},
    };
    constexpr std::array impulse_lanes{1u, 2u, 7u};
    constexpr std::array reflected_registers{1u, 2u};
    std::array<float, 3> reflected_travel;
    for (unsigned axis = 0; axis < sites.size(); ++axis) {
        const auto &site = sites[axis];
        const auto offset = axis * 4u;
        at(site.damping);
        const auto impulse = publish(impulse_lanes[axis], multiply(projected[axis], perpendicular_retention));
        at(site.reflection);
        const auto reflected = publish(3 + axis, subtract(tangent[axis], impulse));
        store(site.scratch, frame + 0x4cu + offset, u(reflected));
        const auto change = publish(3 + axis, subtract(reflected, scalar(site.incoming, velocity + offset)));
        reflected_travel[axis] = publish(3 + axis, add(change, scalar(site.travel, travel + offset)));
        if (axis < reflected_registers.size())
            state.gp[reflected_registers[axis]] = read(site.reload, frame + 0x4cu + offset);
    }
    store(0x1004eeu, travel + 8u, u(reflected_travel[2]));
    at(0x1004f3u);
    state.xmm[5] = _mm_setzero_ps();
    store(0x1004f6u, travel, u(reflected_travel[0]));
    store(0x1004fau, travel + 4u, u(reflected_travel[1]));
    store(0x1004ffu, velocity, state.gp[1]);
    state.gp[1] = read(sites[2].reload, frame + 0x54u);
    store(0x100505u, velocity + 4u, state.gp[2]);
    store(0x100508u, velocity + 8u, state.gp[1]);
}

} // namespace halo2::native_projectile_ricochet_tu15

#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_projectile_collision_step {

// The collision query has already produced its fraction. Consume that
// fraction, move the frame to the hit, and leave the remaining tick in place
// for the response and the next ray. The caller owns both external calls.
template<class At, class Accessed>
void move_to_hit(physics_world_runtime_detail::WorldState &state, At at, Accessed accessed) {
    using namespace physics_step_detail;
    using native_world_leaves_detail::ordered_add_ss;
    using native_tu15_leaves::ordered_difference_ss;
    using native_tu15_leaves::ordered_mul_ss;

    auto &gp = state.gp;
    auto &xmm = state.xmm;
    auto &flags = state.flags;
    const auto frame = gp[4];
    const auto projectile_flags = gp[5] + 0x12cu;
    const auto origin = gp[6];
    auto read_at = [&](std::uint32_t pc, std::uint32_t address) {
        at(pc);
        const auto value = r(state.memory, address, 4);
        accessed();
        return value;
    };
    auto scalar_at = [&](std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(read_at(pc, address)));
    };
    auto publish_at = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, address, 4, value);
        accessed();
    };

    xmm[3] = scalar_at(0xfe855u, frame + 0xd0u);
    xmm[0] = scalar_at(0xfe85eu, 0x46a0d0u);
    xmm[1] = scalar_at(0xfe866u, frame + 0x14u);
    xmm[1] = ordered_difference_ss(xmm[1], scalar_at(0xfe86cu, origin + 4u));
    xmm[2] = scalar_at(0xfe871u, frame + 0x18u);
    xmm[2] = ordered_difference_ss(xmm[2], scalar_at(0xfe877u, origin + 8u));
    gp[0] = read_at(0xfe87cu, projectile_flags);
    at(0xfe882u); xmm[0] = ordered_difference_ss(xmm[0], xmm[3]);
    xmm[0] = ordered_mul_ss(xmm[0], scalar_at(0xfe886u, frame + 0x20u));
    publish_at(0xfe88cu, frame + 0x20u, u(_mm_cvtss_f32(xmm[0])));

    xmm[0] = scalar_at(0xfe892u, frame + 0x10u);
    xmm[0] = ordered_difference_ss(xmm[0], scalar_at(0xfe898u, origin));
    at(0xfe89cu); xmm[0] = ordered_mul_ss(xmm[0], xmm[3]);
    xmm[0] = ordered_add_ss(xmm[0], scalar_at(0xfe8a0u, origin));
    publish_at(0xfe8a4u, frame + 0x10u, u(_mm_cvtss_f32(xmm[0])));
    xmm[0] = scalar_at(0xfe8aau, frame + 0xfcu);
    at(0xfe8b3u); gp[0] = flags.logic(gp[0] | 0x800u, 4);
    flags.scalar_compare(xmm[0], scalar_at(0xfe8b8u, 0x456918u), false);

    at(0xfe8bfu); xmm[1] = ordered_mul_ss(xmm[1], xmm[3]);
    xmm[1] = ordered_add_ss(xmm[1], scalar_at(0xfe8c3u, origin + 4u));
    at(0xfe8c8u); xmm[2] = ordered_mul_ss(xmm[2], xmm[3]);
    xmm[2] = ordered_add_ss(xmm[2], scalar_at(0xfe8ccu, origin + 8u));
    publish_at(0xfe8d1u, frame + 0x14u, u(_mm_cvtss_f32(xmm[1])));
    publish_at(0xfe8d7u, frame + 0x18u, u(_mm_cvtss_f32(xmm[2])));
    publish_at(0xfe8ddu, projectile_flags, gp[0]);
    at(0xfe8e3u);
    if (!flags.cf && !flags.zf) {
        at(0xfe8e5u); gp[0] = flags.logic(gp[0] | 4u, 4);
        publish_at(0xfe8e8u, projectile_flags, gp[0]);
    }
}

inline void advance_to_hit(physics_world_runtime_detail::WorldState &state) {
    move_to_hit(state, [&](std::uint32_t pc) { state.instruction_literal(pc); }, [] {});
}

inline std::uint32_t run(physics_world_runtime_detail::WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_QUIET_COLLISION_STEP");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    const auto *cursor = state.live_instruction_cursor();
    auto *position = cursor ? cursor->position : nullptr;
    const auto quiet = [&] {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state, cursor, position);
    };
    if (!quiet())
        return 0;
    struct Resume { std::uint32_t pc; };
    bool provider_returned = false;
    try {
        move_to_hit(state, [&](std::uint32_t pc) {
            if (provider_returned && !quiet())
                throw Resume{pc};
            provider_returned = false;
            if (position)
                *position = pc;
        }, [&] { provider_returned = true; });
        return 0xfe8eeu;
    } catch (Resume next) {
        return next.pc;
    }
}

} // namespace halo2::native_projectile_collision_step

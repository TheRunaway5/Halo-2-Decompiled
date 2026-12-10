#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include <cstdlib>

namespace halo2::native_projectile_contact_ray {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t call_site = 0xfe848u;
constexpr std::uint32_t return_site = 0xfe84du;
constexpr std::uint32_t advance_to_hit = 0xfe855u;
constexpr std::uint32_t no_hit = 0xfe97cu;

class Admission {
    WorldState &state;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;

public:
    explicit Admission(WorldState &s) : state(s) {}

    bool quiet() const {
        return native_projectile_collision_vector::Frame::quiet(state, cursor, position);
    }

    void at(std::uint32_t pc) const {
        if (position)
            *position = pc;
    }
};

inline std::uint32_t route_after_query(WorldState &state, const Admission &admission) {
    admission.at(return_site);
    state.flags.logic(state.reg(eax, 1, 0), 1);
    admission.at(0xfe84fu);
    return state.flags.zf ? no_hit : advance_to_hit;
}

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_RAY");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    const Admission admission(state);
    if (!admission.quiet())
        return 0;

    auto &gp = state.gp;
    admission.at(0xfe82eu);
    gp[ebx] = physics_step_detail::r(state.memory, gp[esp] + 0x12cu);
    if (!admission.quiet())
        return 0xfe835u;
    admission.at(0xfe835u);
    gp[eax] = gp[esp] + 0xccu;
    admission.at(0xfe83cu);
    native_two_bone_solve::push_word(state, 0xfe83cu, gp[eax]);
    if (!admission.quiet())
        return 0xfe83du;
    admission.at(0xfe83du);
    gp[edi] = gp[esp] + 0x58u;
    admission.at(0xfe841u);
    gp[ecx] = gp[ebx];
    admission.at(0xfe843u);
    physics_step_detail::w(state.memory, state.observe, 0xfe843u, gp[esp] + 0x22u, 1, 1u);
    if (!admission.quiet())
        return call_site;
    admission.at(call_site);
    native_two_bone_solve::push_word(state, call_site, return_site);
    invoke();
    if (!admission.quiet())
        return return_site;
    return route_after_query(state, admission);
}
} // namespace halo2::native_projectile_contact_ray

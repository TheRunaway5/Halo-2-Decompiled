#pragma once

#include "halo2/source_physics_store_observers_tu15.hpp"

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_projectile_contact_motion {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;

constexpr std::uint32_t next_call = 0xfe665u;
struct Resume { std::uint32_t pc; };

class Motion {
    WorldState &state;
    decltype(WorldState::xmm) &x = state.xmm;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    std::uint32_t definition(unsigned offset) const { return state.gp[3] + offset; }
    std::uint32_t local(unsigned offset) const { return state.gp[4] + offset; }
    std::uint32_t projectile(unsigned offset) const { return state.gp[5] + offset; }

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet())
            throw Resume{pc};
        provider_returned = false;
        if (position)
            *position = pc;
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        const auto value = physics_step_detail::r(state.memory, address, 4);
        provider_returned = true;
        return _mm_set_ss(physics_step_detail::f(value));
    }

    void publish(std::uint32_t pc, std::uint32_t address, __m128 value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, 4,
            physics_step_detail::u(_mm_cvtss_f32(value)));
        provider_returned = true;
    }

public:
    explicit Motion(WorldState &s) : state(s) {}

    bool quiet() const {
        if ((_mm_getcsr() & 0x1f80u) != 0x1f80u)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) &&
            (cursor->observation_only_stores || source_physics_store_observer_is_read_only_tu15(state.observe)) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t execute() {
        x[0] = scalar(0xfe585u, definition(0x180u));
        x[0] = _mm_sub_ss(x[0], scalar(0xfe58du, definition(0x17cu)));
        x[3] = scalar(0xfe595u, local(0x9cu));
        x[2] = scalar(0xfe59eu, local(0xa0u));
        x[4] = scalar(0xfe5a7u, local(0xa4u));
        at(0xfe5b0u);
        x[0] = ordered_mul_ss(x[0], x[1]);
        x[0] = ordered_add_ss(x[0], scalar(0xfe5b4u, definition(0x17cu)));
        x[0] = ordered_mul_ss(x[0], scalar(0xfe5bcu, projectile(0x16cu)));
        at(0xfe5c4u);
        x[1] = x[0];
        x[1] = _mm_sub_ss(x[1], scalar(0xfe5c7u, projectile(0x190u)));
        publish(0xfe5cfu, projectile(0x190u), x[0]);
        x[0] = ordered_mul_ss(x[0], scalar(0xfe5d7u, local(0x20u)));
        x[0] = ordered_add_ss(x[0], scalar(0xfe5ddu, projectile(0x194u)));
        publish(0xfe5e5u, projectile(0x194u), x[0]);

        x[0] = scalar(0xfe5edu, state.gp[6]);
        at(0xfe5f1u);
        x[3] = ordered_mul_ss(x[3], x[1]);
        x[3] = ordered_add_ss(x[3], scalar(0xfe5f5u, local(0x10u)));
        at(0xfe5fbu);
        x[0] = ordered_add_ss(x[0], x[3]);
        at(0xfe5ffu);
        x[2] = ordered_mul_ss(x[2], x[1]);
        at(0xfe603u);
        x[4] = ordered_mul_ss(x[4], x[1]);
        x[1] = scalar(0xfe607u, 0x46a0ccu);
        x[4] = ordered_add_ss(x[4], scalar(0xfe60fu, local(0x18u)));
        at(0xfe615u);
        x[0] = ordered_mul_ss(x[0], x[1]);
        publish(0xfe619u, local(0x48u), x[0]);

        x[0] = scalar(0xfe61fu, projectile(0x8cu));
        at(0xfe627u);
        x[2] = ordered_add_ss(x[2], x[5]);
        at(0xfe62bu);
        x[0] = ordered_add_ss(x[0], x[2]);
        at(0xfe62fu);
        x[0] = ordered_mul_ss(x[0], x[1]);
        publish(0xfe633u, local(0x4cu), x[0]);

        x[0] = scalar(0xfe639u, projectile(0x90u));
        at(0xfe641u);
        x[0] = ordered_add_ss(x[0], x[4]);
        at(0xfe645u);
        x[0] = ordered_mul_ss(x[0], x[1]);
        at(0xfe649u);
        state.set(0, local(0x10u), 4, 0);
        publish(0xfe64du, local(0x10u), x[3]);
        publish(0xfe653u, local(0x14u), x[2]);
        publish(0xfe659u, local(0x18u), x[4]);
        publish(0xfe65fu, local(0x50u), x[0]);
        return next_call;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_MOTION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    Motion motion(state);
    if (!motion.quiet())
        return 0;
    try {
        return motion.execute();
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_contact_motion

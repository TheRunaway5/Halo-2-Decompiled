#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include <cstdlib>

namespace halo2::native_projectile_contact_motion_gate {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;

constexpr std::uint32_t prepare_motion = 0xfe585u;
constexpr std::uint32_t use_existing_motion = 0xfe6c8u;
constexpr std::uint32_t outside_speed_range = 0xfe6e6u;
struct Resume { std::uint32_t pc; };

class Gate {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
    decltype(WorldState::xmm) &x = state.xmm;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet())
            throw Resume{pc};
        provider_returned = false;
        if (position)
            *position = pc;
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        const auto value = physics_step_detail::r(state.memory, address, 4);
        provider_returned = true;
        return value;
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(physics_step_detail::f(read(pc, address)));
    }

    void publish(std::uint32_t pc, unsigned offset, std::uint32_t value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, gp[esp] + offset, 4, value);
        provider_returned = true;
    }

    bool compare_speed(std::uint32_t compare, std::uint32_t lahf, std::uint32_t test, std::uint32_t branch) {
        at(compare);
        flags.scalar_compare(x[0], x[3], true);
        at(lahf);
        state.set(eax, flags.bits() | 2u, 1, 8);
        at(test);
        flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
        at(branch);
        return flags.pf;
    }

public:
    explicit Gate(WorldState &s) : state(s) {}

    bool quiet() const {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state, cursor, position);
    }

    std::uint32_t execute() {
        gp[edx] = read(0xfe4ebu, gp[ebp] + 0x12cu);
        at(0xfe4f1u);
        gp[edx] = flags.right(gp[edx], 8, 4, false);
        at(0xfe4f4u);
        flags.logic(gp[edx] & 1u, 1);
        at(0xfe4f7u);
        if (!flags.zf)
            return use_existing_motion;

        x[0] = scalar(0xfe4fdu, gp[ebx] + 0x17cu);
        if (!compare_speed(0xfe505u, 0xfe508u, 0xfe509u, 0xfe50cu))
            return outside_speed_range;
        x[0] = scalar(0xfe512u, gp[ebx] + 0x180u);
        if (!compare_speed(0xfe51au, 0xfe51du, 0xfe51eu, 0xfe521u))
            return outside_speed_range;

        x[0] = scalar(0xfe527u, gp[ebx] + 0x18cu);
        x[0] = ordered_mul_ss(x[0], scalar(0xfe52fu, gp[ebp] + 0x16cu));
        x[1] = scalar(0xfe537u, gp[ebp] + 0x194u);
        at(0xfe53fu);
        gp[eax] = gp[ebp] + 0x70u;
        gp[ecx] = read(0xfe542u, gp[eax]);
        gp[edx] = read(0xfe544u, gp[eax] + 4u);
        gp[eax] = read(0xfe547u, gp[eax] + 8u);
        at(0xfe54au);
        x[1] = ordered_difference_ss(x[1], x[0]);
        x[1] = ordered_mul_ss(x[1], scalar(0xfe54eu, gp[ebx] + 0x194u));
        at(0xfe556u);
        flags.scalar_compare(x[3], x[1], false);
        publish(0xfe559u, 0x9cu, gp[ecx]);
        publish(0xfe560u, 0xa0u, gp[edx]);
        publish(0xfe567u, 0xa4u, gp[eax]);
        at(0xfe56eu);
        if (!(flags.cf || flags.zf)) {
            at(0xfe570u);
            x[1] = x[3];
            at(0xfe573u);
            return prepare_motion;
        }

        x[0] = scalar(0xfe575u, 0x46a0d0u);
        at(0xfe57du);
        flags.scalar_compare(x[1], x[0], false);
        at(0xfe580u);
        if (!(flags.cf || flags.zf)) {
            at(0xfe582u);
            x[1] = x[0];
        }
        return prepare_motion;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_MOTION_GATE");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    Gate gate(state);
    if (!gate.quiet())
        return 0;
    try {
        return gate.execute();
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_contact_motion_gate

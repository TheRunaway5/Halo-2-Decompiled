#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include <cstdlib>

namespace halo2::native_projectile_motion_inputs {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t reset = 0xfe6c5u;
constexpr std::uint32_t acceleration = 0xfe6c8u;
constexpr std::uint32_t copy_vectors = 0xfe6e6u;
constexpr std::uint32_t apply_motion = 0xfe726u;
struct Resume { std::uint32_t pc; };

class Inputs {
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

    void copy_motion_vectors() {
        at(copy_vectors);
        gp[ecx] = gp[esi];
        gp[edx] = read(0xfe6e8u, gp[ecx]);
        gp[eax] = read(0xfe6eau, gp[ecx] + 4u);
        gp[ecx] = read(0xfe6edu, gp[ecx] + 8u);
        publish(0xfe6f0u, 0x10u, gp[edx]);
        at(0xfe6f4u);
        gp[edx] = gp[esi];
        publish(0xfe6f6u, 0x14u, gp[eax]);
        gp[eax] = read(0xfe6fau, gp[edx]);
        publish(0xfe6fcu, 0x18u, gp[ecx]);
        gp[ecx] = read(0xfe700u, gp[edx] + 4u);
        gp[edx] = read(0xfe703u, gp[edx] + 8u);
        publish(0xfe706u, 0x48u, gp[eax]);
        publish(0xfe70au, 0x4cu, gp[ecx]);
        publish(0xfe70eu, 0x50u, gp[edx]);
        at(0xfe712u);
    }

public:
    explicit Inputs(WorldState &s) : state(s) {}

    bool quiet() const {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state, cursor, position);
    }

    std::uint32_t execute(std::uint32_t entry) {
        if (entry == reset) {
            at(reset);
            x[3] = _mm_xor_ps(x[3], x[3]);
        } else if (entry == copy_vectors) {
            copy_motion_vectors();
        }

        gp[eax] = read(acceleration, gp[ebp] + 4u);
        at(0xfe6cbu);
        gp[eax] = flags.right(gp[eax], 3, 4, false);
        at(0xfe6ceu);
        flags.logic(gp[eax] & 1u, 1);
        at(0xfe6d0u);
        if (flags.zf) {
            gp[edx] = read(0xfe714u, 0x52be68u);
            x[0] = scalar(0xfe71au, gp[ebx] + 0x164u);
            x[0] = ordered_mul_ss(x[0], scalar(0xfe722u, gp[edx]));
        } else {
            gp[ecx] = read(0xfe6d2u, 0x52be68u);
            x[0] = scalar(0xfe6d8u, gp[ebx] + 0x170u);
            x[0] = ordered_mul_ss(x[0], scalar(0xfe6e0u, gp[ecx]));
            at(0xfe6e4u);
        }
        return apply_motion;
    }
};

inline std::uint32_t run(WorldState &state, std::uint32_t entry) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_MOTION_INPUTS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    Inputs inputs(state);
    if (!inputs.quiet())
        return 0;
    try {
        return inputs.execute(entry);
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_motion_inputs

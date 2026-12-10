#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_post_collision_update {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::esp;

struct Resume { std::uint32_t pc; };

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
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

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        const auto value = physics_step_detail::r(state.memory,address,width);
        provider_returned = true;
        return value;
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state,pc,value);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    std::uint32_t check_object() {
        gp[eax] = read(0xfefeau,0x4f3218u);
        flags.minus(read(0xfefefu,gp[eax]+0x0cu,1),4u,1);
        at(0xfeff3u);
        if (!flags.zf)
            return 0xff0e7u;

        gp[ecx] = read(0xfeff9u,0x4ecbd0u);
        gp[edx] = read(0xfefffu,gp[ecx]+0x44u);
        gp[eax] = read(0xff002u,gp[esp]+0x7cu);
        gp[edi] = read(0xff006u,gp[edx]+gp[eax]+8u);
        flags.minus(read(0xff00au,gp[edi]+0xd4u),0xffffffffu,4);
        at(0xff011u); state.set(eax,!flags.zf,1);
        at(0xff014u); flags.logic(state.reg(eax,1),1);
        at(0xff016u);
        if (flags.zf)
            return 0xff0e7u;
        flags.logic(read(0xff01cu,gp[edi]+4u,1)&1u,1);
        at(0xff020u);
        if (!flags.zf)
            return 0xff0edu;
        at(0xff026u); gp[eax] = gp[esi];
        push(0xff028u,0xff02du);
        return 0xbbd50u;
    }

    std::uint32_t prepare_object_update() {
        at(0xff02du); flags.logic(state.reg(eax,1),1);
        at(0xff02fu);
        if (flags.zf)
            return 0xff03fu;
        push(0xff031u,0u);
        push(0xff033u,0u);
        push(0xff035u,0u);
        push(0xff037u,1u);
        push(0xff039u,gp[esi]);
        push(0xff03au,0xff03fu);
        return 0xc0f60u;
    }
};

inline std::uint32_t run(WorldState &state, std::uint32_t (Frame::*phase)()) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_POST_COLLISION_UPDATE");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return (frame.*phase)();
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_post_collision_update

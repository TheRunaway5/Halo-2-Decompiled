#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_post_collision_request {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;
using physics_step_detail::r;

constexpr std::uint32_t entry = 0xff0c6u;
constexpr std::uint32_t request_call = 0xff0ddu;
constexpr std::uint32_t request_return = 0xff0e2u;
constexpr std::uint32_t recheck_collision = 0xfefeau;

struct Resume { std::uint32_t pc; };

class Frame {
    WorldState &state;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;

    void at(std::uint32_t pc) const {
        if (position)
            *position = pc;
    }

    void after_provider(std::uint32_t next) const {
        if (!quiet())
            throw Resume{next};
    }

    void push(std::uint32_t pc, std::uint32_t next, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state,pc,value);
        after_provider(next);
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    template<class Invoke>
    std::uint32_t run(Invoke &invoke) {
        auto &gp = state.gp;
        at(entry);
        state.flags.minus(r(state.memory,gp[esp]+0x44u,2),0u,2);
        after_provider(0xff0ccu);
        at(0xff0ccu); gp[ecx] = r(state.memory,gp[esp]+0x20u);
        after_provider(0xff0d0u);
        at(0xff0d0u); gp[esi] = r(state.memory,gp[esp]+0x12cu);
        after_provider(0xff0d7u);
        at(0xff0d7u); state.set(edx,state.flags.zf,1,0);
        push(0xff0dau,0xff0dbu,gp[ecx]);
        push(0xff0dbu,0xff0dcu,gp[edx]);
        push(0xff0dcu,request_call,gp[esi]);
        at(request_call);
        native_two_bone_solve::push_word(state,request_call,request_return);
        invoke();
        after_provider(request_return);
        at(request_return);
        return recheck_collision;
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_POST_COLLISION_REQUEST");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run(invoke);
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_post_collision_request

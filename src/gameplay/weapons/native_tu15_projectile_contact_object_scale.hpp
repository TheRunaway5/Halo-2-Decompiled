#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_halfword_bit_query.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_contact_object_scale {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;
using physics_step_detail::r;
using physics_step_detail::w;

constexpr std::uint32_t entry = 0xfe149u;
constexpr std::uint32_t exit = 0xfe197u;
constexpr std::uint32_t difficulty_owner = 0x1f19b0u;
constexpr std::uint32_t difficulty_call = 0xfe188u;
constexpr std::uint32_t difficulty_return = 0xfe18du;

inline std::uint32_t shifted_object_mask(WorldState &state) {
    return native_halfword_bit_query_detail::shifted_mask(state,state.gp[edx],state.reg(ecx,1));
}

struct Resume { std::uint32_t pc; };

class Frame {
    WorldState &state;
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
        const auto value = r(state.memory,address,width);
        provider_returned = true;
        return value;
    }

    void publish(std::uint32_t pc, __m128 value) {
        at(pc);
        w(state.memory,state.observe,pc,state.gp[esp]+0x40u,4,
            std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value))));
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    template<class Invoke>
    std::uint32_t run(Invoke &invoke) {
        auto &gp = state.gp;
        auto &flags = state.flags;
        gp[eax] = read(entry,gp[ebp]+0x144u);
        at(0xfe14fu); gp[eax] = flags.logic(gp[eax]&0xffffu,4);
        at(0xfe154u); gp[edx] = gp[eax]*3u;
        gp[eax] = read(0xfe157u,0x4ecbd0u);
        gp[ecx] = read(0xfe15cu,gp[eax]+0x44u);
        gp[eax] = read(0xfe15fu,gp[ecx]+gp[edx]*4u+8u);
        state.set(ecx,read(0xfe163u,gp[eax]+0xaau,1),1);
        at(0xfe169u); gp[edx] = 1u;
        at(0xfe16eu); gp[edx] = shifted_object_mask(state);
        at(0xfe170u); state.xmm[1] = state.xmm[0];
        publish(0xfe173u,state.xmm[1]);
        at(0xfe179u); flags.logic(state.reg(edx,1)&3u,1);
        at(0xfe17cu);
        if (flags.zf)
            return exit;

        flags.minus(read(0xfe17eu,gp[eax]+0x13cu),gp[edi],4);
        at(0xfe184u);
        if (flags.zf)
            return exit;

        at(0xfe186u);
        native_two_bone_solve::push_word(state,0xfe186u,0x13u);
        provider_returned = true;
        at(difficulty_call);
        native_two_bone_solve::push_word(state,difficulty_call,difficulty_return);
        invoke(difficulty_owner,difficulty_call,false);
        provider_returned = true;
        at(difficulty_return);
        state.xmm[0] = ordered_mul_ss(state.xmm[0],state.xmm[1]);
        publish(0xfe191u,state.xmm[0]);
        return exit;
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_OBJECT_SCALE");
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
} // namespace halo2::native_projectile_contact_object_scale

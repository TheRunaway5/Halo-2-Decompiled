#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_response_frame {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::esp;
using native_world_leaves_detail::ordered_add_ss;
using native_tu15_leaves::ordered_mul_ss;

struct Resume {
    std::uint32_t pc;
};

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

    std::uint32_t read(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        const auto value = physics_step_detail::r(state.memory,address,4);
        provider_returned = true;
        return value;
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(pc,address))));
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state,pc,value);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    // Each CALL owns its return-address write. The generated caller invokes
    // the existing child and starts a new phase at the original return PC.
    std::uint32_t prepare_object_placement() {
        gp[esi] = read(0xfeef3u,gp[esp]+0x12cu);
        push(0xfeefau,0u);
        at(0xfeefcu); gp[edx] = gp[esp]+0xecu;
        push(0xfef03u,gp[edx]);
        push(0xfef04u,gp[esi]);
        at(0xfef05u); gp[edx] = gp[esp]+0x30u;
        at(0xfef09u); gp[ecx] = gp[esp]+0x3cu;
        at(0xfef0du); gp[eax] = gp[esp]+0x60u;
        push(0xfef11u,0xfef16u);
        return 0xb95d0u;
    }

    std::uint32_t prepare_linear_velocity() {
        push(0xfef16u,0u);
        at(0xfef18u); gp[edi] = flags.logic(0u,4);
        at(0xfef1au); gp[ecx] = gp[esp]+0x14u;
        at(0xfef1eu); gp[eax] = gp[esi];
        push(0xfef20u,0xfef25u);
        return 0xb9770u;
    }

    std::uint32_t prepare_component_velocity() {
        push(0xfef25u,1u);
        push(0xfef27u,gp[edi]);
        at(0xfef28u); gp[ebx] = gp[esp]+0x18u;
        at(0xfef2cu); gp[eax] = gp[esi];
        push(0xfef2eu,0xfef33u);
        return 0x1cd6a0u;
    }

    std::uint32_t check_speed() {
        auto &xmm = state.xmm;
        xmm[0] = scalar(0xfef33u,gp[esp]+0x18u);
        at(0xfef39u); xmm[1] = xmm[0];
        at(0xfef3cu); xmm[1] = ordered_mul_ss(xmm[1],xmm[0]);
        xmm[0] = scalar(0xfef40u,gp[esp]+0x14u);
        at(0xfef46u); xmm[2] = xmm[0];
        at(0xfef49u); xmm[2] = ordered_mul_ss(xmm[2],xmm[0]);
        xmm[0] = scalar(0xfef4du,gp[esp]+0x10u);
        at(0xfef53u); xmm[1] = ordered_add_ss(xmm[1],xmm[2]);
        at(0xfef57u); xmm[2] = xmm[0];
        at(0xfef5au); xmm[2] = ordered_mul_ss(xmm[2],xmm[0]);
        at(0xfef5eu); xmm[1] = ordered_add_ss(xmm[1],xmm[2]);
        flags.scalar_compare(xmm[1],scalar(0xfef62u,0x46a0ecu),false);
        at(0xfef69u);
        return flags.cf || flags.zf ? 0xfef81u : 0xfef6bu;
    }

    std::uint32_t prepare_body_wake() {
        push(0xfef6bu,gp[esi]);
        at(0xfef6cu); state.set(edx,flags.logic(0u,1),1);
        push(0xfef6eu,0xfef73u);
        return 0xbbbc0u;
    }

    std::uint32_t prepare_update_mark() {
        at(0xfef73u); gp[eax] = gp[esi];
        push(0xfef75u,0xfef7au);
        return 0xb9390u;
    }

    std::uint32_t prepare_object_publication() {
        at(0xfef7au); gp[eax] = gp[esi];
        push(0xfef7cu,0xfef81u);
        return 0xbda50u;
    }
};

inline std::uint32_t run(WorldState &state, std::uint32_t (Frame::*phase)()) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_RESPONSE_FRAME");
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
} // namespace halo2::native_projectile_response_frame

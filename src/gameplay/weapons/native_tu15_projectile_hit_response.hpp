#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_hit_response {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::ebp;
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

    void write(std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        at(pc);
        physics_step_detail::w(state.memory,state.observe,pc,address,4,value);
        provider_returned = true;
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state,pc,value);
        provider_returned = true;
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(pc,address))));
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    // The generator keeps the original children. Each packet commits the
    // real return-address write before the child can observe its input frame.
    std::uint32_t prepare_initial_capture() {
        gp[ecx] = read(0xfe8eeu,gp[esp]+0x10cu);
        push(0xfe8f5u,gp[ecx]);
        push(0xfe8f6u,gp[ebx]);
        push(0xfe8f7u,0xfe8fcu);
        return 0x1d2ca0u;
    }

    std::uint32_t prepare_impact_effect() {
        gp[eax] = read(0xfe8fcu,gp[esp]+0x44u);
        at(0xfe900u); gp[eax] = flags.increment(gp[eax],4,false);
        at(0xfe901u); gp[edx] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(gp[eax])));
        push(0xfe904u,gp[edx]);
        write(0xfe905u,gp[esp]+0x48u,gp[eax]);
        gp[eax] = read(0xfe909u,gp[esp]+0x134u);
        push(0xfe910u,gp[eax]);
        at(0xfe911u); gp[ecx] = gp[esp]+0x5cu;
        push(0xfe915u,gp[ecx]);
        at(0xfe916u); gp[edx] = gp[esp]+0xd8u;
        push(0xfe91du,gp[edx]);
        push(0xfe91eu,gp[ebx]);
        at(0xfe91fu); gp[eax] = gp[esp]+0x24u;
        write(0xfe923u,gp[ebp]+0x140u,0xffffffffu);
        push(0xfe92du,0xfe932u);
        return 0xffa60u;
    }

    std::uint32_t prepare_final_capture() {
        gp[eax] = read(0xfe932u,gp[esp]+0x3cu);
        at(0xfe936u); gp[ecx] = flags.logic(0u,4);
        state.set(ecx,read(0xfe938u,gp[eax]+0xc2u,2),2);
        push(0xfe93fu,1u);
        at(0xfe941u); gp[edx] = gp[esp]+0xd8u;
        push(0xfe948u,gp[ecx]);
        push(0xfe949u,2u);
        push(0xfe94bu,gp[edx]);
        push(0xfe94cu,gp[ebx]);
        push(0xfe94du,0xfe952u);
        return 0x1d2940u;
    }

    std::uint32_t load_impact_result() {
        state.xmm[1] = scalar(0xfe952u,gp[esp]+0x58u);
        state.xmm[2] = scalar(0xfe958u,gp[esp]+0x54u);
        state.xmm[0] = scalar(0xfe95eu,gp[esp]+0x5cu);
        at(0xfe964u); state.xmm[3] = _mm_setzero_ps();
        at(0xfe967u);
        return 0xfe997u;
    }
};

inline std::uint32_t run(WorldState &state, std::uint32_t (Frame::*phase)()) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_HIT_RESPONSE");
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
} // namespace halo2::native_projectile_hit_response

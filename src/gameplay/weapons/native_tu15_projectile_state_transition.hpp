#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"

namespace halo2::native_projectile_state_transition {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esp;

constexpr std::uint32_t entry = 0xff055u;
constexpr std::uint32_t finish = 0xff0edu;
constexpr std::uint32_t request = 0xff0c6u;
constexpr std::uint32_t refresh = 0xfefeau;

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

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(pc,address))));
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    std::uint32_t run() {
        auto &xmm = state.xmm;
        xmm[0] = scalar(entry,gp[ebp]+0x164u);
        at(0xff05du); flags.scalar_compare(xmm[0],xmm[3],true);
        at(0xff060u); state.set(eax,flags.bits()|2u,1,8);
        at(0xff061u); flags.logic(state.reg(eax,1,8)&0x44u,1);
        at(0xff064u);
        if (flags.pf) {
            xmm[0] = scalar(0xff066u,0x46a0d0u);
            flags.scalar_compare(xmm[0],scalar(0xff06eu,gp[ebp]+0x160u),false);
            at(0xff075u);
            if (!flags.cf && !flags.zf)
                return finish;
        }

        gp[eax] = read(0xff077u,0x4f3218u);
        flags.minus(read(0xff07cu,gp[eax]+0x0cu,1),4u,1);
        at(0xff080u);
        if (!flags.zf)
            return request;
        gp[ecx] = read(0xff082u,0x4ecbd0u);
        gp[edx] = read(0xff088u,gp[ecx]+0x44u);
        gp[eax] = read(0xff08bu,gp[esp]+0x7cu);
        gp[eax] = read(0xff08fu,gp[edx]+gp[eax]+8u);
        flags.minus(read(0xff093u,gp[eax]+0xd4u),0xffffffffu,4);
        at(0xff09au); state.set(ecx,!flags.zf,1);
        at(0xff09du); flags.logic(state.reg(ecx,1),1);
        at(0xff09fu);
        if (flags.zf)
            return request;

        gp[esi] = read(0xff0a1u,gp[esp]+0x12cu);
        at(0xff0a8u); gp[ecx] = 2u;
        flags.minus(read(0xff0adu,gp[eax]+0x130u,2),state.reg(ecx,2),2);
        at(0xff0b4u);
        if (flags.sf == flags.of)
            return refresh;
        at(0xff0bau);
        physics_step_detail::w(state.memory,state.observe,0xff0bau,gp[eax]+0x130u,2,state.reg(ecx,2));
        provider_returned = true;
        at(0xff0c1u);
        return refresh;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_STATE_TRANSITION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run();
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_state_transition

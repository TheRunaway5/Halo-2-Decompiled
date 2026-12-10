#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"

namespace halo2::native_projectile_deflection_tail {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esp;
using native_world_leaves_detail::ordered_add_ss;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;

constexpr std::uint32_t entry = 0xfebbbu;
constexpr std::uint32_t continuation = 0xfeef3u;

struct Resume { std::uint32_t pc; };

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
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

    __m128 load(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        const auto bits = physics_step_detail::r(state.memory,address,4);
        provider_returned = true;
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
    }

    void store(std::uint32_t pc, std::uint32_t offset, __m128 value) {
        at(pc);
        const auto bits = std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value)));
        physics_step_detail::w(state.memory,state.observe,pc,gp[esp]+offset,4,bits);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    std::uint32_t run() {
        auto &xmm = state.xmm;
        xmm[6] = load(entry,gp[esp]+0x30u);
        xmm[5] = load(0xfebc1u,gp[esp]+0x24u);
        xmm[2] = load(0xfebc7u,gp[esp]+0x38u);
        xmm[3] = load(0xfebcdu,gp[esp]+0x2cu);
        xmm[7] = load(0xfebd3u,gp[esp]+0x28u);
        xmm[4] = load(0xfebd9u,gp[ebp]+0x184u);
        at(0xfebe1u); xmm[0] = xmm[6];
        at(0xfebe4u); xmm[0] = ordered_mul_ss(xmm[0],xmm[5]);
        at(0xfebe8u); xmm[1] = xmm[2];
        at(0xfebebu); xmm[1] = ordered_mul_ss(xmm[1],xmm[3]);
        at(0xfebefu); xmm[0] = ordered_add_ss(xmm[0],xmm[1]);
        xmm[1] = load(0xfebf3u,gp[esp]+0x34u);
        at(0xfebf9u); xmm[7] = ordered_mul_ss(xmm[7],xmm[1]);
        at(0xfebfdu); xmm[0] = ordered_add_ss(xmm[0],xmm[7]);
        xmm[7] = load(0xfec01u,0x46a0d0u);
        at(0xfec09u); xmm[7] = ordered_difference_ss(xmm[7],xmm[4]);
        at(0xfec0du); xmm[0] = ordered_mul_ss(xmm[0],xmm[7]);

        xmm[7] = load(0xfec11u,gp[esp]+0x28u);
        at(0xfec17u); xmm[7] = ordered_mul_ss(xmm[7],xmm[6]);
        at(0xfec1bu); xmm[3] = ordered_mul_ss(xmm[3],xmm[6]);
        at(0xfec1fu); xmm[4] = xmm[2];
        at(0xfec22u); xmm[4] = ordered_mul_ss(xmm[4],xmm[5]);
        at(0xfec26u); xmm[3] = ordered_difference_ss(xmm[3],xmm[4]);
        at(0xfec2au); xmm[4] = xmm[1];
        at(0xfec2du); xmm[4] = ordered_mul_ss(xmm[4],xmm[5]);
        at(0xfec31u); xmm[4] = ordered_difference_ss(xmm[4],xmm[7]);
        at(0xfec35u); xmm[7] = xmm[0];
        at(0xfec38u); xmm[7] = ordered_mul_ss(xmm[7],xmm[6]);
        xmm[6] = load(0xfec3cu,gp[ebp]+0x184u);
        at(0xfec44u); xmm[5] = ordered_mul_ss(xmm[5],xmm[6]);
        at(0xfec48u); xmm[7] = ordered_add_ss(xmm[7],xmm[5]);
        xmm[5] = load(0xfec4cu,gp[esp]+0x2cu);
        at(0xfec52u); xmm[6] = xmm[2];
        xmm[6] = ordered_mul_ss(xmm[6],load(0xfec55u,gp[esp]+0x28u));
        at(0xfec5bu); xmm[5] = ordered_mul_ss(xmm[5],xmm[1]);
        at(0xfec5fu); xmm[6] = ordered_difference_ss(xmm[6],xmm[5]);
        xmm[5] = load(0xfec63u,gp[ebp]+0x180u);
        at(0xfec6bu); xmm[6] = ordered_mul_ss(xmm[6],xmm[5]);
        at(0xfec6fu); xmm[7] = ordered_difference_ss(xmm[7],xmm[6]);

        xmm[6] = load(0xfec73u,gp[ebp]+0x184u);
        at(0xfec7bu); xmm[1] = ordered_mul_ss(xmm[1],xmm[0]);
        at(0xfec7fu); xmm[2] = ordered_mul_ss(xmm[2],xmm[0]);
        xmm[0] = load(0xfec83u,gp[esp]+0x2cu);
        store(0xfec89u,0x24u,xmm[7]);
        xmm[7] = load(0xfec8fu,gp[esp]+0x28u);
        at(0xfec95u); xmm[7] = ordered_mul_ss(xmm[7],xmm[6]);
        at(0xfec99u); xmm[0] = ordered_mul_ss(xmm[0],xmm[6]);
        at(0xfec9du); xmm[1] = ordered_add_ss(xmm[1],xmm[7]);
        at(0xfeca1u); xmm[3] = ordered_mul_ss(xmm[3],xmm[5]);
        at(0xfeca5u); xmm[2] = ordered_add_ss(xmm[2],xmm[0]);
        at(0xfeca9u); xmm[4] = ordered_mul_ss(xmm[4],xmm[5]);
        at(0xfecadu); xmm[1] = ordered_difference_ss(xmm[1],xmm[3]);
        at(0xfecb1u); xmm[2] = ordered_difference_ss(xmm[2],xmm[4]);
        store(0xfecb5u,0x28u,xmm[1]);
        store(0xfecbbu,0x2cu,xmm[2]);
        at(0xfecc1u);
        return continuation;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_DEFLECTION_TAIL");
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
} // namespace halo2::native_projectile_deflection_tail

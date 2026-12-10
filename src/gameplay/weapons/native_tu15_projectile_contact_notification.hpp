#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_contact_notification {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;
using native_tu15_leaves::ordered_difference_ss;

constexpr std::uint32_t entry = 0xfef81u;
constexpr std::uint32_t clear_zero = 0xfefc0u;
constexpr std::uint32_t compare_time = 0xfefc3u;
constexpr std::uint32_t repeat_collision = 0xfe024u;
constexpr std::uint32_t check_projectile_state = 0xfefd2u;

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

    template<class Invoke>
    std::uint32_t notify(Invoke &invoke) {
        auto &xmm = state.xmm;
        xmm[1] = scalar(entry,gp[esp]+0x20u);
        flags.scalar_compare(xmm[1],scalar(0xfef87u,0x46a0e8u),false);
        at(0xfef8eu);
        if (flags.cf || flags.zf)
            return clear_zero;
        flags.minus(read(0xfef90u,gp[esp]+0x44u,2),0u,2);
        at(0xfef96u);
        if (flags.zf)
            return clear_zero;
        at(0xfef98u); gp[eax] = gp[esi];
        push(0xfef9au,0xfef9fu);
        invoke(0x102410u);
        provider_returned = true;

        at(0xfef9fu); flags.minus(gp[eax],0xffffffffu,4);
        at(0xfefa2u);
        if (flags.zf)
            return clear_zero;
        xmm[0] = scalar(0xfefa4u,gp[esp]+0xa8u);
        push(0xfefadu,gp[ecx]);
        at(0xfefaeu); xmm[0] = ordered_difference_ss(xmm[0],xmm[1]);
        at(0xfefb2u);
        physics_step_detail::w(state.memory,state.observe,0xfefb2u,gp[esp],4,
            std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(xmm[0]))));
        provider_returned = true;
        push(0xfefb7u,0u);
        at(0xfefb9u); gp[esi] = gp[eax];
        push(0xfefbbu,clear_zero);
        invoke(0x17ea60u);
        return clear_zero;
    }

    std::uint32_t finish(std::uint32_t first) {
        if (first == clear_zero) {
            at(clear_zero); state.xmm[3] = _mm_setzero_ps();
        }
        state.xmm[0] = scalar(compare_time,gp[esp]+0x20u);
        at(0xfefc9u); flags.scalar_compare(state.xmm[0],state.xmm[3],false);
        at(0xfefccu);
        return !flags.cf && !flags.zf ? repeat_collision : check_projectile_state;
    }
};

template<class Phase>
std::uint32_t run(WorldState &state, Phase phase) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_CONTACT_NOTIFICATION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return phase(frame);
    } catch (Resume next) {
        return next.pc;
    }
}

template<class Invoke>
std::uint32_t notify(WorldState &state, Invoke invoke) {
    return run(state,[&](auto &frame) { return frame.notify(invoke); });
}

inline std::uint32_t finish(WorldState &state, std::uint32_t first) {
    return run(state,[first](auto &frame) { return frame.finish(first); });
}
} // namespace halo2::native_projectile_contact_notification

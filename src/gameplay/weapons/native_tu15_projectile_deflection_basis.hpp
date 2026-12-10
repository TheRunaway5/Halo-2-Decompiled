#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_deflection_basis {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;
using physics_step_detail::f;
using physics_step_detail::r;
using physics_step_detail::w;

constexpr std::uint32_t entry = 0xfeb85u;
constexpr std::uint32_t copy_entry = 0xfeba6u;
constexpr std::uint32_t exit = 0xfebbbu;
constexpr std::uint32_t perpendicular_call = 0xfeb9au;
constexpr std::uint32_t normalize_call = 0xfeb9fu;
constexpr std::uint32_t normalize_return = 0xfeba4u;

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

    void load(std::uint32_t pc, std::uint32_t next, unsigned dest, unsigned offset) {
        at(pc);
        state.gp[dest] = r(state.memory,state.gp[ebp]+offset);
        after_provider(next);
    }

    void publish(std::uint32_t pc, unsigned offset, unsigned source) {
        at(pc);
        w(state.memory,state.observe,pc,state.gp[esp]+offset,4,state.gp[source]);
    }

    template<class Invoke>
    void call(std::uint32_t pc, std::uint32_t continuation, Invoke &invoke) {
        at(pc);
        native_two_bone_solve::push_word(state,pc,continuation);
        invoke();
        after_provider(continuation);
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return (_mm_getcsr() & 0x1f80u) == 0x1f80u &&
            native_projectile_collision_vector::Frame::quiet(state,cursor,position);
    }

    template<class Perpendicular, class Normalize>
    std::uint32_t prepare(Perpendicular &perpendicular, Normalize &normalize) {
        at(entry);
        const auto zero = _mm_set_ss(f(r(state.memory,0x46a0e8u)));
        state.flags.scalar_compare(state.xmm[0],zero,true);
        after_provider(0xfeb8cu);
        at(0xfeb8cu); state.set(eax,state.flags.bits()|2u,1,8);
        at(0xfeb8du); state.flags.logic(state.reg(eax,1,8)&0x44u,1);
        at(0xfeb90u);
        if (state.flags.pf)
            return exit;

        at(0xfeb92u); state.gp[eax] = state.gp[esp]+0x24u;
        at(0xfeb96u); state.gp[ecx] = state.gp[esp]+0x30u;
        call(perpendicular_call,normalize_call,perpendicular);
        call(normalize_call,normalize_return,normalize);
        at(normalize_return);
        return exit;
    }

    std::uint32_t copy() {
        load(copy_entry,0xfeba9u,edx,0x70u);
        load(0xfeba9u,0xfebacu,eax,0x74u);
        load(0xfebacu,0xfebafu,ecx,0x78u);
        publish(0xfebafu,0x30u,edx);
        after_provider(0xfebb3u);
        publish(0xfebb3u,0x34u,eax);
        after_provider(0xfebb7u);
        publish(0xfebb7u,0x38u,ecx);
        return exit;
    }
};

template<class Perpendicular, class Normalize>
std::uint32_t run(WorldState &state, std::uint32_t pc, Perpendicular perpendicular, Normalize normalize) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_DEFLECTION_BASIS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return pc == copy_entry ? frame.copy() : frame.prepare(perpendicular,normalize);
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_deflection_basis

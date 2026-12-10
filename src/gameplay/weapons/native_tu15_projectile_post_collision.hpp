#pragma once

#include "halo2/source_physics_store_observers_tu15.hpp"

#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_projectile_post_collision {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esp;

constexpr std::uint32_t check_state = 0xfefd2u;
constexpr std::uint32_t first_epilogue = 0xff048u;
constexpr std::uint32_t second_epilogue = 0xff0edu;
constexpr std::uint32_t returned = 1u;

struct Resume {
    std::uint32_t pc;
};

template<class State>
class Frame {
    State &state;
    const typename State::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;

    void at(std::uint32_t pc) const {
        if (position)
            *position = pc;
    }

    void recheck(std::uint32_t pc) const {
        if (!quiet())
            throw Resume{pc};
    }

    void restore(std::uint32_t pc, unsigned reg) {
        at(pc);
        gp[reg] = state.pop();
        recheck(pc + 1u);
    }

public:
    explicit Frame(State &state) : state(state) {}

    bool quiet() const {
        if (!state.services.instruction)
            return !cursor;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            State::has_literal_service_sites(*cursor) &&
            (cursor->observation_only_stores || source_physics_store_observer_is_read_only_tu15(state.observe)) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    bool admitted(std::uint32_t first, std::uint32_t last) const {
        if (!quiet())
            return false;
        if (cursor)
            for (const auto site : cursor->service_sites)
                if (site >= first && site <= last)
                    return false;
        return true;
    }

    std::uint32_t classify() {
        at(check_state);
        const auto phase = physics_step_detail::r(state.memory, gp[ebp] + 0x130u, 2);
        gp[eax] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(phase)));
        recheck(0xfefd9u);
        gp[eax] = flags.increment(gp[eax], 4, true);
        if (flags.zf)
            return 0xff055u;
        gp[eax] = flags.increment(gp[eax], 4, true);
        if (!flags.zf)
            return second_epilogue;
        at(0xfefe3u);
        gp[esi] = physics_step_detail::r(state.memory, gp[esp] + 0x12cu, 4);
        return 0xfefeau;
    }

    std::uint32_t epilogue(std::uint32_t first) {
        if (first == first_epilogue) {
            if (!state.template try_pop_registers<edi, esi, ebp, ebx>(first + 3u)) {
                restore(first, edi);
                restore(first + 1u, esi);
                restore(first + 2u, ebp);
                restore(first + 3u, ebx);
            }
        } else {
            restore(first, edi);
            if (!state.template try_pop_registers<esi, ebp, ebx>(first + 3u)) {
                restore(first + 1u, esi);
                restore(first + 2u, ebp);
                restore(first + 3u, ebx);
            }
        }
        gp[esp] = flags.plus(gp[esp], 0x118u, 4);
        at(first + 0xau);
        (void)state.pop();
        gp[esp] += 8u;
        return returned;
    }
};

template<class State, class Phase>
std::uint32_t run(State &state, std::uint32_t first, std::uint32_t last, Phase phase) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_POST_COLLISION");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame<State> frame(state);
    if (!frame.admitted(first, last))
        return 0;
    try {
        return phase(frame);
    } catch (Resume next) {
        return next.pc;
    }
}

inline std::uint32_t classify(WorldState &state) {
    return run(state, check_state, 0xfefe3u, [](auto &frame) { return frame.classify(); });
}

inline std::uint32_t epilogue(WorldState &state, std::uint32_t first) {
    return run(state, first, first + 0xau, [first](auto &frame) { return frame.epilogue(first); });
}
} // namespace halo2::native_projectile_post_collision

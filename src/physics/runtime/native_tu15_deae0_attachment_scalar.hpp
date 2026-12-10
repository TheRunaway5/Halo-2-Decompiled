#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_deae0_attachment_scalar {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t continuation = 0xdf151u;
struct Resume { std::uint32_t site; };

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t site) {
        if (provider_returned && !quiet())
            throw Resume{site};
        provider_returned = false;
        if (position)
            *position = site;
    }

    std::uint32_t read(std::uint32_t site, std::uint32_t address) {
        at(site);
        const auto value = physics_step_detail::r(state.memory, address);
        provider_returned = true;
        return value;
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state, site, value);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    template<class Origin, class Flag>
    std::uint32_t run(Origin &origin, Flag &flag) {
        push(0xdf12fu, 0xdf134u);
        origin();
        gp[esi] = read(0xdf134u, gp[esp] + 0x110u);
        at(0xdf13bu);
        gp[eax] = gp[esi];
        push(0xdf13du, 0xdf142u);
        flag();

        at(0xdf142u);
        state.flags.logic(state.reg(eax, 1), 1);
        at(0xdf144u);
        state.xmm[1] = _mm_setzero_ps();
        at(0xdf147u);
        if (state.flags.zf) {
            const auto bits = read(0xdf149u, gp[edi] + 0x2c4u);
            state.xmm[1] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
        }
        return continuation;
    }
};

template<class Origin, class Flag>
std::uint32_t run(WorldState &state, Origin origin, Flag flag) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_ATTACHMENT_SCALAR");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run(origin, flag);
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_attachment_scalar

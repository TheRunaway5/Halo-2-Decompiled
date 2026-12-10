#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_extended_effect_frame {
using physics_world_runtime_detail::WorldState;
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

    void write(std::uint32_t site, std::uint32_t offset, std::uint32_t value, unsigned width = 4) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, site, gp[4] + offset, width, value);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t run() {
        gp[1] = read(0xdef9au, gp[4] + 0x74u);
        gp[2] = read(0xdef9eu, gp[4] + 0x78u);
        gp[6] = read(0xdefa2u, 0x474d04u);
        gp[0] = read(0xdefa8u, gp[4] + 0x7cu);
        gp[7] = read(0xdefacu, gp[3] + 0x390u);
        at(0xdefb2u);
        state.flags.minus(gp[7], 0xffffffffu, 4);
        at(0xdefb5u);
        state.xmm[0] = _mm_setzero_ps();
        write(0xdefb8u, 0x8cu, gp[1]);
        at(0xdefbfu);
        gp[1] = gp[6];
        write(0xdefc1u, 0x90u, gp[2]);
        gp[2] = read(0xdefc8u, gp[1]);
        write(0xdefcau, 0x94u, gp[0]);
        gp[0] = read(0xdefd1u, gp[1] + 4u);
        gp[1] = read(0xdefd4u, gp[1] + 8u);
        write(0xdefd7u, 0x13u, 0, 1);
        write(0xdefdcu, 0x14u, 0);
        write(0xdefe2u, 0x3cu, gp[2]);
        write(0xdefe6u, 0x40u, gp[0]);
        write(0xdefeau, 0x44u, gp[1]);
        at(0xdefeeu);
        return state.flags.zf ? 0xdf4b1u : 0xdeff4u;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EXTENDED_EFFECT_FRAME");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run();
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_extended_effect_frame

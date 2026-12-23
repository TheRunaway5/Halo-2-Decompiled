#pragma once

#include "physics/runtime/native_tu15_census_admission.hpp"
#include "rendering/effects/native_tu15_lens_pass_plan.hpp"
#include "rendering/effects/native_tu15_lens_draw_packet_publication.hpp"

namespace halo2::native_lens_world_pass_handoff {

inline constexpr std::uint32_t entry = 0x13756u;
inline constexpr std::uint32_t call_site = 0x13768u;
inline constexpr std::uint32_t world_pass = 0x2bcb0u;
inline constexpr std::uint32_t resume = 0x1376du;
inline constexpr std::uint32_t return_site = 0x13772u;

using native_lens_draw_packet_publication::ecx;
using native_lens_draw_packet_publication::eax;
using native_lens_draw_packet_publication::edi;
using native_lens_draw_packet_publication::esi;
using native_world_leaves_detail::esp;

template<class State>
struct Handoff {
    State &state;
    bool report_instructions;

    template<std::uint32_t Pc>
    void before() const {
        if (report_instructions)
            native_lens_draw_packet_publication::instruction<Pc>(state);
    }

    template<std::uint32_t Pc, unsigned Register>
    void restore_register() {
        before<Pc>();
        state.gp[Register] = state.pop();
    }

    template<class WorldPass>
    void draw(WorldPass &draw_world_pass) {
        auto &registers = state.gp;
        before<entry>();
        registers[eax] = physics_step_detail::r(state.memory, registers[esp] + 0xcu);
        before<0x1375au>();
        registers[ecx] = physics_step_detail::r(state.memory, registers[esp] + 0x10u);

        // Publish six arguments in original stack order. Keep the loads of
        // the register inputs at their stores so observers see the live ABI.
        before<0x1375eu>();
        state.push(0x1375eu, 0u);
        before<0x13760u>();
        state.push(0x13760u, 0u);
        before<0x13762u>();
        state.push(0x13762u, registers[eax]);
        before<0x13763u>();
        state.push(0x13763u, registers[ecx]);
        before<0x13764u>();
        state.push(0x13764u, 1u);
        before<0x13766u>();
        state.push(0x13766u, 1u);

        before<call_site>();
        state.push(call_site, resume);
        if (native_lens_frame_draw::Plan::stop<call_site>(
                state, {1, 1, registers[ecx], registers[eax], 0, 0})) return;
        draw_world_pass(state, world_pass, call_site);

        restore_register<resume, edi>();
        restore_register<0x1376eu, esi>();
        before<0x1376fu>();
        registers[esp] = state.flags.plus(registers[esp], 0xcu, 4);
        before<return_site>();
        state.pop();
    }
};

template<class State, class WorldPass>
bool run(State &state, WorldPass draw_world_pass) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LENS_WORLD_PASS_HANDOFF");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return false;

    const bool report = !native_census_detail::uncursored(state, entry, return_site)
        || native_census_detail::count_native_reports();
    Handoff<State>{state, report}.draw(draw_world_pass);
    return true;
}

} // namespace halo2::native_lens_world_pass_handoff

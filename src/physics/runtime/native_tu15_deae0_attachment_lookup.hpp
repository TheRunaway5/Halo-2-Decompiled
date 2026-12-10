#pragma once

#include "physics/runtime/native_tu15_mopp_aabb_traversal.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_attachment_lookup {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t bypass = 0xdf49fu;
constexpr std::uint32_t continuation = 0xdf12fu;
struct Resume { std::uint32_t site; };

class AttachmentLookup {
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

    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        const auto value = physics_step_detail::r(state.memory, address, width);
        provider_returned = true;
        return value;
    }

public:
    explicit AttachmentLookup(WorldState &s) : state(s) {}

    bool quiet() const {
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t run() {
        auto &flags = state.flags;
        gp[eax] = read(0xdf0ccu, 0x4ecbd0u);
        gp[esi] = read(0xdf0d1u, gp[eax] + 0x44u);
        gp[eax] = read(0xdf0d4u, gp[ebx] + 0x390u);
        at(0xdf0dau);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0xdf0dfu);
        gp[ecx] = gp[eax] * 3u;
        at(0xdf0e2u);
        gp[edi] = gp[esi] + gp[ecx] * 4u;
        state.set(ecx, read(0xdf0e5u, gp[edi] + 3u, 1), 1);
        at(0xdf0e8u);
        gp[edx] = 1u;
        at(0xdf0edu);
        gp[edx] = flags.shift(gp[edx], state.reg(ecx, 1), 4);
        at(0xdf0efu);
        flags.logic(state.reg(edx, 1) & 1u, 1);
        at(0xdf0f2u);
        if (flags.zf)
            return bypass;
        gp[eax] = read(0xdf0f8u, gp[edi] + 8u);
        flags.minus(read(0xdf0fbu, gp[eax] + 0x3dcu, 1), 2u, 1);
        at(0xdf102u);
        if (!flags.zf)
            return bypass;

        gp[ecx] = read(0xdf108u, gp[esp] + 0x60u);
        gp[edi] = read(0xdf10cu, gp[esi] + gp[ecx] + 8u);
        gp[edx] = read(0xdf110u, gp[edi]);
        gp[eax] = read(0xdf112u, 0x4f0414u);
        at(0xdf117u);
        gp[edx] = flags.logic(gp[edx] & 0xffffu, 4);
        at(0xdf11du);
        gp[edx] = native_mopp_aabb_abi_detail::shifted_immediate<4>(state, gp[edx]);
        gp[ebp] = read(0xdf120u, gp[edx] + gp[eax] + 8u);
        gp[eax] = read(0xdf124u, gp[esp] + 0x110u);
        at(0xdf12bu);
        gp[esi] = gp[esp] + 0x18u;
        return continuation;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_ATTACHMENT_LOOKUP");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    AttachmentLookup lookup(state);
    if (!lookup.quiet())
        return 0;
    try {
        return lookup.run();
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_attachment_lookup

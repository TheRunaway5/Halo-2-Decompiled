#pragma once

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_deae0_attachment_delta {
using physics_world_runtime_detail::WorldState;

inline bool run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_ATTACHMENT_DELTA");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return false;

    auto &x = state.xmm[0];
    const auto &stack = state.gp[4];
    const auto native_site = [&state](std::uint32_t pc) { state.instruction_literal(pc); };
    const auto load = [&](std::uint32_t offset) {
        const auto bits = physics_step_detail::r(state.memory, stack + offset, 4u);
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
    };
    const auto subtract = [&](std::uint32_t load_pc, std::uint32_t subtract_pc,
                              std::uint32_t result_offset, std::uint32_t origin_offset) {
        native_site(load_pc);
        x = load(result_offset);
        native_site(subtract_pc);
        const auto origin = load(origin_offset);
        x = native_tu15_leaves::ordered_difference_ss(x, origin);
    };
    const auto store = [&](std::uint32_t pc, std::uint32_t offset) {
        native_site(pc);
        const auto bits = std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(x)));
        physics_step_detail::w(state.memory, state.observe, pc, stack + offset, 4u, bits);
    };

    // The child returned three components at ESP+48. Spilling each delta
    // separately preserves the original partial result at a provider fault.
    subtract(0xdf1e6u, 0xdf1ecu, 0x48u, 0x18u);
    store(0xdf1f2u, 0x64u);
    subtract(0xdf1f8u, 0xdf1feu, 0x4cu, 0x1cu);
    store(0xdf204u, 0x68u);
    subtract(0xdf20au, 0xdf210u, 0x50u, 0x20u);
    native_site(0xdf216u);
    state.gp[0] = stack + 0x64u;
    store(0xdf21au, 0x6cu);
    return true;
}
} // namespace halo2::native_deae0_attachment_delta

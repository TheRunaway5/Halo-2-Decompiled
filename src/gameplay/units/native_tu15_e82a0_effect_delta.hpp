#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

#include <cstdlib>

namespace halo2::native_e82a0_effect_delta {
using namespace native_tu15_weapon_reload;

inline bool run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_E82A0_EFFECT_DELTA");
        return value && *value && *value != '0';
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;

    struct Component { std::uint32_t load, subtract, store; };
    constexpr std::array<Component, 3> sites{{
        {0xe83b0u, 0xe83b6u, 0xe83bcu},
        {0xe83c2u, 0xe83c8u, 0xe83ceu},
        {0xe83d4u, 0xe83dau, 0xe83e4u},
    }};
    Frame frame{state};
    const auto stack = frame.gp[esp];
    auto &x = state.xmm[0];
    for (unsigned i = 0; i < sites.size(); ++i) {
        const auto [load, subtract, store] = sites[i];
        const auto offset = i * 4u;
        x = _mm_set_ss(f(frame.read(load, stack + 0x10u + offset)));
        x = native_tu15_leaves::ordered_difference_ss(x, _mm_set_ss(f(frame.read(subtract, stack + 0x28u + offset))));
        if (i == 2u) {
            frame.at(0xe83e0u);
            frame.gp[eax] = stack + 0x1cu;
        }
        frame.store(store, stack + 0x1cu + offset, 4, u(_mm_cvtss_f32(x)));
    }
    return true;
}
} // namespace halo2::native_e82a0_effect_delta

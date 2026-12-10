#pragma once

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2::native_campaign_clone_detail {

inline void unpark_child(native_campaign_ai_behavior_score_detail::Frame &frame, std::uint32_t continuation) {
    using physics_step_detail::w;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    constexpr std::uint32_t object_pool = 0x4ecbd0u;
    auto &g = frame.gp;
    g[ecx] = frame.read(0xb9330u, object_pool);
    g[ecx] = frame.read(0xb9336u, g[ecx] + 0x44u);
    g[eax] = g[edx];
    g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4u);
    g[eax] = g[ecx] + g[eax] * 12u;
    frame.set(ecx, frame.read(0xb9346u, g[eax] + 2u, 1u), 1u);
    if (frame.flags.logic(frame.reg(ecx, 1u) & 1u, 1u)) {
        frame.set(ecx, frame.flags.logic(frame.reg(ecx, 1u) & 0xfau, 1u), 1u);
        frame.push_word(0xb9351u, g[esi]);
        g[esi] = frame.read(0xb9352u, g[eax] + 8u);
        frame.push_word(0xb9355u, g[edi]);
        frame.at(0xb9356u);
        w(frame.memory, frame.observe, 0xb9356u, g[eax] + 2u, 1u, frame.reg(ecx, 1u));
        frame.set(ecx, frame.read(0xb9359u, g[eax] + 3u, 1u), 1u);
        g[edi] = frame.flags.shift(1u, frame.reg(ecx, 1u), 4u);
        if (frame.flags.logic(g[edi] & 0x1883u, 4u)) {
            frame.push_word(0xb936bu, g[edx]);
            frame.call(0xb936cu, 0x1cc440u, 0xb9371u, 4u);
        }
        g[edx] = frame.read(0xb9371u, g[esi] + 4u);
        g[edx] = frame.flags.right(g[edx], 14u, 4u, false);
        const auto counted = frame.flags.logic(frame.reg(edx, 1u) & 1u, 1u);
        g[edi] = frame.pop_word(0xb937au);
        g[esi] = frame.pop_word(0xb937bu);
        if (counted) {
            g[eax] = frame.read(0xb937eu, 0x4eabc4u);
            const auto old = frame.read(0xb9383u, g[eax] + 4u, 2u);
            const auto value = frame.flags.increment(old, 2u, true);
            w(frame.memory, frame.observe, 0xb9383u, g[eax] + 4u, 2u, value);
        }
    }
    frame.finish(0xb9387u, continuation);
}

} // namespace halo2::native_campaign_clone_detail

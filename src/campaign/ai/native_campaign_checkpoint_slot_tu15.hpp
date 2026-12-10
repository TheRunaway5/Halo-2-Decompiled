#pragma once

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2::native_campaign_checkpoint_slot_detail {

constexpr std::uint32_t deferred_writer_return = 0x12e64fu;
constexpr std::uint32_t restore_writer_return = 0x126c8cu;

constexpr bool is_writer_return(std::uint32_t continuation) {
    return continuation == deferred_writer_return || continuation == restore_writer_return;
}

inline std::uint32_t rotate_slot(native_campaign_ai_behavior_score_detail::Frame &s) {
    using native_campaign_ai_behavior_score_detail::Word;
    using native_campaign_ai_behavior_score_detail::w;
    constexpr Word slot = 0x4f0434u;
    auto &eax = s.gp[0];
    auto &ecx = s.gp[1];

    eax = s.read(0x12694au, 0x51df54u);
    s.set(2, s.read(0x12694fu, 0x4f0432u, 1u), 1u);
    s.at(0x126955u);
    w(s.memory, s.observe, 0x126955u, 0x4f294cu, 2u, 0u);
    ecx = s.read(0x12695eu, eax + 8u);
    eax = Word(std::bit_cast<std::int16_t>(std::uint16_t(s.read(0x126961u, slot, 2u))));
    s.at(0x126968u);
    eax = s.flags.increment(eax, 4u, false);
    s.at(0x126969u);
    eax = s.flags.logic(eax & 0x80000001u, 4u);
    s.store(0x12696eu, 0x4f2948u, ecx);
    s.at(0x126974u);
    w(s.memory, s.observe, 0x126974u, 0x4f0433u, 1u, s.gp[2]);
    s.at(0x12697au);
    if (s.flags.sf) {
        s.at(0x12697cu);
        eax = s.flags.increment(eax, 4u, true);
        s.at(0x12697du);
        eax = s.flags.logic(eax | 0xfffffffeu, 4u);
        s.at(0x126980u);
        eax = s.flags.increment(eax, 4u, false);
    }
    s.at(0x126981u);
    w(s.memory, s.observe, 0x126981u, slot, 2u, eax);
    eax = s.read(0x126987u, slot);
    return eax;
}

} // namespace halo2::native_campaign_checkpoint_slot_detail

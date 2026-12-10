#pragma once

#include "campaign/native_campaign_map_participant_identities_tu15.hpp"

namespace halo2::native_campaign_map_local_control_profile_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace identity = native_campaign_map_participant_identities_tu15;

inline constexpr Word controllers = 0x55d770u;
inline constexpr Word controller_stride = 0xc74u;
inline constexpr Word controller_count = 4u;
inline constexpr Word view_settings = 0x52be64u;
inline constexpr Word view_stride = 0x1b0u;
inline constexpr Word profile_words = 0x78u;

inline void store(Frame &s, Word pc, Word address, Word value, unsigned width) {
    s.at(pc);
    w(s.memory, s.observe, pc, address, width, value);
}

inline void clear_profile(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x1ef705u);
    eax = s.flags.logic(0u, 4u);
    ecx = profile_words;
    edi = esp + 0x18u;
    const Word stride = s.other_flags & 0x400u ? 0xfffffffcu : 4u;
    s.at(0x1ef710u);
    while (ecx) {
        const auto advance = [&] {
            edi += stride;
            --ecx;
        };
        if (s.observe) {
            const SourcePhysicsContactRecordObserver after = [&](const auto &event) {
                advance();
                s.observe(event);
            };
            w(s.memory, after, 0x1ef710u, edi, 4u, eax);
        } else {
            w(s.memory, {}, 0x1ef710u, edi, 4u, eax);
            advance();
        }
        s.at(0x1ef710u);
    }
    s.at(0x1ef712u);
    eax = s.flags.logic(identity::none, 4u);
}

inline void select_profile(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x1ef6ddu);
    eax = flags.product(eax, controller_stride);
    s.at(0x1ef6e3u);
    eax = flags.plus(eax, controllers, 4u);
    if (flags.zf) {
        clear_profile(s);
        return;
    }
    flags.logic(s.read(0x1ef6eau, eax, 1u) & 0x10u, 1u);
    if (flags.zf) {
        clear_profile(s);
        return;
    }
    s.at(0x1ef6efu);
    esi = eax + 0x18u;
    eax = s.read(0x1ef6f2u, eax + 0x1f8u);
    ecx = profile_words;
    edi = esp + 0x18u;
    identity::copy_keys(s, 0x1ef701u);
}

struct OptionStores {
    Word first_mask;
    Word second_mask;
    Word clear_next;
    Word publish;
};

inline void publish_option_words(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    constexpr std::array<OptionStores, 4> sites{{
        {0x1ef74bu, 0x1ef757u, 0x1ef75au, 0x1ef781u},
        {0x1ef785u, 0x1ef78eu, 0x1ef791u, 0x1ef7b7u},
        {0x1ef7bau, 0x1ef7c3u, 0x1ef7c6u, 0x1ef7edu},
        {0x1ef7f1u, 0x1ef7fau, 0u, 0x1ef820u},
    }};
    s.at(0x1ef73fu);
    esi = 2u;
    s.at(0x1ef744u);
    edx = flags.plus(edx, 4u, 4u);
    do {
        store(s, 0x1ef747u, edx - 2u, ebp, 2u);
        for (unsigned lane = 0; lane < sites.size(); ++lane) {
            const auto addresses = sites[lane];
            edi = s.read(addresses.first_mask, ebx);
            const auto option = esi - 2u + lane;
            const Word mask = Word(1u) << option;
            ecx = s.read(addresses.second_mask, ebx + 4u);
            const auto both = (edi & mask) && (ecx & mask);
            if (addresses.clear_next)
                store(s, addresses.clear_next, edx + 2u + 4u * lane, ebp, 2u);
            eax = flags.logic(both ? 5u : 0u, 4u);
            if (lane == 3u) {
                ecx = unsigned(bool(edi & mask)) | (unsigned(bool(ecx & mask)) << 1u);
                s.at(0x1ef81du);
                esi = flags.plus(esi, 4u, 4u);
            } else {
                ecx = option + 1u;
            }
            store(s, addresses.publish, edx - 4u + 4u * lane, eax, 2u);
        }
        s.at(0x1ef824u);
        eax = esi - 2u;
        s.at(0x1ef827u);
        edx = flags.plus(edx, 0x10u, 4u);
        s.at(0x1ef82au);
        flags.minus(eax, 0x20u, 4u);
    } while (identity::smaller(s));
}

inline void publish_profile(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    select_profile(s);
    ecx = s.read(0x1ef715u, view_settings);
    s.at(0x1ef71bu);
    edx = flags.product(edx, view_stride);
    s.at(0x1ef721u);
    edx = flags.plus(edx, ecx, 4u);
    ebx = edx + 0x170u;
    ecx = 8u;
    esi = esp + 0x140u;
    edi = ebx;
    identity::copy_keys(s, 0x1ef737u);
    store(s, 0x1ef739u, edx + 0x190u, eax, 4u);
    publish_option_words(s);
    edi = s.read(0x1ef833u, identity::players);
    edx = s.read(0x1ef839u, esp + 0x14u);
}
} // namespace halo2::native_campaign_map_local_control_profile_tu15

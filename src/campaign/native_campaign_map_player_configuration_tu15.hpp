#pragma once

#include "campaign/native_campaign_map_player_record_tu15.hpp"

namespace halo2::native_campaign_map_player_configuration_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace identity = native_campaign_map_participant_identities_tu15;
namespace record = native_campaign_map_player_record_tu15;

inline constexpr Word entry = 0x14e9e0u;
inline constexpr Word continuation = 0x14edceu;
inline constexpr Word configuration_words = 0x24u;

inline Word signed_byte(Word value) {
    return std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(value)));
}

inline void copy_configuration(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    esi = ebx + 0x44u;
    record::store(s, 0x14ea0au, esp + 0xcu, esi);
    s.at(0x14ea0eu);
    ecx = configuration_words;
    s.at(0x14ea13u);
    edi = esp + 0xa0u;
    identity::copy_keys(s, 0x14ea1au);
    s.at(0x14ea1cu);
    esi = eax;
    edi = ebx + 0xd4u;
    ecx = configuration_words;
    identity::copy_keys(s, 0x14ea29u);
    s.at(0x14ea2bu);
    esi = eax;
    ecx = configuration_words;
    edi = esp + 0x10u;
    edx = esp + 0x10u;
    identity::copy_keys(s, 0x14ea3au);
    s.call(0x14ea3cu, 0x14e7b0u, 0x14ea41u);
}

inline void publish_configuration(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.set(2, signed_byte(s.read(0x14ea41u, esp + 0x8cu, 1u)), 2u);
    eax = s.read(0x14ea4au, ebp + 8u);
    s.push_word(0x14ea4du, edx);
    s.push_word(0x14ea4eu, eax);
    s.call(0x14ea4fu, 0x15ab10u, 0x14ea54u, 8u);
    eax = s.read(0x14ea54u, esp + 0xcu);
    s.at(0x14ea58u);
    edi = eax;
    ecx = configuration_words;
    esi = esp + 0x10u;
    s.push_word(0x14ea63u, 0x20u);
    identity::copy_keys(s, 0x14ea65u);
    s.push_word(0x14ea67u, eax);
    s.at(0x14ea68u);
    ecx = esp + 0xa8u;
    s.push_word(0x14ea6fu, ecx);
    s.call(0x14ea70u, 0x32bde4u, 0x14ea75u);
    s.set(0, s.read(0x14ea75u, ebx + 0xc0u, 1u), 1u);
    s.set(1, s.read(0x14ea7bu, esp + 0x128u, 1u), 1u);
    s.at(0x14ea82u);
    esp = flags.plus(esp, 0xcu, 4u);
    s.at(0x14ea85u);
    flags.minus(ecx, eax, 1u);
    s.at(0x14ea87u);
    if (!flags.zf) {
        s.at(0x14ea89u);
        s.set(2, signed_byte(eax), 2u);
        eax = s.read(0x14ea8du, ebp + 8u);
        s.push_word(0x14ea90u, edx);
        s.call(0x14ea91u, 0x15ad50u, 0x14ea96u, 4u);
    }
    s.set(0, s.read(0x14ea96u, ebx + 0xc1u, 1u), 1u);
    s.set(1, s.read(0x14ea9cu, esp + 0x11du, 1u), 1u);
    s.at(0x14eaa3u);
    flags.minus(ecx, eax, 1u);
    s.at(0x14eaa5u);
    if (!flags.zf) {
        s.at(0x14eaa7u);
        s.set(2, signed_byte(ecx), 2u);
        ecx = s.read(0x14eaabu, ebp + 8u);
        s.at(0x14eaaeu);
        s.set(0, signed_byte(eax), 2u);
        s.call(0x14eab2u, 0x15ae50u, 0x14eab7u);
    }
    ebx = s.read(0x14eab7u, ebx + 0x2cu);
    s.at(0x14eabau);
    flags.minus(ebx, identity::none, 4u);
    s.at(0x14eabdu);
    if (!flags.zf) {
        eax = s.read(0x14eabfu, ebp + 8u);
        s.call(0x14eac2u, 0x14eb10u, 0x14eac7u);
    }
}

inline void configure(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(entry, ebp);
    s.at(0x14e9e1u);
    ebp = esp;
    s.at(0x14e9e3u);
    esp = flags.logic(esp & ~7u, 4u);
    s.at(0x14e9e6u);
    esp = flags.minus(esp, 0x124u, 4u);
    ecx = s.read(0x14e9ecu, identity::player_pool);
    s.push_word(0x14e9f2u, ebx);
    ebx = s.read(0x14e9f3u, ebp + 8u);
    s.at(0x14e9f6u);
    ebx = flags.logic(ebx & 0xffffu, 4u);
    s.push_word(0x14e9fcu, esi);
    s.at(0x14e9fdu);
    ebx = flags.product(ebx, record::player_stride);
    s.push_word(0x14ea03u, edi);
    ebx = flags.plus(ebx, s.read(0x14ea04u, ecx + 0x44u), 4u);
    copy_configuration(s);
    publish_configuration(s);
    edi = s.pop_word(0x14eac7u);
    esi = s.pop_word(0x14eac8u);
    ebx = s.pop_word(0x14eac9u);
    s.at(0x14eacau);
    esp = ebp;
    ebp = s.pop_word(0x14eaccu);
    s.finish(0x14eacdu, continuation, 4u);
}

inline void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (r(memory, abi.gp[4], 4u) != continuation)
        throw std::runtime_error("Campaign player configuration requires its original player record caller");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        configure(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace halo2::native_campaign_map_player_configuration_tu15

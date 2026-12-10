#pragma once

#include "campaign/native_campaign_map_player_profile_tu15.hpp"

namespace halo2::native_campaign_map_player_cold_services_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace identity = native_campaign_map_participant_identities_tu15;
namespace record = native_campaign_map_player_record_tu15;

inline constexpr Word rule_globals = 0x4f63b8u;
inline constexpr Word rule_table = 0x56dfa0u;

inline bool no_rule_owner(const Frame &s) {
    const auto rules = r(s.memory, rule_globals, 4u);
    const auto mode = r(s.memory, rules + 0xc14u, 4u);
    return !r(s.memory, rule_table + 4u * mode, 4u);
}

inline void choose_initial_team(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(0x15ab10u, ecx);
    eax = s.read(0x15ab11u, rule_globals);
    ecx = s.read(0x15ab16u, eax + 0xc14u);
    eax = s.read(0x15ab1cu, rule_table + 4u * ecx);
    s.at(0x15ab23u);
    s.flags.logic(eax, 4u);
    ecx = s.pop_word(0x15abadu);
    s.finish(0x15abaeu, 0x14ea54u, 8u);
}

inline void update_team_owner(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x15ad50u);
    esp = s.flags.minus(esp, 0x28u, 4u);
    s.push_word(0x15ad53u, esi);
    s.push_word(0x15ad54u, edi);
    edi = s.read(0x15ad55u, rule_globals);
    s.at(0x15ad5bu);
    esi = eax;
    eax = s.read(0x15ad5du, edi + 0xc14u);
    ecx = s.read(0x15ad63u, rule_table + 4u * eax);
    s.at(0x15ad6au);
    s.flags.logic(ecx, 4u);
    edi = s.pop_word(0x15ae46u);
    esi = s.pop_word(0x15ae47u);
    s.at(0x15ae48u);
    esp = s.flags.plus(esp, 0x28u, 4u);
    s.finish(0x15ae4bu, 0x14ea96u, 4u);
}

inline void update_rank_owner(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(0x15ae50u, esi);
    esi = s.read(0x15ae51u, rule_globals);
    esi = s.read(0x15ae57u, esi + 0xc14u);
    s.push_word(0x15ae5du, edi);
    edi = s.read(0x15ae5eu, rule_table + 4u * esi);
    s.at(0x15ae65u);
    s.flags.logic(edi, 4u);
    edi = s.pop_word(0x15af36u);
    esi = s.pop_word(0x15af37u);
    s.finish(0x15af38u, 0x14eab7u);
}

inline void assign_initial_lives(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x15a660u);
    esp = s.flags.minus(esp, 0x28u, 4u);
    s.push_word(0x15a663u, ebx);
    ebx = s.read(0x15a664u, rule_globals);
    s.push_word(0x15a66au, edi);
    s.at(0x15a66bu);
    edi = eax;
    eax = s.read(0x15a66du, ebx + 0xc14u);
    ecx = s.read(0x15a673u, rule_table + 4u * eax);
    s.at(0x15a67au);
    s.flags.logic(ecx, 4u);
    edi = s.pop_word(0x15a854u);
    ebx = s.pop_word(0x15a855u);
    s.at(0x15a856u);
    esp = s.flags.plus(esp, 0x28u, 4u);
    s.finish(0x15a859u, 0x14e7a4u);
}

inline void add_campaign_player_target(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x1d03a0u, 0x4f3218u);
    flags.minus(s.read(0x1d03a5u, eax + 8u), 1u, 4u);
    if (flags.zf) {
        eax = s.read(0x1d03abu, 0x5020a4u);
        s.push_word(0x1d03b0u, ebp);
        s.push_word(0x1d03b1u, edi);
        s.set(1, flags.logic(0u, 1u), 1u);
        edi = 2u;
        edx = flags.logic(identity::none, 4u);
        do {
            flags.minus(s.read(0x1d03c0u, eax), edx, 4u);
            if (flags.zf) {
                s.at(0x1d03c4u);
                flags.logic(ecx & 0xffu, 1u);
                if (flags.zf) {
                    ecx = flags.logic(0u, 4u);
                    ebp = eax;
                    for (Word lane = 0; lane < 7u; ++lane)
                        record::store(s, 0x1d03ccu + lane * 3u, ebp + lane * 4u, ecx);
                    record::store(s, 0x1d03e1u, eax + 0xau, ecx, 2u);
                    record::store(s, 0x1d03e5u, eax, esi);
                    record::store(s, 0x1d03e7u, eax + 4u, edx);
                    record::store(s, 0x1d03eau, eax + 8u, edx, 2u);
                    s.set(1, 1u, 1u);
                }
            }
            eax = flags.plus(eax, 0x1cu, 4u);
            edi = flags.increment(edi, 4u, true);
        } while (!flags.zf);
        edi = s.pop_word(0x1d03f6u);
        ebp = s.pop_word(0x1d03f7u);
    }
    s.finish(0x1d03f8u, 0x14e79du);
}

inline void compare_profile_name(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x32bde4u, ebp);
    ebp = esp;
    auto count = s.read(0x32bde7u, ebp + 0x10u);
    flags.minus(count, 0u, 4u);
    if (flags.zf) {
        eax = flags.logic(0u, 4u);
        ebp = s.pop_word(0x32bdefu);
        s.finish(0x32bdf0u, 0x14ea75u);
        return;
    }
    ecx = s.read(0x32bdf1u, ebp + 8u);
    edx = s.read(0x32bdf4u, ebp + 0xcu);
    for (;;) {
        count = flags.increment(s.read(0x32bdf7u, ebp + 0x10u), 4u, true);
        record::store(s, 0x32bdf7u, ebp + 0x10u, count);
        if (flags.zf)
            break;
        s.set(0, s.read(0x32bdfcu, ecx, 2u), 2u);
        flags.logic(eax & 0xffffu, 2u);
        if (flags.zf)
            break;
        flags.minus(eax, s.read(0x32be04u, edx, 2u), 2u);
        if (!flags.zf)
            break;
        ecx = flags.increment(ecx, 4u, false);
        ecx = flags.increment(ecx, 4u, false);
        edx = flags.increment(edx, 4u, false);
        edx = flags.increment(edx, 4u, false);
    }
    eax = s.read(0x32be0fu, ecx, 2u);
    ecx = s.read(0x32be12u, edx, 2u);
    s.at(0x32be15u);
    eax = flags.minus(eax, ecx, 4u);
    ebp = s.pop_word(0x32be17u);
    s.finish(0x32be18u, 0x14ea75u);
}

inline void keep_existing_controller(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x151c90u, identity::player_pool);
    edx = s.read(0x151c95u, eax + 0x44u);
    s.push_word(0x151c98u, ebx);
    ebx = s.read(0x151c99u, esp + 8u);
    s.push_word(0x151c9du, esi);
    esi = flags.logic(ebx & 0xffffu, 4u);
    esi = flags.product(esi, record::player_stride);
    eax = record::signed_word(s.read(0x151cacu, esi + edx + 0x28u, 2u));
    esi = flags.plus(esi, edx, 4u);
    s.push_word(0x151cb3u, edi);
    edi = s.read(0x151cb4u, esp + 0x14u);
    flags.minus(eax, edi, 4u);
    edi = s.pop_word(0x151d2au);
    esi = s.pop_word(0x151d2bu);
    ebx = s.pop_word(0x151d2cu);
    s.finish(0x151d2du, 0x14edfau, 8u);
}

inline bool run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    if (call.tail)
        return false;
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    struct Owner {
        Word continuation{};
        void (*body)(Frame &){};
    } owner;
    switch (call.target) {
    case 0x15ab10u:
        if (call.instruction == 0x14ea4fu && no_rule_owner(frame))
            owner = {0x14ea54u, choose_initial_team};
        break;
    case 0x15ad50u:
        if (call.instruction == 0x14ea91u && no_rule_owner(frame))
            owner = {0x14ea96u, update_team_owner};
        break;
    case 0x15ae50u:
        if (call.instruction == 0x14eab2u && no_rule_owner(frame))
            owner = {0x14eab7u, update_rank_owner};
        break;
    case 0x15a660u:
        if (call.instruction == 0x14e79fu && no_rule_owner(frame))
            owner = {0x14e7a4u, assign_initial_lives};
        break;
    case 0x1d03a0u:
        if (call.instruction == 0x14e798u)
            owner = {0x14e79du, add_campaign_player_target};
        break;
    case 0x32bde4u:
        if (call.instruction == 0x14ea70u)
            owner = {0x14ea75u, compare_profile_name};
        break;
    case 0x151c90u:
        if (call.instruction == 0x14edf5u) {
            const auto pool = r(memory, identity::player_pool, 4u);
            const auto index = r(memory, abi.gp[4] + 4u, 4u) & 0xffffu;
            const auto row = r(memory, pool + 0x44u, 4u) + index * record::player_stride;
            if (record::signed_word(r(memory, row + 0x28u, 2u)) == r(memory, abi.gp[4] + 8u, 4u))
                owner = {0x14edfau, keep_existing_controller};
        }
        break;
    default:
        break;
    }
    if (!owner.body || r(memory, abi.gp[4], 4u) != owner.continuation)
        return false;
    try {
        owner.body(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}
} // namespace halo2::native_campaign_map_player_cold_services_tu15

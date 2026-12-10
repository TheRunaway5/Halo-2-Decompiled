#pragma once

#include "campaign/native_campaign_map_player_configuration_tu15.hpp"

namespace halo2::native_campaign_map_player_profile_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace identity = native_campaign_map_participant_identities_tu15;
namespace record = native_campaign_map_player_record_tu15;
namespace configuration = native_campaign_map_player_configuration_tu15;

inline constexpr Word entry = 0x14e7b0u;
inline constexpr Word continuation = 0x14ea41u;

inline void select_profile_team(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    if (flags.zf) {
        esi = s.read(0x14e7ccu, ecx + 0x100u);
        s.push_word(0x14e7d2u, ebx);
        ebx = flags.logic(0u, 4u);
        eax = flags.logic(0u, 4u);
        flags.logic(esi, 4u);
        bool exhausted = false;
        if (std::bit_cast<std::int32_t>(esi) > 0) {
            ecx = s.read(0x14e7dbu, ecx + 0x104u);
            do {
                const auto team = s.read(0x14e7e1u, ecx + 0x2cu, 2u);
                flags.minus(team, 0xffffu, 2u);
                if (!flags.zf) {
                    ebx = record::signed_word(s.read(0x14e7fau, ecx + 0x2cu, 2u));
                    break;
                }
                eax = flags.increment(eax, 4u, false);
                ecx = flags.plus(ecx, 0x34u, 4u);
                flags.minus(eax, esi, 4u);
                exhausted = !identity::smaller(s);
            } while (!exhausted);
        }
        record::store(s, exhausted ? 0x14e7f0u : 0x14e7feu, edx + 0x7cu, 1u, 1u);
        record::store(s, exhausted ? 0x14e7f4u : 0x14e802u, edx + 0x44u, ebx, 1u);
        ebx = s.pop_word(exhausted ? 0x14e7f7u : 0x14e805u);
    } else {
        s.at(0x14e808u);
        flags.minus(eax, 2u, 4u);
        if (flags.zf) {
            eax = configuration::signed_byte(s.read(0x14e80du, edx + 0x44u, 1u));
            eax = flags.increment(eax, 4u, true);
            if (!flags.zf)
                eax = flags.minus(eax, 2u, 4u);
            eax = flags.zf ? 3u : 2u;
            record::store(s, 0x14e823u, edx + 0x44u, eax, 1u);
        }
    }
    s.set(0, s.read(0x14e826u, edx + 0x44u, 1u), 1u);
    flags.minus(eax, 0xffu, 1u);
    if (flags.zf)
        return;
    flags.logic(eax & 0xffu, 1u);
    if (flags.sf) {
        eax = flags.logic(0u, 4u);
    } else {
        ecx = s.read(0x14e835u, edi + 0x138u);
        eax = configuration::signed_byte(eax);
        ecx = flags.increment(ecx, 4u, true);
        flags.minus(eax, ecx, 4u);
        if (!flags.zf && !identity::smaller(s))
            eax = ecx;
    }
    record::store(s, 0x14e845u, edx + 0x44u, eax, 1u);
}

inline void clamp_optional_byte(Frame &s, Word offset, Word first) {
    auto &eax = s.gp[0];
    auto &flags = s.flags;
    const auto field = s.gp[2] + offset;
    s.set(0, s.read(first, field, 1u), 1u);
    flags.minus(eax, 0xffu, 1u);
    if (flags.zf)
        return;
    flags.logic(eax & 0xffu, 1u);
    if (flags.sf) {
        eax = flags.logic(0u, 4u);
    } else {
        flags.minus(eax, 0x7fu, 1u);
        eax = configuration::signed_byte(eax);
    }
    record::store(s, first + 0x1du, field, eax, 1u);
}

inline void clamp_profile_id(Frame &s) {
    auto &eax = s.gp[0];
    const auto profile = s.gp[2];
    auto &flags = s.flags;
    eax = s.read(0x14e888u, profile + 0x84u);
    flags.minus(eax, identity::none, 4u);
    bool valid = !flags.zf;
    if (valid) {
        flags.logic(eax, 4u);
        valid = !flags.sf;
    }
    if (valid) {
        flags.minus(eax, 16u, 4u);
        valid = identity::smaller(s);
    }
    if (!valid) {
        record::store(s, 0x14e922u, profile + 0x84u, identity::none);
        record::store(s, 0x14e92cu, profile + 0x8cu, identity::none);
        record::store(s, 0x14e936u, profile + 0x8au, identity::none, 2u);
        record::store(s, 0x14e93fu, profile + 0x88u, identity::none, 2u);
        return;
    }
    eax = s.read(0x14e8a4u, profile + 0x8cu);
    flags.logic(eax, 4u);
    if (flags.sf) {
        eax = flags.logic(0u, 4u);
    } else {
        flags.minus(eax, 0x3fffffffu, 4u);
        if (!flags.zf && !identity::smaller(s))
            eax = 0x3fffffffu;
    }
    record::store(s, 0x14e8beu, profile + 0x8cu, eax);
    s.set(0, s.read(0x14e8c4u, profile + 0x88u, 2u), 2u);
    flags.logic(eax & 0xffffu, 2u);
    if (flags.sf) {
        eax = flags.logic(0u, 4u);
    } else {
        flags.minus(eax, 0x7fu, 2u);
        eax = flags.zf || identity::smaller(s) ? record::signed_word(eax) : 0x7fu;
    }
    record::store(s, 0x14e8e4u, profile + 0x88u, eax, 2u);
    s.set(0, s.read(0x14e8ebu, profile + 0x8au, 2u), 2u);
    flags.logic(eax & 0xffffu, 2u);
    if (flags.sf) {
        eax = flags.logic(0u, 4u);
        record::store(s, 0x14e8f9u, profile + 0x8au, eax, 2u);
    } else {
        flags.minus(eax, 0x7fu, 2u);
        const bool upper = !flags.zf && !identity::smaller(s);
        eax = upper ? 0x7fu : record::signed_word(eax);
        record::store(s, upper ? 0x14e90du : 0x14e919u, profile + 0x8au, eax, 2u);
    }
}

inline void clamp_profile_mode(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.set(0, s.read(0x14e948u, edx + 0x7du, 1u), 1u);
    flags.logic(eax & 0xffu, 1u);
    if (flags.sf) {
        eax = flags.logic(0u, 4u);
    } else {
        flags.minus(eax, 3u, 1u);
        eax = flags.zf || identity::smaller(s) ? configuration::signed_byte(eax) : 3u;
    }
    record::store(s, 0x14e961u, edx + 0x7du, eax, 1u);
    s.set(0, s.read(0x14e964u, edx + 0x81u, 1u), 1u);
    flags.logic(eax & 0xffu, 1u);
    if (flags.sf) {
        ecx = flags.logic(0u, 4u);
    } else {
        flags.minus(eax, 7u, 1u);
        ecx = flags.zf || identity::smaller(s) ? configuration::signed_byte(eax) : 7u;
    }
    eax = configuration::signed_byte(eax);
    flags.minus(ecx, eax, 4u);
    if (!flags.zf)
        record::store(s, 0x14e985u, edx + 0x81u, 0u, 1u);
    eax = s.read(0x14e98cu, 0x4f63b8u);
    ecx = s.read(0x14e991u, eax + 0xc14u);
    esi = s.read(0x14e997u, 0x56dfa0u + ecx * 4u);
    flags.logic(esi, 4u);
    if (flags.zf)
        return;
    ecx = s.read(0x14e9a2u, 0x4f3218u);
    s.set(1, s.read(0x14e9a8u, ecx + 0x184u, 1u), 1u);
    s.set(1, flags.logic(ecx & 1u, 1u), 1u);
    record::store(s, 0x14e9b1u, esp + 0xbu, ecx, 1u);
    if (flags.zf)
        return;
    s.set(1, s.read(0x14e9b7u, edx + 0x7cu, 1u), 1u);
    flags.minus(ecx, 0xffu, 1u);
    if (flags.zf)
        return;
    eax = s.read(0x14e9bfu, eax + 0xau, 2u);
    esi = flags.shift(1u, ecx & 31u, 4u);
    flags.logic(eax & esi, 4u);
    if (flags.zf)
        record::store(s, 0x14e9ceu, edx + 0x7cu, 0xffu, 1u);
}

inline void prepare_profile(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(entry, ecx);
    eax = s.read(0x14e7b1u, 0x4f3218u);
    eax = s.read(0x14e7b6u, eax + 8u);
    s.flags.minus(eax, 1u, 4u);
    ecx = s.read(0x14e7bcu, 0x4ecc20u);
    s.push_word(0x14e7c2u, esi);
    s.push_word(0x14e7c3u, edi);
    edi = s.read(0x14e7c4u, 0x4ecc1cu);
    select_profile_team(s);
    clamp_optional_byte(s, 0x7eu, 0x14e848u);
    clamp_optional_byte(s, 0x7fu, 0x14e868u);
    clamp_profile_id(s);
    clamp_profile_mode(s);
    edi = s.pop_word(0x14e9d2u);
    esi = s.pop_word(0x14e9d3u);
    ecx = s.pop_word(0x14e9d4u);
    s.finish(0x14e9d5u, continuation);
}

inline void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (r(memory, abi.gp[4], 4u) != continuation)
        throw std::runtime_error("Campaign player profile requires its original configuration caller");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        prepare_profile(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace halo2::native_campaign_map_player_profile_tu15

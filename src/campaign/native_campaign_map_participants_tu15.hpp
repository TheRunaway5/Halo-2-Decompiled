#pragma once

#include "campaign/native_campaign_map_participant_identities_tu15.hpp"

namespace halo2::native_campaign_map_participants_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace identity = native_campaign_map_participant_identities_tu15;

inline constexpr Word entry = 0x13a920u;
inline constexpr Word call_site = 0x191e10u;
inline constexpr Word continuation = 0x191e15u;

inline bool takes_cold_identity_path(const Frame &s) {
    return !(s.other_flags & 0x400u) && identity::cold_pool(s);
}

inline void apply_machine_identities(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x13a92du, ebx);
    ebx = s.read(0x13a92eu, 0x4f3218u);
    ecx = s.read(0x13a934u, ebx + 0x270u);
    s.at(0x13a93au);
    ebx = flags.plus(ebx, 8u, 4u);
    s.at(0x13a93du);
    eax = ebx + 0x26cu;
    s.push_word(0x13a943u, eax);
    s.push_word(0x13a944u, ecx);
    if (takes_cold_identity_path(s)) {
        s.push_word(0x13a945u, 0x13a94au);
        identity::remap_machine_table(s);
    } else {
        s.call(0x13a945u, 0x14f180u, 0x13a94au, 8u);
    }
    s.set(0, s.read(0x13a94au, ebx + 0x2ccu, 1u), 1u);
    s.at(0x13a950u);
    flags.logic(eax & 0xffu, 1u);
    s.at(0x13a952u);
    if (flags.zf) {
        s.push_word(0x13a95du, 0u);
    } else {
        s.at(0x13a954u);
        edx = ebx + 0x2cdu;
        s.push_word(0x13a95au, edx);
        s.at(0x13a95bu);
    }
    if (takes_cold_identity_path(s)) {
        s.push_word(0x13a95fu, 0x13a964u);
        identity::select_local_key(s, 0x13a964u);
    } else {
        s.call(0x13a95fu, 0x14f3d0u, 0x13a964u, 4u);
    }
}

inline void create_local_participants(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x13a964u, edi);
    s.at(0x13a965u);
    edi = flags.logic(0u, 4u);
    s.at(0x13a967u);
    ebx = flags.plus(ebx, 0x2d4u, 4u);
    s.at(0x13a96du);
    do {
        flags.minus(s.read(0x13a970u, ebx, 1u), 0u, 1u);
        s.at(0x13a973u);
        if (!flags.zf)
            s.call(0x13a975u, 0x14e730u, 0x13a97au);
        s.at(0x13a97au);
        edi = flags.increment(edi, 4u, false);
        s.at(0x13a97bu);
        ebx = flags.plus(ebx, 0xe4u, 4u);
        s.at(0x13a981u);
        flags.minus(edi, identity::slots, 4u);
        s.at(0x13a984u);
    } while (identity::smaller(s));
    s.set(0, s.read(0x13a986u, 0x4dc040u, 1u), 1u);
    s.at(0x13a98bu);
    flags.logic(eax & 0xffu, 1u);
    edi = s.pop_word(0x13a98du);
    s.at(0x13a98eu);
    if (!flags.zf) {
        s.set(0, s.read(0x13a990u, 0x4dc04bu, 1u), 1u);
        s.at(0x13a995u);
        flags.logic(eax & 0xffu, 1u);
        s.at(0x13a997u);
        if (flags.zf) {
            ebx = s.read(0x13a999u, 0x4dc050u);
            s.call(0x13a99fu, 0x87140u, 0x13a9a4u);
        }
    }
    ebx = s.pop_word(0x13a9a4u);
    s.required(0x13a9a5u, 0x1ef660u, true);
}

inline void prepare(Frame &s) {
    s.set(0, s.read(entry, 0x4f9c6cu, 1u), 1u);
    s.at(0x13a925u);
    s.flags.logic(s.gp[0] & 0xffu, 1u);
    s.at(0x13a927u);
    if (!s.flags.zf) {
        s.finish(0x13a9aau, continuation);
        return;
    }
    apply_machine_identities(s);
    create_local_participants(s);
}

// The map controller constructs the real 191E15 return word before this
// provider runs. The readiness store remains entirely in the BSP success arm.
inline void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (r(memory, abi.gp[4], 4u) != continuation)
        throw std::runtime_error("Campaign local roster requires its original map-load caller");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        prepare(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace halo2::native_campaign_map_participants_tu15

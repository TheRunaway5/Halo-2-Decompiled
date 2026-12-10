#pragma once

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "gameplay/native_tu15_datum_claim.hpp"
#include "physics/runtime/native_tu15_datum_specific.hpp"

namespace halo2::native_campaign_map_player_creation_tu15 {
using namespace native_campaign_ai_behavior_score_detail;

inline constexpr Word entry = 0x14e730u;
inline constexpr Word call_site = 0x13a975u;
inline constexpr Word continuation = 0x13a97au;

inline void claim_player_slot(Frame &s) {
    s.push_word(0x14e737u, 0x14e73cu);
    auto initialize = [](Frame &child) {
        if (!native_datum_specific_detail::initialize(child))
            throw std::runtime_error("Required native player datum initialization is unavailable");
    };
    const auto *cursor = s.instruction_cursor;
    native_datum_claim_detail::Adapter<Frame, decltype(initialize)> claim(
        s, cursor ? cursor->position : nullptr, nullptr, initialize);
    claim.load();
    claim.run();
}

inline void create_player(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    edx = s.read(entry, 0x4f54f4u);
    s.push_word(0x14e736u, esi);
    claim_player_slot(s);
    s.at(0x14e73cu);
    esi = eax;
    s.at(0x14e73eu);
    flags.minus(esi, 0xffffffffu, 4u);
    s.at(0x14e741u);
    if (!flags.zf) {
        s.push_word(0x14e743u, ebx);
        s.push_word(0x14e744u, 1u);
        s.push_word(0x14e746u, esi);
        s.call(0x14e747u, 0x14ebe0u, 0x14e74cu, 12u);
        ecx = s.read(0x14e74cu, 0x4f54f4u);
        edx = s.read(0x14e752u, ecx + 0x44u);
        s.at(0x14e755u);
        eax = esi;
        s.at(0x14e757u);
        eax = flags.logic(eax & 0xffffu, 4u);
        s.at(0x14e75cu);
        eax = flags.product(eax, 0x21cu);
        s.at(0x14e762u);
        w(s.memory, s.observe, 0x14e762u, eax + edx + 0x218u, 2u, 0u);
        s.set(0, s.read(0x14e76cu, ebx + 1u, 1u), 1u);
        s.at(0x14e76fu);
        flags.logic(eax & 0xffu, 1u);
        s.at(0x14e771u);
        if (flags.zf) {
            eax = s.read(0x14e773u, 0x4f54f0u);
            const auto count = flags.increment(s.read(0x14e778u, eax), 4u, false);
            w(s.memory, s.observe, 0x14e778u, eax, 4u, count);
            s.set(0, s.read(0x14e77au, 0x4dc040u, 1u), 1u);
            s.at(0x14e77fu);
            flags.logic(eax & 0xffu, 1u);
            s.at(0x14e781u);
            if (!flags.zf) {
                s.set(0, s.read(0x14e783u, 0x4dc04bu, 1u), 1u);
                s.at(0x14e788u);
                flags.logic(eax & 0xffu, 1u);
                s.at(0x14e78au);
                if (flags.zf) {
                    eax = s.read(0x14e78cu, 0x4dc04cu);
                    s.push_word(0x14e791u, esi);
                    s.push_word(0x14e792u, eax);
                    s.call(0x14e793u, 0x6a8e0u, 0x14e798u, 8u);
                }
            }
            s.call(0x14e798u, 0x1d03a0u, 0x14e79du);
            s.at(0x14e79du);
            eax = esi;
            s.call(0x14e79fu, 0x15a660u, 0x14e7a4u);
        }
    }
    s.at(0x14e7a4u);
    eax = esi;
    esi = s.pop_word(0x14e7a6u);
    s.finish(0x14e7a7u, continuation);
}

// The active options slot in 13A920 has pushed its own return word.
// Remaining services receive their actual child frame and must own its result.
inline void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (r(memory, abi.gp[4], 4u) != continuation)
        throw std::runtime_error("Campaign player creation requires its original roster caller");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    if (native_datum_specific_detail::initialize_reference_mode() ||
        !native_datum_specific_detail::admitted(frame, 0x16e7f0u, 0x16e891u))
        throw std::runtime_error("Campaign player creation requires the native datum owner");
    try {
        create_player(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace halo2::native_campaign_map_player_creation_tu15

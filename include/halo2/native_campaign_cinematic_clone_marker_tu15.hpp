#pragma once

#include "halo2/native_weapon_effect_dispatch_tu15.hpp"

#include <stdexcept>

namespace halo2 {

// BAF10 asks for one world-space marker per object. Reuse the existing native
// selector and its original children with the live call and operand banks.
inline bool native_campaign_clone_attachment_marker_owner_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsWorldRuntimeAbi &abi,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    if (call.target != 0xbad60u || call.tail || (call.instruction != 0xbaf69u && call.instruction != 0xbaf7bu) ||
        !abi.floating_point || abi.active_mmx)
        return false;

    const auto sp = abi.gp[4];
    const auto output_offset = call.instruction == 0xbaf69u ? 0x78u : 0xe8u;
    if ((abi.gp[1] & 0xffu) || abi.gp[3] != sp + output_offset)
        return false;
    std::array<std::byte, 4> return_word;
    memory.read(sp, return_word);
    const auto continuation = call.instruction + 5u;
    for (unsigned byte = 0; byte < return_word.size(); ++byte) {
        if (return_word[byte] != std::byte((continuation >> (byte * 8u)) & 0xffu))
            return false;
    }

    auto owners = services;
    owners.required_owner = [&owners](auto &retained, const auto &child, auto &frame, const auto &record) {
        if (child.tail || !(
            (child.instruction == 0xbad73u && child.target == 0xbacd0u) ||
            (child.instruction == 0xbad39u && child.target == 0xfc510u) ||
            (child.instruction == 0xbadffu && child.target == 0x1e11b0u) ||
            (child.instruction == 0xbae18u && child.target == 0x1e1200u) ||
            (child.instruction == 0x1e12a6u && child.target == 0x144910u) ||
            (child.instruction == 0x1e12ebu && child.target == 0x145560u)))
            throw std::runtime_error("Unexpected native cinematic clone marker child");
        native_weapon_effect_dispatch_tu15_run(retained, child.target, frame, owners, record);
    };
    native_weapon_effect_dispatch_tu15_run(memory, call.target, abi, owners, observe);
    return true;
}

} // namespace halo2

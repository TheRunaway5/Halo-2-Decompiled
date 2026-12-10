#pragma once

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_object_scan.hpp"

namespace halo2::native_campaign_bsp_pre_switch_objects_tu15 {
using namespace native_campaign_ai_behavior_score_detail;

inline constexpr Word entry = 0xd73a0u;
inline constexpr Word call_site = 0x11e94bu;
inline constexpr Word continuation = 0x11e94du;
inline constexpr Word object_pool = 0x4ecbd0u;
inline constexpr Word structure_state = 0x4ecbf4u;
inline constexpr Word none = 0xffffffffu;

inline Word signed_byte(Word value) {
    return std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(value)));
}
inline Word signed_word(Word value) {
    return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(value)));
}
inline void store(Frame &s, Word site, Word address, Word value, unsigned bytes) {
    s.at(site);
    w(s.memory, s.observe, site, address, bytes, value);
}

inline void disconnect_reassociated_object(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0xd7478u, object_pool);
    edx = s.read(0xd747eu, ecx + 0x44u);
    eax = flags.logic(esi & 0xffffu, 4u);
    eax *= 3u;
    eax = s.read(0xd748bu, edx + eax * 4u + 8u);
    ebx = s.read(0xd748fu, eax + 4u);
    ebx = flags.logic(ebx & 0xffffff7fu, 4u);
    store(s, 0xd7498u, eax + 4u, ebx, 4u);
    eax = flags.right(ebx, 8u, 4u, false);
    flags.logic(eax & 1u, 1u);
    if (flags.zf) {
        eax = s.read(0xd74a4u, 0x4eabc4u);
        flags.logic(eax, 4u);
        if (!flags.zf) {
            flags.minus(s.read(0xd74adu, eax, 1u), 0u, 1u);
            if (!flags.zf) {
                s.push_word(0xd74b2u, 0u);
                s.push_word(0xd74b4u, esi);
                s.call(0xd74b5u, 0xba630u, 0xd74bau, 8u);
            }
        }
    }
    const auto flags_word = flags.logic(s.read(0xd74bau, edi + 4u) & 0xf7ffffffu, 4u);
    store(s, 0xd74bau, edi + 4u, flags_word, 4u);
}

inline void prepare_object(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    flags.minus(s.read(0xd73f4u, edi + 0x14u), none, 4u);
    if (!flags.zf)
        return;
    s.set(1, s.read(0xd73feu, edi + 0xabu, 1u), 1u);
    flags.minus(ecx, 0xffu, 1u);
    if (flags.zf)
        return;
    edx = flags.shift(1u, ecx & 31u, 4u);
    flags.logic(edx & 3u, 1u);
    if (flags.zf) {
        s.at(0xd742bu);
        eax = flags.logic(0u, 4u);
    } else {
        esi = signed_word(s.read(0xd7419u, edi + 0x1au, 2u));
        edx = signed_byte(s.read(0xd741du, edi + 0xaau, 1u));
        s.call(0xd7424u, 0xd77a0u, 0xd7429u);
    }
    ecx = s.read(0xd742du, edi + 4u);
    esi = s.read(0xd7430u, esp + 0x20u);
    ebx = ecx;
    ecx = flags.right(ecx, 27u, 4u, false);
    s.set(1, flags.logic(ecx & 1u, 1u), 1u);
    store(s, 0xd743cu, esp + 0x13u, ecx, 1u);
    ecx = s.read(0xd7440u, esp + 0x2cu);
    ebx = flags.right(ebx, 7u, 4u, false);
    s.push_word(0xd7447u, ebp);
    s.set(3, flags.logic(ebx & 1u, 1u), 1u);
    s.call(0xd744bu, 0xd7a20u, 0xd7450u, 4u);
    s.push_word(0xd7450u, esi);
    store(s, 0xd7451u, esp + 0x16u, eax, 1u);
    s.call(0xd7455u, 0xc0b60u, 0xd745au, 4u);
    flags.logic(eax & 0xffu, 1u);
    s.set(0, 1u, 1u);
    if (flags.zf)
        s.set(0, s.read(0xd7460u, esp + 0x12u, 1u), 1u);
    flags.logic(ebx & 0xffu, 1u);
    if (flags.zf) {
        flags.logic(eax & 0xffu, 1u);
        if (flags.zf) {
            ebx = esi;
            s.call(0xd7506u, 0xd77f0u, 0xd750bu);
            return;
        }
    } else {
        flags.logic(eax & 0xffu, 1u);
        if (flags.zf)
            return;
        s.set(0, s.read(0xd7470u, esp + 0x13u, 1u), 1u);
        flags.logic(eax & 0xffu, 1u);
        if (!flags.zf)
            disconnect_reassociated_object(s);
    }
    eax = s.read(0xd74c1u, esp + 0x2cu);
    flags.minus(eax, 0xffffu, 2u);
    if (!flags.zf)
        store(s, 0xd74cbu, edi + 0xaeu, eax, 1u);
}

inline void scan_first(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.flags.logic(none, 4u);
    store(s, 0xd73bfu, esp + 0x14u, eax, 4u);
    store(s, 0xd73c3u, esp + 0x1cu, eax, 4u);
    s.push_word(0xd73c7u, edi);
    eax = esp + 0x18u;
    s.push_word(0xd73ccu, eax);
    store(s, 0xd73cdu, esp + 0x28u, 0x86868686u, 4u);
    store(s, 0xd73d5u, esp + 0x20u, 0u, 1u);
    store(s, 0xd73dau, esp + 0x22u, 0u, 2u);
    s.push_word(0xd73e1u, 0xd73e6u);
    native_object_scan_detail::run_source_abi(s);
    edi = eax;
    s.flags.logic(edi, 4u);
    store(s, 0xd73eau, esp + 0x14u, edi, 4u);
}

inline void scan_next(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    ecx = esp + 0x18u;
    s.push_word(0xd74d5u, ecx);
    s.push_word(0xd74d6u, 0xd74dbu);
    native_object_scan_detail::run_source_abi(s);
    edi = eax;
    s.flags.logic(edi, 4u);
    store(s, 0xd74dfu, esp + 0x14u, edi, 4u);
}

inline void prepare(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(entry);
    esp = flags.minus(esp, 0x18u, 4u);
    s.push_word(0xd73a3u, ebx);
    ebx = s.read(0xd73a4u, esp + 0x20u);
    s.push_word(0xd73a8u, ebp);
    s.push_word(0xd73a9u, esi);
    esi = s.read(0xd73aau, structure_state);
    s.set(5, s.read(0xd73b0u, esi, 2u), 2u);
    flags.minus(ebp, ebx, 2u);
    if (flags.zf) {
        store(s, 0xd751au, esi, ebx, 2u);
        esi = s.pop_word(0xd751du);
        ebp = s.pop_word(0xd751eu);
        ebx = s.pop_word(0xd751fu);
        s.at(0xd7520u);
        esp = flags.plus(esp, 0x18u, 4u);
        s.finish(0xd7523u, continuation, 4u);
        return;
    }
    scan_first(s);
    if (flags.zf) {
        edi = s.pop_word(0xd750du);
        store(s, 0xd750eu, esi, ebx, 2u);
        esi = s.pop_word(0xd7511u);
        ebp = s.pop_word(0xd7512u);
        ebx = s.pop_word(0xd7513u);
        s.at(0xd7514u);
        esp = flags.plus(esp, 0x18u, 4u);
        s.finish(0xd7517u, continuation, 4u);
        return;
    }
    do {
        prepare_object(s);
        scan_next(s);
    } while (!flags.zf);
    s.set(2, s.read(0xd74e9u, esp + 0x2cu, 2u), 2u);
    eax = s.read(0xd74eeu, structure_state);
    edi = s.pop_word(0xd74f3u);
    esi = s.pop_word(0xd74f4u);
    ebp = s.pop_word(0xd74f5u);
    store(s, 0xd74f6u, eax, edx, 2u);
    ebx = s.pop_word(0xd74f9u);
    s.at(0xd74fau);
    esp = flags.plus(esp, 0x18u, 4u);
    s.finish(0xd74fdu, continuation, 4u);
}

inline void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (r(memory, abi.gp[4], 4u) != continuation)
        throw std::runtime_error("BSP pre-switch object callback lost the original return frame");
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
} // namespace halo2::native_campaign_bsp_pre_switch_objects_tu15

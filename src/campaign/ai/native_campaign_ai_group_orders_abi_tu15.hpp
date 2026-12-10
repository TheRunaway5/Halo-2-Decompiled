#pragma once

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2::native_campaign_ai_group_orders_abi_tu15 {
using namespace native_campaign_ai_behavior_score_detail;

inline constexpr Word entry = 0x27f9c0u;
inline constexpr Word call_site = 0x2af99fu;
inline constexpr Word continuation = 0x2af9a4u;
inline constexpr Word scenario = 0x4ecc20u;
inline constexpr Word groups = 0x52be80u;
inline constexpr Word squads = 0x52be7cu;
inline constexpr Word clock = 0x51df54u;
inline constexpr Word none = 0xffffffffu;

inline Word signed_half(Word value) {
    return Word(std::bit_cast<std::int16_t>(std::uint16_t(value)));
}

inline void store(Frame &s, Word pc, Word at, Word value, unsigned width) {
    s.at(pc);
    w(s.memory, s.observe, pc, at, width, value);
}

inline void order_script(Frame &s, Word join) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0x29b450u, scenario);
    edx = s.read(0x29b456u, ecx + 0x244u);
    eax = flags.product(signed_half(eax), 0x7cu);
    eax = flags.plus(eax, edx, 4u);
    flags.minus(s.read(0x29b464u, eax + 0x4cu, 2u), 0xffffu, 2u);
    if (!flags.zf) {
        edx = s.read(0x29b46bu, esp + 4u);
        s.store(0x29b46fu, 0x50ef04u, edx);
        eax = signed_half(s.read(0x29b475u, eax + 0x4cu, 2u));
        ecx = s.read(0x29b479u, ecx + 0x1bcu);
        eax *= 5u;
        edx = s.read(0x29b482u, ecx + eax * 8u + 0x24u);
        s.push_word(0x29b486u, 0u);
        s.push_word(0x29b488u, edx);
        s.call(0x29b489u, 0x211690u, 0x29b48eu, 8u);
    }
    s.finish(0x29b48eu, join, 4u);
}

inline void publish_group(Frame &s, Word join) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x20b0f0u, groups);
    edx = flags.logic(edx & 0xffffu, 4u);
    ecx = flags.product(edx, 0x38u);
    s.push_word(0x20b100u, edi);
    edi = s.read(0x20b101u, eax + 0x44u);
    s.set(0, s.read(0x20b104u, esp + 8u, 1u), 1u);
    ecx = flags.plus(ecx, edi, 4u);
    store(s, 0x20b10au, ecx + 0x16u, eax, 1u);
    eax = s.read(0x20b10du, clock);
    store(s, 0x20b112u, ecx + 0x14u, esi, 2u);
    eax = s.read(0x20b116u, eax + 8u);
    s.store(0x20b119u, ecx + 0x18u, eax);
    eax = flags.logic(none, 4u);
    flags.minus(esi, eax, 2u);
    store(s, 0x20b122u, ecx + 0x1cu, eax, 2u);
    store(s, 0x20b126u, ecx + 0x1eu, eax, 2u);
    edi = s.pop_word(0x20b12au);
    if (flags.zf) {
        s.finish(0x20b13eu, join, 4u);
        return;
    }
    edx = flags.logic(edx | 0x40000000u, 4u);
    s.store(0x20b133u, esp + 4u, edx);
    eax = esi;
    order_script(s, join);
}

inline bool group_preserves_current_order(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    if (!flags.zf)
        return false;
    s.set(0, s.read(0x20b404u, ebp + 0x16u, 1u), 1u);
    flags.logic(eax & 0xffu, 1u);
    if (flags.zf)
        return false;
    s.set(0, s.read(0x20b40bu, ebp + 0x14u, 2u), 2u);
    flags.minus(eax, 0xffffu, 2u);
    if (flags.zf)
        return false;
    esi = s.read(0x20b415u, scenario);
    edi = s.read(0x20b41bu, esi + 0x244u);
    eax = flags.product(signed_half(eax), 0x7cu);
    eax = flags.plus(eax, edi, 4u);
    if (flags.zf)
        return false;
    s.set(0, s.read(0x20b42bu, eax + 0x24u, 1u), 1u);
    s.set(0, flags.logic(eax & 1u, 1u), 1u);
    store(s, 0x20b430u, esp + 0x10u, eax, 1u);
    return !flags.zf;
}

inline bool can_reorder_squad(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    flags.logic(eax & 4u, 1u);
    if (flags.zf)
        return false;
    s.set(0, s.read(0x20b4b1u, edi + 0x2au, 2u), 2u);
    flags.minus(eax, 0xffffu, 2u);
    if (flags.zf)
        return true;
    ecx = s.read(0x20b4bbu, scenario);
    edx = s.read(0x20b4c1u, ecx + 0x244u);
    eax = flags.product(signed_half(eax), 0x7cu);
    eax = flags.plus(eax, edx, 4u);
    if (flags.zf)
        return true;
    flags.logic(s.read(0x20b4d1u, eax + 0x24u, 1u) & 1u, 1u);
    return flags.zf;
}

inline void apply_group(Frame &s, Word join);

inline void dispatch_children(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x20b444u, ebp + 4u);
    flags.minus(eax, none, 4u);
    while (!flags.zf) {
        ecx = s.read(0x20b450u, groups);
        edx = s.read(0x20b456u, ecx + 0x44u);
        edi = flags.product(flags.logic(eax & 0xffffu, 4u), 0x38u);
        s.set(1, s.read(0x20b464u, edi + edx + 0x23u, 1u), 1u);
        edi = flags.plus(edi, edx, 4u);
        flags.logic(ecx & 0xffu, 1u);
        if (!flags.zf) {
            s.push_word(0x20b46eu, 0u);
            s.push_word(0x20b470u, esi);
            s.push_word(0x20b471u, eax);
            s.push_word(0x20b472u, 0x20b477u);
            apply_group(s, 0x20b477u);
        }
        eax = s.read(0x20b477u, edi + 0xcu);
        flags.minus(eax, none, 4u);
    }
}

inline void dispatch_squads(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ebp = s.read(0x20b47fu, ebp + 8u);
    flags.minus(ebp, none, 4u);
    if (flags.zf)
        return;
    s.push_word(0x20b487u, ebx);
    do {
        edx = s.read(0x20b490u, squads);
        ecx = s.read(0x20b496u, edx + 0x44u);
        edi = flags.product(flags.logic(ebp & 0xffffu, 4u), 0x98u);
        s.set(0, s.read(0x20b4a7u, edi + ecx + 2u, 1u), 1u);
        edi = flags.plus(edi, ecx, 4u);
        if (can_reorder_squad(s)) {
            s.push_word(0x20b4d7u, 0u);
            s.push_word(0x20b4d9u, ebp);
            ebx = esi;
            s.call(0x20b4dcu, 0x20b150u, 0x20b4e1u, 8u);
        }
        ebp = signed_half(s.read(0x20b4e1u, edi + 0x74u, 2u));
        flags.minus(ebp, none, 4u);
    } while (!flags.zf);
    ebx = s.pop_word(0x20b4eau);
}

inline void apply_group(Frame &s, Word join) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    edx = s.read(0x20b3e0u, esp + 4u);
    eax = s.read(0x20b3e4u, groups);
    ecx = s.read(0x20b3e9u, eax + 0x44u);
    s.push_word(0x20b3ecu, ebp);
    ebp = flags.product(flags.logic(edx & 0xffffu, 4u), 0x38u);
    ebp = flags.plus(ebp, ecx, 4u);
    ecx = s.read(0x20b3fau, esp + 0x10u);
    flags.logic(ecx & 0xffu, 1u);
    s.push_word(0x20b400u, esi);
    s.push_word(0x20b401u, edi);
    if (!group_preserves_current_order(s)) {
        esi = s.read(0x20b43au, esp + 0x14u);
        s.push_word(0x20b43eu, ecx);
        s.push_word(0x20b43fu, 0x20b444u);
        publish_group(s, 0x20b444u);
        dispatch_children(s);
        dispatch_squads(s);
    }
    edi = s.pop_word(0x20b4ebu);
    esi = s.pop_word(0x20b4ecu);
    ebp = s.pop_word(0x20b4edu);
    s.finish(0x20b4eeu, join, 12u);
}

inline void dispatch(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(entry, ebx);
    ebx = ecx;
    ecx = flags.logic(none, 4u);
    edx = flags.logic(none, 4u);
    flags.logic(eax & 0xc0000000u, 4u);
    if (flags.zf)
        ecx = eax = flags.logic(eax & 0xffffu, 4u);
    else
        edx = eax = flags.logic(eax & 0xffffu, 4u);
    flags.logic(ebx & 0xffffu, 2u);
    if (!flags.sf) {
        s.push_word(0x27f9e5u, esi);
        esi = s.read(0x27f9e6u, scenario);
        s.push_word(0x27f9ecu, edi);
        edi = s.read(0x27f9edu, esi + 0x240u);
        eax = signed_half(ebx);
        flags.minus(eax, edi, 4u);
        edi = s.pop_word(0x27f9f8u);
        esi = s.pop_word(0x27f9f9u);
        if (flags.sf != flags.of) {
            flags.minus(ecx, none, 4u);
            if (!flags.zf) {
                s.push_word(0x27fa01u, 1u);
                s.push_word(0x27fa03u, ecx);
                s.call(0x27fa04u, 0x20b150u, 0x27fa09u, 8u);
                ebx = s.pop_word(0x27fa09u);
                s.finish(0x27fa0au, continuation);
                return;
            }
            flags.minus(edx, none, 4u);
            if (!flags.zf) {
                s.push_word(0x27fa10u, 1u);
                s.push_word(0x27fa12u, ebx);
                s.push_word(0x27fa13u, edx);
                s.push_word(0x27fa14u, 0x27fa19u);
                apply_group(s, 0x27fa19u);
            }
        }
    }
    ebx = s.pop_word(0x27fa19u);
    s.finish(0x27fa1au, continuation);
}

inline void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (r(memory, abi.gp[4], 4u) != continuation)
        throw std::runtime_error("AI order dispatcher requires the original script caller");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        dispatch(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace halo2::native_campaign_ai_group_orders_abi_tu15

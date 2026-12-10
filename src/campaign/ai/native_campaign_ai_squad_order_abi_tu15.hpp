#pragma once

#include "campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp"
#include "campaign/ai/native_tu15_ai_prop_actor_iter_init.hpp"

namespace halo2::native_campaign_ai_squad_order_abi_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace group = native_campaign_ai_group_orders_abi_tu15;

inline constexpr Word entry = 0x20b150u;
inline constexpr Word actor_state = 0x5020a8u;
inline constexpr Word actor_pool = 0x5020c8u;
inline constexpr Word tag_table = 0x4f0414u;
inline constexpr Word none = group::none;

inline void reset_linked_actors(Frame &s, Word squad_offset) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0x20b1ecu, actor_state);
    s.store(0x20b1f2u, esi + 0x80u, none);
    s.set(2, s.read(0x20b1fcu, ecx + 1u, 1u), 1u);
    flags.logic(edx & 0xffu, 1u);
    if (flags.zf) {
        edi = s.read(0x20b220u, esp + 0x18u);
    } else {
        flags.minus(s.read(0x20b203u, esp + 0x20u), none, 4u);
        if (flags.zf) {
            edi = s.read(0x20b20au, ecx + 0x14u);
            s.store(0x20b20du, esp + 0x18u, edi);
        } else {
            edx = s.read(0x20b213u, edi + 0x44u);
            edi = s.read(0x20b216u, edx + squad_offset + 0x68u);
            s.store(0x20b21au, esp + 0x18u, edi);
        }
    }
    for (;;) {
        s.set(0, s.read(0x20b224u, ecx + 1u, 1u), 1u);
        flags.logic(eax & 0xffu, 1u);
        if (flags.zf)
            break;
        flags.minus(edi, none, 4u);
        if (flags.zf)
            break;
        ecx = s.read(0x20b230u, actor_pool);
        edx = s.read(0x20b236u, ecx + 0x44u);
        eax = flags.product(flags.logic(edi & 0xffffu, 4u), 0x888u);
        eax = flags.plus(eax, edx, 4u);
        ecx = edi;
        edi = s.read(0x20b24au, eax + 0x20u);
        eax = s.read(0x20b24du, esp + 0xcu);
        s.push_word(0x20b251u, ecx);
        s.call(0x20b252u, 0x1ec820u, 0x20b257u, 4u);
        ecx = s.read(0x20b257u, actor_state);
    }
    s.store(0x20b25fu, esp + 0x18u, edi);
}

inline void publish_default_style(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x20b3a0u, 0x56aeb8u);
    esi = s.flags.plus(esi, 0x84u, 4u);
    s.store(0x20b3abu, esi, eax);
    ecx = s.read(0x20b3adu, 0x56aebcu);
    s.store(0x20b3b3u, esi + 4u, ecx);
    edx = s.read(0x20b3b6u, 0x56aec0u);
    s.store(0x20b3bcu, esi + 8u, edx);
    eax = s.read(0x20b3bfu, 0x56aec4u);
    s.store(0x20b3c4u, esi + 0xcu, eax);
    ecx = s.read(0x20b3c7u, 0x56aec8u);
    s.store(0x20b3cdu, esi + 0x10u, ecx);
}

inline void publish_order_style(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.set(0, s.read(0x20b28au, edi + 0x20u, 2u), 2u);
    flags.minus(eax, 0xffffu, 2u);
    if (flags.zf) {
        esi = flags.plus(esi, 0x84u, 4u);
        eax = none;
        constexpr std::array<Word, 5> sites{0x20b29fu, 0x20b2a1u, 0x20b2a4u, 0x20b2a7u, 0x20b309u};
        for (unsigned word = 0; word < sites.size(); ++word)
            s.store(sites[word], esi + 4u * word, eax);
        return;
    }
    flags.logic(eax & 0xffffu, 2u);
    if (flags.sf)
        return;
    ecx = s.read(0x20b2b1u, group::scenario);
    edx = s.read(0x20b2b7u, ecx + 0x150u);
    eax = group::signed_half(eax);
    flags.minus(eax, edx, 4u);
    if (flags.sf == flags.of)
        return;
    ecx = s.read(0x20b2c4u, ecx + 0x154u);
    eax = s.read(0x20b2cdu, ecx + eax * 8u + 4u);
    flags.minus(eax, none, 4u);
    if (flags.zf)
        return;
    edx = s.read(0x20b2d5u, tag_table);
    eax = flags.shift(flags.logic(eax & 0xffffu, 4u), 4u, 4u);
    eax = s.read(0x20b2e3u, eax + edx + 8u);
    eax = flags.plus(eax, 0x38u, 4u);
    ecx = s.read(0x20b2eau, eax);
    esi = flags.plus(esi, 0x84u, 4u);
    s.store(0x20b2f2u, esi, ecx);
    edx = s.read(0x20b2f4u, eax + 4u);
    s.store(0x20b2f7u, esi + 4u, edx);
    ecx = s.read(0x20b2fau, eax + 8u);
    s.store(0x20b2fdu, esi + 8u, ecx);
    edx = s.read(0x20b300u, eax + 0xcu);
    s.store(0x20b303u, esi + 0xcu, edx);
    eax = s.read(0x20b306u, eax + 0x10u);
    s.store(0x20b309u, esi + 0x10u, eax);
}

inline void apply_clump_order(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    flags.minus(s.read(0x20b30cu, edi + 0x28u, 2u), 0u, 2u);
    if (flags.zf || flags.sf != flags.of)
        return;
    eax = s.read(0x20b317u, esp + 0x20u);
    ecx = esp + 0x10u;
    ebp = flags.logic(none, 4u);
    s.push_word(0x20b322u, 0x20b327u);
    const auto *cursor = s.live_instruction_cursor();
    native_ai_prop_actor_iter_init_detail::Adapter<Frame> initializer(
        s, cursor ? cursor->position : nullptr, nullptr);
    initializer.load();
    initializer.run();
    edi = s.read(0x20b327u, esp + 0x18u);
    for (;;) {
        ecx = s.read(0x20b330u, actor_state);
        s.set(0, s.read(0x20b336u, ecx + 1u, 1u), 1u);
        flags.logic(eax & 0xffu, 1u);
        if (flags.zf)
            break;
        flags.minus(edi, none, 4u);
        if (flags.zf)
            break;
        edx = s.read(0x20b34au, actor_pool);
        esi = edi;
        edi = s.read(0x20b352u, edx + 0x44u);
        esi = flags.product(flags.logic(esi & 0xffffu, 4u), 0x888u);
        eax = s.read(0x20b361u, esi + edi + 0x7cu);
        esi = flags.plus(esi, edi, 4u);
        flags.minus(eax, none, 4u);
        edi = s.read(0x20b36au, esi + 0x20u);
        if (flags.zf)
            continue;
        flags.minus(eax, ebp, 4u);
        if (flags.zf)
            continue;
        ecx = s.read(0x20b373u, 0x50eef8u);
        edx = s.read(0x20b379u, ecx + 0x44u);
        eax = flags.logic(eax & 0xffffu, 4u) * 5u;
        eax = flags.shift(eax, 4u, 4u);
        eax = flags.plus(eax, edx, 4u);
        ecx = flags.logic(0u, 4u);
        group::store(s, 0x20b38bu, eax + 0x26u, ecx, 2u);
        s.store(0x20b38fu, eax + 0x28u, ecx);
        edx = s.read(0x20b392u, esi + 0x7cu);
        s.push_word(0x20b395u, edx);
        s.call(0x20b396u, 0x274fa0u, 0x20b39bu, 4u);
        ebp = s.read(0x20b39bu, esi + 0x7cu);
    }
}

inline bool timed_squad_already_has_order(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = flags.logic(none, 4u);
    flags.minus(s.read(0x20b17fu, esi + 0x2au, 2u), ebx, 2u);
    s.store(0x20b183u, esi + 0x2cu, edx);
    group::store(s, 0x20b186u, esi + 0x62u, ecx, 2u);
    group::store(s, 0x20b18au, esi + 0x64u, ecx, 2u);
    group::store(s, 0x20b18eu, esi + 0x60u, 0u, 1u);
    if (!flags.zf)
        return false;
    s.set(2, s.read(0x20b194u, esp + 0x24u, 1u), 1u);
    ecx = flags.logic(0u, 4u);
    s.set(1, s.read(0x20b19au, esi + 2u, 1u), 1u);
    ecx = flags.logic(ecx & 0x40u, 4u);
    ecx = flags.right(ecx, 6u, 4u, false);
    flags.minus(ecx, edx, 1u);
    return flags.zf;
}

inline void change_squad_order(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    flags.logic(ebx & 0xffffu, 2u);
    s.store(0x20b1aeu, esp + 0xcu, 0u);
    if (!flags.sf) {
        edx = s.read(0x20b1b8u, group::scenario);
        ecx = group::signed_half(ebx);
        flags.minus(ecx, s.read(0x20b1c1u, edx + 0x240u), 4u);
        if (flags.sf != flags.of) {
            ecx = flags.product(ecx, 0x7cu);
            ecx = flags.plus(ecx, s.read(0x20b1ccu, edx + 0x244u), 4u);
            s.store(0x20b1d2u, esp + 0xcu, ecx);
        }
    }
    s.set(1, s.read(0x20b1d6u, esp + 0x24u, 1u), 1u);
    flags.logic(ecx & 0xffu, 1u);
    group::store(s, 0x20b1dcu, esi + 0x2au, ebx, 2u);
    const auto force_site = flags.zf ? 0x20b1e8u : 0x20b1e2u;
    const auto old = s.read(force_site, esi + 2u, 1u);
    group::store(s, force_site, esi + 2u, flags.logic(force_site == 0x20b1e8u ? old & 0xbfu : old | 0x40u, 1u), 1u);
    reset_linked_actors(s, eax);
    edi = s.read(0x20b263u, esp + 0xcu);
    flags.logic(edi, 4u);
    if (flags.zf) {
        publish_default_style(s);
        return;
    }
    flags.logic(s.read(0x20b26fu, edi + 0x24u, 1u) & 0x10u, 1u);
    if (!flags.zf) {
        edx = s.read(0x20b275u, esp + 0x20u);
        eax = group::signed_half(ebx);
        s.push_word(0x20b27cu, edx);
        s.call(0x20b27du, 0x20c710u, 0x20b282u, 4u);
    }
    s.push_word(0x20b282u, ebp);
    eax = ebx;
    s.push_word(0x20b285u, 0x20b28au);
    group::order_script(s, 0x20b28au);
    publish_order_style(s);
    apply_clump_order(s);
}

inline void dispatch(Frame &s, Word join) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(entry, group::clock);
    edx = s.read(0x20b156u, ecx + 8u);
    esp = flags.minus(esp, 0x10u, 4u);
    s.push_word(0x20b15cu, ebp);
    ebp = s.read(0x20b15du, esp + 0x18u);
    ebp = flags.logic(ebp & 0xffffu, 4u);
    eax = flags.product(ebp, 0x98u);
    s.push_word(0x20b16fu, esi);
    s.push_word(0x20b170u, edi);
    edi = s.read(0x20b171u, group::squads);
    esi = s.read(0x20b177u, edi + 0x44u);
    esi = flags.plus(esi, eax, 4u);
    if (!timed_squad_already_has_order(s))
        change_squad_order(s);
    edi = s.pop_word(0x20b3d0u);
    esi = s.pop_word(0x20b3d1u);
    ebp = s.pop_word(0x20b3d2u);
    s.at(0x20b3d3u);
    esp = flags.plus(esp, 0x10u, 4u);
    s.finish(0x20b3d6u, join, 8u);
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (call.tail || call.target != entry || (call.instruction != 0x20b4dcu && call.instruction != 0x27fa04u) ||
        r(memory, abi.gp[4], 4u) != call.instruction + 5u)
        return false;
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        dispatch(frame, call.instruction + 5u);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}
} // namespace halo2::native_campaign_ai_squad_order_abi_tu15

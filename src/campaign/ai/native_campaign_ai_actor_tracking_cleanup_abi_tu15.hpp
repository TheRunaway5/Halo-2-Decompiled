#pragma once

#include "campaign/ai/native_campaign_ai_actor_order_reset_abi_tu15.hpp"
#include "physics/runtime/native_tu15_datum_delete_abi.hpp"

namespace halo2::native_campaign_ai_actor_tracking_cleanup_abi_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace actor_reset = native_campaign_ai_actor_order_reset_abi_tu15;
namespace group = native_campaign_ai_group_orders_abi_tu15;

inline constexpr Word entry = 0x277930u;
inline constexpr Word call_site = 0x277c2eu;
inline constexpr Word continuation = 0x277c33u;
inline constexpr Word tracking_pool = 0x52d87cu;
inline constexpr Word behavior_table = 0x47b478u;
inline constexpr Word none = group::none;
enum class Scope : std::uint8_t { CompleteOnly, RequiredBehaviorOwner };

inline Word actor_row(const SourcePhysicsContactMemory &memory, Word actor) {
    const auto pool = r(memory, actor_reset::actor_pool, 4u);
    return r(memory, pool + 0x44u, 4u) + (actor & 0xffffu) * 0x888u;
}

inline Word reset_key_offset(Word kind, Word target) {
    if (kind == 5u && target == 0x1bae40u)
        return 0x14u;
    if (kind == 10u && target == 0x1c7fd0u)
        return 0xcu;
    if (kind == 58u && target == 0x1b92b0u)
        return 0x10u;
    return 0u;
}

inline bool admits(const SourcePhysicsContactMemory &memory, Word row, Scope scope) {
    if (r(memory, row + 0x418u, 4u) != r(memory, actor_reset::assignment_none, 4u))
        return false;
    const auto tracking = r(memory, row + 0x3f4u, 4u);
    if (tracking == none)
        return false;
    const auto pool = r(memory, tracking_pool, 4u);
    const auto index = tracking & 0xffffu;
    if (!pool || r(memory, pool + 0x24u, 4u) != 0x484u || index >= r(memory, pool + 0x38u, 4u))
        return false;
    const auto rows = r(memory, pool + 0x44u, 4u);
    const auto record = rows + index * 0x484u;
    if (!rows || r(memory, record, 2u) != (tracking >> 16u) || !r(memory, record + 0xau, 2u))
        return false;

    const auto last = std::bit_cast<std::int16_t>(std::uint16_t(r(memory, row + 0x190u, 2u)));
    if (last > 3)
        return false;
    for (int slot = 0; slot <= last; ++slot) {
        const auto kind = std::bit_cast<std::int16_t>(std::uint16_t(r(memory, row + 0x90u + Word(slot) * 0x40u, 2u)));
        if (kind <= 0 || kind >= 80)
            return false;
        const auto descriptor = r(memory, behavior_table + Word(kind) * 4u, 4u);
        if (!descriptor)
            return false;
        const auto target = r(memory, descriptor + 0x34u, 4u);
        const auto key_offset = reset_key_offset(Word(kind), target);
        if (target >= 0xff000000u || (target && !key_offset && scope == Scope::CompleteOnly))
            return false;
        if (key_offset && r(memory, descriptor, 4u) != (0x20000u | Word(kind)))
            return false;
    }
    return true;
}

inline void reset_movement(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    ecx = s.read(0x200960u, actor_reset::actor_pool);
    edx = s.read(0x200966u, ecx + 0x44u);
    eax = s.flags.plus(s.flags.product(s.flags.logic(eax & 0xffffu, 4u), 0x888u), edx, 4u);
    ecx = s.flags.logic(0u, 4u);
    edx = s.flags.logic(none, 4u);
    group::store(s, 0x20097bu, eax + 0x50cu, ecx, 1u);
    s.store(0x200981u, eax + 0x5acu, edx);
    group::store(s, 0x200987u, eax + 0x5b0u, edx, 2u);
    group::store(s, 0x20098eu, eax + 0x5b4u, ecx, 2u);
    group::store(s, 0x200995u, eax + 0x5b6u, ecx, 2u);
    group::store(s, 0x20099cu, eax + 0x4acu, ecx, 2u);
    group::store(s, 0x2009a3u, eax + 0x504u, ecx, 2u);
    s.finish(0x2009aau, 0x1ea5deu);
}

// These stock descriptors reset a protected key in their own behavior slot.
inline void reset_behavior_key(Frame &s, Word entry, Word key_offset) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.set(0, s.read(entry, esp + 0xcu, 1u), 1u);
    s.flags.logic(eax & 0xffu, 1u);
    eax = s.read(entry + 6u, esp + 8u);
    if (!s.flags.zf) {
        const auto protection = s.read(entry + 0xcu, eax + key_offset + 3u, 1u);
        s.flags.logic(protection & 0x80u, 1u);
        if (s.flags.zf) {
            s.finish(entry + 0x1bu, 0x1ea654u, 12u);
            return;
        }
    }
    ecx = s.read(entry + 0x12u, actor_reset::assignment_none);
    s.store(entry + 0x18u, eax + key_offset, ecx);
    s.finish(entry + 0x1bu, 0x1ea654u, 12u);
}

inline void reset_behavior_slots(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    edi = flags.logic(0u, 4u);
    flags.minus(s.read(0x1ea60au, esi + 0x190u, 2u), edi, 2u);
    if (flags.sf != flags.of)
        return;
    do {
        eax = flags.shift(group::signed_half(edi), 6u, 4u);
        const auto kind = group::signed_half(s.read(0x1ea626u, eax + esi + 0x90u, 2u));
        ecx = kind;
        ecx = s.read(0x1ea62eu, behavior_table + ecx * 4u);
        ecx = s.read(0x1ea635u, ecx + 0x34u);
        flags.logic(ecx, 4u);
        eax += esi + 0x90u;
        if (!flags.zf) {
            edx = flags.logic(0u, 4u);
            flags.minus(edi, 4u, 2u);
            s.set(2, flags.sf == flags.of, 1u);
            s.push_word(0x1ea64cu, ebx);
            edx = flags.increment(edx, 4u, true);
            eax = flags.logic(eax & edx, 4u);
            s.push_word(0x1ea650u, eax);
            s.push_word(0x1ea651u, ebp);
            s.push_word(0x1ea652u, 0x1ea654u);
            if (const auto key_offset = reset_key_offset(kind, ecx))
                reset_behavior_key(s, ecx, key_offset);
            else
                s.required(0x1ea652u, ecx, false);
        }
        edi = flags.increment(edi, 4u, false);
        flags.minus(edi, s.read(0x1ea655u, esi + 0x190u, 2u), 2u);
    } while (flags.zf || flags.sf != flags.of);
}

inline void reset_actor_state(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x1ea580u, actor_reset::actor_pool);
    ecx = s.read(0x1ea585u, eax + 0x44u);
    s.push_word(0x1ea588u, ebp);
    ebp = s.read(0x1ea589u, esp + 8u);
    s.push_word(0x1ea58du, esi);
    esi = flags.product(flags.logic(ebp & 0xffffu, 4u), 0x888u);
    s.push_word(0x1ea59cu, edi);
    esi = flags.plus(esi, ecx, 4u);
    ecx = s.read(0x1ea59fu, actor_reset::assignment_none);
    s.push_word(0x1ea5a5u, ecx);
    s.push_word(0x1ea5a6u, ebp);
    s.push_word(0x1ea5a7u, 0x1ea5acu);
    actor_reset::clear_unassigned_actor(s, 0x1ea5acu);
    s.set(0, s.read(0x1ea5acu, esi + 0x4acu, 2u), 2u);
    const auto mode = eax & 0xffffu;
    edi = 0x8000u;
    if (mode >= 4u && mode <= 6u) {
        flags.logic(ebx & 0xffu, 1u);
        if (!flags.zf)
            flags.logic(s.read(0x1ea5ceu, esi + 0x4bau, 2u) & edi, 2u);
        if (!(ebx & 0xffu) || !flags.zf) {
            eax = ebp;
            s.push_word(0x1ea5d9u, 0x1ea5deu);
            reset_movement(s);
        }
    }
    eax = esi + 0x402u;
    ecx = 4u;
    do {
        flags.logic(ebx & 0xffu, 1u);
        if (!flags.zf)
            flags.logic(s.read(0x1ea5f4u, eax + 2u, 2u) & edi, 2u);
        if (!(ebx & 0xffu) || !flags.zf) {
            edx = s.read(0x1ea5fau, actor_reset::assignment_none);
            s.store(0x1ea600u, eax, edx);
        }
        eax = flags.plus(eax, 6u, 4u);
        ecx = flags.increment(ecx, 4u, true);
    } while (!flags.zf);
    reset_behavior_slots(s);
    edi = s.pop_word(0x1ea65eu);
    esi = s.pop_word(0x1ea65fu);
    ebp = s.pop_word(0x1ea660u);
    s.finish(0x1ea661u, 0x277958u, 4u);
}

inline void dispatch(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(entry, actor_reset::actor_pool);
    s.push_word(0x277936u, ebx);
    s.push_word(0x277937u, esi);
    esi = flags.product(flags.logic(eax & 0xffffu, 4u), 0x888u);
    s.push_word(0x277946u, edi);
    esi = flags.plus(esi, s.read(0x277947u, ecx + 0x44u), 4u);
    edi = s.read(0x27794au, esi + 0x3f4u);
    s.push_word(0x277950u, eax);
    s.set(3, 1u, 1u);
    s.push_word(0x277953u, 0x277958u);
    reset_actor_state(s);
    edx = s.read(0x277958u, tracking_pool);
    eax = flags.product(flags.logic(edi & 0xffffu, 4u), 0x484u);
    s.store(0x27796bu, esi + 0x3f4u, none);
    eax = flags.plus(eax, s.read(0x277975u, edx + 0x44u), 4u);
    const auto count = s.read(0x277978u, eax + 0xau, 2u);
    group::store(s, 0x277978u, eax + 0xau, flags.increment(count, 2u, true), 2u);
    flags.minus(s.read(0x27797cu, eax + 0xau, 2u), 0u, 2u);
    if (!flags.zf) {
        edi = s.pop_word(0x27798du);
        esi = s.pop_word(0x27798eu);
        ebx = s.pop_word(0x27798fu);
        s.finish(0x277990u, continuation);
        return;
    }
    eax = edi;
    edi = s.pop_word(0x277985u);
    esi = s.pop_word(0x277986u);
    ebx = s.pop_word(0x277987u);
    s.at(0x277988u);
    const auto final_sp = esp + 4u;
    native_datum_delete_detail::run_source_abi(s);
    if (esp != final_sp)
        throw std::runtime_error("Native actor tracking release lost the original return frame");
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {},
    Scope scope = Scope::CompleteOnly) {
    if (call.tail || call.target != entry || call.instruction != call_site || (abi.eflags & 0x400u) ||
        abi.gp[0] == none || abi.gp[7] != none || r(memory, abi.gp[4], 4u) != continuation ||
        !admits(memory, actor_row(memory, abi.gp[0]), scope))
        return false;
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
    return true;
}

// Opt into the verified tracking release from the earlier actor reset.
// CompleteOnly admission still holds for every other actor-reset arm.
inline bool try_run_actor_reset(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    if (actor_reset::try_run(memory, call, abi, fp, services, observe))
        return true;
    if (call.tail || call.target != actor_reset::entry || call.instruction != actor_reset::call_site ||
        (abi.eflags & 0x400u) || abi.gp[1] == none || r(memory, abi.gp[4], 4u) != actor_reset::continuation)
        return false;
    const auto row = actor_row(memory, abi.gp[1]);
    if (r(memory, row + 0x3f8u, 4u) == none || !admits(memory, row, Scope::CompleteOnly))
        return false;
    const auto order = abi.gp[0];
    if (order && (r(memory, order + 0x24u, 4u) & 0x100u) && r(memory, row + 0x18u, 4u) != none &&
        r(memory, row + 0x26cu, 4u) != none && r(memory, row + 0x858u, 4u) == none)
        return false;
    auto scoped = services;
    scoped.required_owner = [&](auto &child_memory, const auto &child_call, auto &child, const auto &child_observe) {
        if (!try_run(child_memory, child_call, child, fp, services, child_observe))
            throw std::runtime_error("Source actor tracking cleanup changed after native admission");
    };
    return actor_reset::try_run(memory, call, abi, fp, scoped, observe, actor_reset::Scope::RequiredOwners);
}

} // namespace halo2::native_campaign_ai_actor_tracking_cleanup_abi_tu15

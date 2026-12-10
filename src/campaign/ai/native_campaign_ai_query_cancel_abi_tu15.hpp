#pragma once

#include "campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp"
#include "halo2/native_campaign_ai_query_scheduler_tu15.hpp"
#include "physics/runtime/native_tu15_datum_delete_abi.hpp"

namespace halo2::native_campaign_ai_query_cancel_abi_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace group = native_campaign_ai_group_orders_abi_tu15;

inline constexpr Word entry = 0x278310u;
inline constexpr Word reset_site = 0x1ea652u;
inline constexpr Word behavior_table = 0x47b478u;
inline constexpr Word actor_pool = 0x5020c8u;
inline constexpr Word query_pool = 0x50eefcu;
inline constexpr Word none = group::none;
enum class Scope : std::uint8_t { CompleteOnly, RequiredCancellation, ObserveResetBoundary };

inline void find_query_slot(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    const auto actor = ecx;
    eax = s.read(0x2786d0u, actor_pool);
    edx = s.read(0x2786d5u, eax + 0x44u);
    ecx = flags.product(flags.logic(ecx & 0xffffu, 4u), 0x888u);
    s.push_word(0x2786e4u, ebx);
    s.push_word(0x2786e5u, edi);
    edi = flags.logic(none, 4u);
    ecx = flags.plus(ecx, edx, 4u);
    const auto found = native_campaign_ai_query_find_slot_tu15(s.memory, actor, esi);
    if (found >= 0) {
        eax = Word(found);
        edx = eax * 3u + 0x66u;
        flags.minus(esi, esi, 4u);
    } else {
        const auto last = s.read(0x2786f6u, ecx + 0x194u + 3u * 12u, 2u);
        edx = last == 0xffffu ? 3u : 3u * 3u + 0x66u;
        eax = 0xffffu;
        flags.minus(4u, 4u, 2u);
    }
    edi = s.pop_word(0x278713u);
    ebx = s.pop_word(0x278714u);
    s.finish(0x278715u, 0x278bf4u);
}

inline void retire_actor_slot(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0x278bb0u, eax);
    flags.minus(ecx, none, 4u);
    if (flags.zf)
        return;
    flags.minus(s.read(0x278bb7u, eax + 4u, 2u), 0u, 2u);
    if (!flags.zf)
        return;
    edx = s.read(0x278bbeu, ebp + 0x38u);
    eax = flags.logic(ecx & 0xffffu, 4u);
    flags.minus(eax, edx, 4u);
    if (flags.sf == flags.of)
        return;
    edi = s.read(0x278bccu, ebp + 0x24u);
    esi = s.read(0x278bcfu, ebp + 0x44u);
    edi = flags.product(edi, eax);
    s.set(0, s.read(0x278bd5u, edi + esi, 2u), 2u);
    edi = flags.plus(edi, esi, 4u);
    flags.logic(eax & 0xffffu, 2u);
    if (flags.zf)
        return;
    edx = flags.right(ecx, 16u, 4u, true);
    eax = group::signed_half(eax);
    flags.minus(eax, edx, 4u);
    if (!flags.zf)
        return;
    esi = s.read(0x278becu, ebx + 0x10u);
    s.push_word(0x278befu, 0x278bf4u);
    find_query_slot(s);
    flags.minus(eax, 0xffffu, 2u);
    if (flags.zf)
        return;
    eax = group::signed_half(eax);
    ecx = eax * 3u;
    edx = flags.logic(none, 4u);
    ecx = edi + ecx * 4u;
    eax = eax * 3u + 0x66u;
    group::store(s, 0x278c0au, ecx + 0x194u, edx, 2u);
    s.store(0x278c11u, edi + eax * 4u, edx);
    group::store(s, 0x278c14u, ecx + 0x196u, edx, 2u);
}

inline void retire_query(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x278b50u, ebx + 0x10u);
    ecx = s.read(0x278b53u, query_pool);
    eax = flags.product(flags.logic(eax & 0xffffu, 4u), 0xbcu);
    esp = flags.minus(esp, 8u, 4u);
    s.push_word(0x278b67u, edi);
    edi = s.read(0x278b68u, ecx + 0x44u);
    ecx = group::signed_half(s.read(0x278b6bu, ebx + 0x18u, 2u));
    eax = flags.plus(eax, edi, 4u);
    edx = ecx * 3u;
    s.store(0x278b74u, eax + edx * 4u + 4u, none);
    ecx = group::signed_half(s.read(0x278b7cu, ebx + 0x18u, 2u)) * 3u;
    group::store(s, 0x278b83u, eax + ecx * 4u + 8u, 1u, 2u);
    const auto count = s.read(0x278b8au, eax + 0x7cu, 2u);
    group::store(s, 0x278b8au, eax + 0x7cu, flags.increment(count, 2u, true), 2u);
    s.set(1, s.read(0x278b8eu, eax + 0x7cu, 2u), 2u);
    if (!flags.zf) {
        edi = s.pop_word(0x278c49u);
        esp = flags.plus(esp, 8u, 4u);
        s.finish(0x278c4du, 0x27834fu);
        return;
    }
    s.push_word(0x278b98u, ebp);
    ebp = s.read(0x278b99u, actor_pool);
    eax = flags.plus(eax, 4u, 4u);
    s.push_word(0x278ba2u, esi);
    s.store(0x278ba3u, esp + 0xcu, eax);
    s.store(0x278ba7u, esp + 0x10u, 10u);
    do {
        retire_actor_slot(s);
        eax = s.read(0x278c1bu, esp + 0xcu);
        ecx = s.read(0x278c1fu, esp + 0x10u);
        eax = flags.plus(eax, 0xcu, 4u);
        ecx = flags.increment(ecx, 4u, true);
        s.store(0x278c27u, esp + 0xcu, eax);
        s.store(0x278c2bu, esp + 0x10u, ecx);
    } while (!flags.zf);
    eax = s.read(0x278c35u, ebx + 0x10u);
    edx = s.read(0x278c38u, query_pool);
    esi = s.pop_word(0x278c3eu);
    ebp = s.pop_word(0x278c3fu);
    edi = s.pop_word(0x278c40u);
    esp = flags.plus(esp, 8u, 4u);
    if (r(s.memory, esp, 4u) != 0x27834fu)
        throw std::runtime_error("Native query cancellation lost its retirement return word");
    s.at(0x278c44u);
    native_datum_delete_detail::run_source_abi(s);
}

inline void dispatch(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(entry, query_pool);
    edx = s.read(0x278316u, ecx + 0x44u);
    s.push_word(0x278319u, ebx);
    ebx = s.read(0x27831au, esp + 0xcu);
    eax = s.read(0x27831eu, ebx + 0x10u);
    eax = flags.product(flags.logic(eax & 0xffffu, 4u), 0xbcu);
    eax = flags.plus(eax, edx, 4u);
    if (!flags.zf) {
        edx = group::signed_half(s.read(0x278330u, ebx, 2u));
        ecx = s.read(0x278333u, behavior_table + edx * 4u);
        ecx = s.read(0x27833au, ecx + 0x50u);
        flags.logic(ecx, 4u);
        if (!flags.zf) {
            s.push_word(0x278341u, eax);
            eax = s.read(0x278342u, esp + 0xcu);
            s.push_word(0x278346u, ebx);
            s.push_word(0x278347u, eax);
            s.call(0x278348u, ecx, 0x27834au, 12u);
        }
        s.push_word(0x27834au, 0x27834fu);
        retire_query(s);
    }
    ebx = s.pop_word(0x27834fu);
    s.finish(0x278350u, continuation, 8u);
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {},
    Scope scope = Scope::CompleteOnly) {
    const auto site = call.instruction;
    const auto join = site == reset_site ? 0x1ea654u : site + 5u;
    if (call.tail || call.target != entry || (abi.eflags & 0x400u) ||
        (site != 0x2782fcu && site != 0x27859cu && (site != reset_site || scope != Scope::ObserveResetBoundary)) ||
        r(memory, abi.gp[4], 4u) != join)
        return false;
    const auto slot = r(memory, abi.gp[4] + 8u, 4u);
    const auto pool = r(memory, query_pool, 4u);
    if (!slot || !pool || r(memory, pool + 0x24u, 4u) != 0xbcu)
        return false;
    const auto datum = r(memory, slot + 0x10u, 4u);
    const auto rows = r(memory, pool + 0x44u, 4u);
    const auto index = datum & 0xffffu;
    if (datum == none || !rows || index >= r(memory, pool + 0x38u, 4u) ||
        r(memory, rows + index * 0xbcu, 2u) != (datum >> 16u) || r(memory, slot + 0x18u, 2u) >= 10u)
        return false;
    const auto kind = r(memory, slot, 2u);
    if (kind >= 0x83u)
        return false;
    const auto descriptor = r(memory, behavior_table + kind * 4u, 4u);
    if (!descriptor)
        return false;
    if (site != reset_site) {
        const auto update = site == 0x2782fcu ? 0x2781c0u : 0x278460u;
        const auto descriptor_kind = site == 0x2782fcu ? 2u : 1u;
        if (r(memory, descriptor + 2u, 2u) != descriptor_kind || r(memory, descriptor + 0x18u, 4u) != update ||
            r(memory, descriptor + 0x1cu, 4u) != entry)
            return false;
    }
    if (r(memory, descriptor + 0x50u, 4u) != 0u && scope != Scope::RequiredCancellation)
        return false;
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        dispatch(frame, join);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}

} // namespace halo2::native_campaign_ai_query_cancel_abi_tu15

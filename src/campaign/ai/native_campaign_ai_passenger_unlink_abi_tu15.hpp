#pragma once

#include "campaign/native_campaign_bsp_trigger_named_point_tu15.hpp"
#include "campaign/ai/native_campaign_ai_vehicle_detach_policy_abi_tu15.hpp"
#include "gameplay/objects/native_tu15_object_placement.hpp"
#include "physics/runtime/native_tu15_object_type_events.hpp"
#include "physics/runtime/native_tu15_root_flag.hpp"

namespace halo2::native_campaign_ai_passenger_unlink_abi_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace detach = native_campaign_ai_vehicle_detach_policy_abi_tu15;
namespace action = native_campaign_ai_vehicle_exit_action_abi_tu15;
namespace group = native_campaign_ai_group_orders_abi_tu15;

inline constexpr Word entry = 0xbbac0u;
inline constexpr Word call_site = 0xecf2eu;
inline constexpr Word continuation = 0xecf33u;
inline constexpr Word none = group::none;

inline bool admits_vehicle_type_events(const SourcePhysicsContactMemory &memory) {
    if (r(memory, 0x474b94u, 4u) != 0x4740a0u)
        return false;
    constexpr std::array<Word, 3> chain{0x473e48u, 0x473f10u, 0x4740a0u};
    for (unsigned i = 0; i < chain.size(); ++i)
        if (r(memory, 0x474124u + 4u * i, 4u) != chain[i] || r(memory, chain[i] + 0x68u, 4u))
            return false;
    return r(memory, 0x474130u, 4u) == 0u;
}

inline bool admits(const SourcePhysicsContactMemory &memory, Word unit) {
    if (unit == none)
        return false;
    const auto body = action::unit_body(memory, unit);
    if (!body || r(memory, body + 0xaau, 1u) != 1u || r(memory, body + 0x1fcu, 2u) != 0xffffu)
        return false;
    const auto parent = r(memory, body + 0x14u, 4u);
    if (parent == none || parent == unit || r(memory, body + 0x250u, 4u) != parent)
        return false;
    const auto parent_body = action::unit_body(memory, parent);
    const auto headers = r(memory, r(memory, action::object_pool, 4u) + 0x44u, 4u);
    if (!parent_body || r(memory, parent_body + 0x14u, 4u) != none ||
        (r(memory, headers + action::header_offset(parent) + 2u, 1u) & 0x40u) ||
        !r(memory, parent_body + 0x116u, 2u) || r(memory, body + 0x18u, 1u) != 0u)
        return false;
    const auto first = r(memory, parent_body + 0x10u, 4u);
    if (first == none)
        return false;
    if (first != unit) {
        const auto previous = action::unit_body(memory, first);
        if (!previous || r(memory, previous + 0x14u, 4u) != parent || r(memory, previous + 0xcu, 4u) != unit)
            return false;
    }
    return admits_vehicle_type_events(memory);
}

inline void root_flag(Frame &s) {
    const auto *cursor = s.live_instruction_cursor();
    native_root_flag_detail::RootFlag<Frame> owner(s, cursor ? cursor->position : nullptr, nullptr);
    owner.load();
    owner.run();
}

inline void remove_child_link(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    flags.minus(s.read(0xc0680u, edx), none, 4u);
    if (flags.zf) {
        s.finish(0xc06bbu, 0xbb8f5u);
        return;
    }
    eax = s.read(0xc0685u, action::object_pool);
    s.push_word(0xc068au, esi);
    esi = s.read(0xc068bu, eax + 0x44u);
    for (;;) {
        ecx = s.read(0xc0690u, edx);
        eax = flags.logic(ecx & 0xffffu, 4u);
        flags.minus(ecx, edi, 4u);
        eax = s.read(0xc069eu, esi + eax * 12u + 8u);
        if (flags.zf) {
            ecx = s.read(0xc06aeu, eax + 0xcu);
            s.store(0xc06b1u, edx, ecx);
            s.store(0xc06b3u, eax + 0xcu, none);
            esi = s.pop_word(0xc06bau);
            s.finish(0xc06bbu, 0xbb8f5u);
            return;
        }
        edx = eax + 0xcu;
        flags.minus(s.read(0xc06a7u, edx), none, 4u);
        if (flags.zf) {
            esi = s.pop_word(0xc06acu);
            s.finish(0xc06adu, 0xbb8f5u);
            return;
        }
    }
}

inline void unlink_child(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0xbb8c0u, ebx);
    s.push_word(0xbb8c1u, esi);
    s.push_word(0xbb8c2u, edi);
    edi = eax;
    eax = s.read(0xbb8c5u, action::object_pool);
    ecx = s.read(0xbb8cau, eax + 0x44u);
    eax = flags.logic(edi & 0xffffu, 4u);
    edx = eax * 3u;
    ebx = s.read(0xbb8d7u, ecx + edx * 4u + 8u);
    eax = s.read(0xbb8dbu, ebx + 0x14u);
    esi = ecx + edx * 4u;
    eax = flags.logic(eax & 0xffffu, 4u) * 3u;
    edx = s.read(0xbb8e9u, ecx + eax * 4u + 8u);
    edx = flags.plus(edx, 0x10u, 4u);
    s.push_word(0xbb8f0u, 0xbb8f5u);
    remove_child_link(s);
    const auto header = s.read(0xbb8f5u, esi + 2u, 1u);
    group::store(s, 0xbb8f5u, esi + 2u, flags.logic(header & 0x7fu, 1u), 1u);
    edi = s.pop_word(0xbb8f9u);
    eax = none;
    esi = s.pop_word(0xbb8ffu);
    s.store(0xbb900u, ebx + 0x14u, eax);
    group::store(s, 0xbb903u, ebx + 0x18u, eax, 1u);
    ebx = s.pop_word(0xbb906u);
    s.finish(0xbb907u, 0xbbb3eu);
}

inline __m128 subtract_scalar(__m128 left, __m128 right) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("subss %1,%0" : "+x"(left) : "x"(right));
    return left;
#else
    return _mm_sub_ss(left, right);
#endif
}

inline void placement_type_events(Frame &s) {
    auto route = [](Frame &, Word, Word) {
        throw std::runtime_error("Passenger placement selected a different object type event");
    };
    const auto *cursor = s.live_instruction_cursor();
    native_object_type_events_detail::Events<Frame, decltype(route)> events(
        s, cursor ? cursor->position : nullptr, nullptr, route);
    events.load();
    events.run();
}

inline void place_child(Frame &s) {
    auto route = [](Frame &s, Word target, Word site) {
        if (site == 0xb9637u && target == 0x10e340u)
            placement_type_events(s);
        else
            s.required(site, target, false);
    };
    const auto *cursor = s.live_instruction_cursor();
    native_object_placement_detail::Adapter<Frame, decltype(route)> owner(
        s, cursor ? cursor->position : nullptr, nullptr, route);
    owner.load();
    owner.run();
}

inline void rebuild_detached_transform(Frame &s) {
    using native_tu15_leaves::low_bits;
    using native_tu15_leaves::ordered_mul_ss;
    using native_campaign_bsp_trigger_named_point_tu15::compose_parent_pose;
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    auto &x = s.xmm;
    esp = flags.minus(esp, 0x9cu, 4u);
    s.push_word(0xbb916u, edi);
    x[0] = _mm_setzero_ps();
    ecx = s.read(0xbb91au, action::object_pool);
    edx = s.read(0xbb920u, ecx + 0x44u);
    x[1] = s.scalar(0xbb923u, 0x46a0d0u);
    eax = flags.logic(esi & 0xffffu, 4u) * 3u;
    ecx = s.read(0xbb935u, edx + eax * 4u + 8u);
    constexpr std::array<Word, 4> one_sites{0xbb939u, 0xbb93fu, 0xbb945u, 0xbb94bu};
    constexpr std::array<Word, 4> one_offsets{0x38u, 0x3cu, 0x4cu, 0x5cu};
    for (unsigned i = 0; i < one_sites.size(); ++i)
        s.store(one_sites[i], esp + one_offsets[i], low_bits(x[1]));
    constexpr std::array<Word, 6> zero_sites{0xbb951u, 0xbb957u, 0xbb95du, 0xbb963u, 0xbb969u, 0xbb96fu};
    constexpr std::array<Word, 6> zero_offsets{0x40u, 0x44u, 0x48u, 0x50u, 0x54u, 0x58u};
    for (unsigned i = 0; i < zero_sites.size(); ++i)
        s.store(zero_sites[i], esp + zero_offsets[i], low_bits(x[0]));
    eax = ecx + 0x64u;
    edx = s.read(0xbb978u, eax);
    s.store(0xbb97au, esp + 0x60u, edx);
    edx = s.read(0xbb97eu, eax + 4u);
    s.store(0xbb981u, esp + 0x64u, edx);
    eax = s.read(0xbb985u, eax + 8u);
    s.store(0xbb988u, esp + 0x68u, eax);
    s.store(0xbb98cu, esp + 4u, low_bits(x[1]));
    eax = ecx + 0x7cu;
    ecx = flags.plus(ecx, 0x70u, 4u);
    edx = ecx;
    edi = s.read(0xbb99au, edx);
    s.store(0xbb99cu, esp + 8u, edi);
    edi = s.read(0xbb9a0u, edx + 4u);
    s.store(0xbb9a3u, esp + 0xcu, edi);
    edx = s.read(0xbb9a7u, edx + 8u);
    s.store(0xbb9aau, esp + 0x10u, edx);
    x[1] = s.scalar(0xbb9aeu, eax);
    x[1] = ordered_mul_ss(x[1], s.scalar(0xbb9b2u, ecx + 4u));
    x[2] = s.scalar(0xbb9b7u, eax + 4u);
    x[2] = ordered_mul_ss(x[2], s.scalar(0xbb9bcu, ecx));
    x[3] = s.scalar(0xbb9c0u, eax);
    x[3] = ordered_mul_ss(x[3], s.scalar(0xbb9c4u, ecx + 8u));
    x[4] = s.scalar(0xbb9c9u, eax + 8u);
    x[4] = ordered_mul_ss(x[4], s.scalar(0xbb9ceu, ecx + 4u));
    x[1] = subtract_scalar(x[1], x[2]);
    x[2] = s.scalar(0xbb9d7u, eax + 8u);
    x[2] = ordered_mul_ss(x[2], s.scalar(0xbb9dcu, ecx));
    x[2] = subtract_scalar(x[2], x[3]);
    x[3] = s.scalar(0xbb9e4u, eax + 4u);
    x[3] = ordered_mul_ss(x[3], s.scalar(0xbb9e9u, ecx + 8u));
    s.store(0xbb9eeu, esp + 0x18u, low_bits(x[2]));
    s.store(0xbb9f4u, esp + 0x1cu, low_bits(x[1]));
    x[3] = subtract_scalar(x[3], x[4]);
    s.store(0xbb9feu, esp + 0x14u, low_bits(x[3]));
    ecx = s.read(0xbba04u, eax);
    s.store(0xbba06u, esp + 0x20u, ecx);
    edx = s.read(0xbba0au, eax + 4u);
    s.store(0xbba0du, esp + 0x24u, edx);
    eax = s.read(0xbba11u, eax + 8u);
    ecx = esp + 0x6cu;
    s.push_word(0xbba18u, ecx);
    ecx = s.read(0xbba19u, esp + 0xa8u);
    edx = esp + 0x3cu;
    s.store(0xbba24u, esp + 0x2cu, eax);
    s.store(0xbba28u, esp + 0x30u, low_bits(x[0]));
    s.store(0xbba2eu, esp + 0x34u, low_bits(x[0]));
    s.store(0xbba34u, esp + 0x38u, low_bits(x[0]));
    s.push_word(0xbba3au, 0xbba3fu);
    compose_parent_pose(s);
    edx = esp + 0x6cu;
    s.push_word(0xbba43u, edx);
    edx = esp + 8u;
    ecx = esp + 0x70u;
    s.push_word(0xbba4cu, 0xbba51u);
    compose_parent_pose(s);
    s.push_word(0xbba51u, 0u);
    s.push_word(0xbba53u, 0u);
    s.push_word(0xbba55u, esi);
    edx = esp + 0x94u;
    ecx = esp + 0x7cu;
    eax = esp + 0xa0u;
    s.push_word(0xbba68u, 0xbba6du);
    place_child(s);
    edi = s.pop_word(0xbba6du);
    esp = flags.plus(esp, 0x9cu, 4u);
    s.finish(0xbba74u, 0xbbb46u, 4u);
}

inline void passenger_unlink_prefix(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    esp = flags.minus(esp, 8u, 4u);
    s.push_word(0xbbac3u, ebp);
    s.push_word(0xbbac4u, esi);
    esi = s.read(0xbbac5u, action::object_pool);
    edx = s.read(0xbbacbu, esi + 0x44u);
    eax = flags.logic(ebx & 0xffffu, 4u);
    s.push_word(0xbbad5u, edi);
    edi = flags.shift(eax * 3u, 2u, 4u);
    ebp = s.read(0xbbadcu, edx + edi + 8u);
    eax = s.read(0xbbae0u, ebp + 0x14u);
    ecx = flags.logic(eax & 0xffffu, 4u) * 3u;
    edx = s.read(0xbbaeeu, edx + ecx * 4u + 8u);
    s.store(0xbbaf2u, esp + 0x10u, edx);
    s.push_word(0xbbaf6u, 0xbbafbu);
    root_flag(s);
    edx = s.read(0xbbafbu, esi + 0x44u);
    s.set(1, eax, 1u);
    eax = s.read(0xbbb00u, ebp + 0x14u);
    eax = flags.logic(eax & 0xffffu, 4u) * 3u;
    eax = s.read(0xbbb0bu, edx + eax * 4u + 8u);
    edx = native_campaign_ai_seated_weapon_reset_abi_tu15::signed_byte(s.read(0xbbb0fu, ebp + 0x18u, 1u));
    esi = group::signed_half(s.read(0xbbb13u, eax + 0x116u, 2u));
    edx = flags.plus(flags.product(edx, 0x34u), eax, 4u);
    esi = flags.plus(esi, edx, 4u);
    flags.logic(ecx & 0xffu, 1u);
    group::store(s, 0xbbb23u, esp + 0xfu, ecx, 1u);
    if (!flags.zf)
        throw std::runtime_error("Passenger unlink entered rooted object detachment");
    eax = ebx;
    s.push_word(0xbbb39u, 0xbbb3eu);
    unlink_child(s);
    s.push_word(0xbbb3eu, esi);
    esi = ebx;
    s.push_word(0xbbb41u, 0xbbb46u);
    rebuild_detached_transform(s);
    throw std::runtime_error("Passenger unlink requires the object activation continuation at BBB46");
}

inline bool try_run_to_placement(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    if (call.tail || call.instruction != call_site || call.target != entry || (abi.eflags & 0x400u) ||
        r(memory, abi.gp[4], 4u) != continuation || !admits(memory, abi.gp[3]))
        return false;
    detach::run_original_frame(memory, abi, fp, services, observe, passenger_unlink_prefix);
    return true;
}

} // namespace halo2::native_campaign_ai_passenger_unlink_abi_tu15

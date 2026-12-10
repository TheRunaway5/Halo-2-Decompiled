#pragma once

#include "campaign/ai/native_campaign_ai_seated_weapon_reset_abi_tu15.hpp"
#include "gameplay/animation/native_tu15_animation_mode_resolve.hpp"
#include "gameplay/animation/native_tu15_animation_names.hpp"
#include "gameplay/units/native_tu15_animation_change.hpp"
#include "gameplay/units/native_tu15_animation_wildcard.hpp"
#include "gameplay/weapons/native_tu15_weapon_animation_selection.hpp"
#include "physics/runtime/native_tu15_record_search.hpp"

namespace halo2::native_campaign_ai_seated_animation_abi_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace action = native_campaign_ai_vehicle_exit_action_abi_tu15;
namespace weapon_reset = native_campaign_ai_seated_weapon_reset_abi_tu15;
namespace group = native_campaign_ai_group_orders_abi_tu15;
namespace actor_reset = native_campaign_ai_actor_order_reset_abi_tu15;
namespace tracking = native_campaign_ai_actor_tracking_cleanup_abi_tu15;

inline constexpr Word entry = 0x111b10u;
inline constexpr Word call_site = 0xed0cfu;
inline constexpr Word continuation = 0xed0d4u;
inline constexpr Word name = 0x0400004au;
inline constexpr Word unset = 0x07000101u;
inline constexpr Word none = group::none;

inline bool has_empty_mode_graph(const SourcePhysicsContactMemory &memory, Word manager) {
    if (r(memory, manager, 4u) != none || r(memory, manager + 0x70u, 4u) != none ||
        r(memory, manager + 0x74u, 4u) != none || r(memory, manager + 0x78u, 4u) != none)
        return false;
    const auto current = r(memory, manager + 0x7cu, 4u);
    if (current != none && current != name)
        return false;
    const auto graph_id = r(memory, manager + 0x68u, 4u);
    const auto tags = r(memory, 0x4f0414u, 4u);
    if (graph_id == none || !tags)
        return false;
    const auto entry = tags + (graph_id & 0xffffu) * 16u;
    if (r(memory, entry, 4u) != 0x6a6d6164u || r(memory, entry + 4u, 4u) != graph_id)
        return false;
    const auto graph = r(memory, entry + 8u, 4u);
    return graph && !r(memory, graph + 0x34u, 4u) && !r(memory, graph + 0x4cu, 4u) &&
           !r(memory, graph + 0x54u, 4u);
}

inline bool has_empty_unit_graph(const SourcePhysicsContactMemory &memory, Word body) {
    const auto manager_offset = group::signed_half(r(memory, body + 0x12au, 2u));
    return manager_offset != none && r(memory, body + 0x33eu, 2u) != 0xffffu &&
           has_empty_mode_graph(memory, body + manager_offset);
}

inline void search_empty_records(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    const auto caller_stack = esp;
    const auto join = r(s.memory, esp, 4u);
    s.push_word(0x1e5810u, ebx);
    s.push_word(0x1e5811u, ebp);
    const auto table = s.read(0x1e5812u, caller_stack + 4u);
    s.push_word(0x1e5816u, esi);
    const auto count = s.read(0x1e5817u, table);
    s.push_word(0x1e581du, edi);
    if (count)
        throw std::runtime_error("Seated animation requires an empty native record lookup");
    const auto result = native_record_search_detail::search(s.memory, table, count, caller_stack, s.observe);
    eax = result.result;
    s.flags.minus(result.low, result.high, 4u);
    edi = s.pop_word(0x1e586cu);
    esi = s.pop_word(0x1e586du);
    ebp = s.pop_word(0x1e586eu);
    ebx = s.pop_word(0x1e586fu);
    s.finish(0x1e5870u, join, 12u);
}

inline void no_manager_child(Frame &) {
    throw std::runtime_error("Seated animation reached an unqualified populated graph owner");
}

inline void animation_names(Frame &s) {
    auto lookup = search_empty_records;
    const auto *cursor = s.live_instruction_cursor();
    native_animation_names_detail::Adapter<Frame, decltype(lookup)> owner(
        s, cursor ? cursor->position : nullptr, nullptr, lookup);
    owner.load();
    owner.run();
}

inline void next_wildcard(Frame &s) {
    auto lookup = search_empty_records;
    auto symbol = [](Frame &, Word) -> Word {
        throw std::runtime_error("Seated animation reached an unqualified populated wildcard record");
    };
    const auto *cursor = s.live_instruction_cursor();
    native_animation_wildcard_detail::AnimationWildcard<Frame, decltype(lookup), decltype(symbol)> owner(
        s, cursor ? cursor->position : nullptr, nullptr, lookup, symbol);
    owner.load();
    owner.run();
}

inline void select_animation(Frame &s) {
    auto identify = next_wildcard;
    auto lookup = search_empty_records;
    auto missing = no_manager_child;
    native_weapon_animation_selection::Frame<Frame, true> owner(s, nullptr);
    owner.select(identify, lookup, missing, missing);
}

inline void find_empty_overlay(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    const auto join = r(s.memory, esp, 4u);
    s.push_word(0x1e33d0u, esi);
    s.push_word(0x1e33d1u, 0x14u);
    s.push_word(0x1e33d3u, eax);
    ecx = s.flags.plus(ecx, 0x34u, 4u);
    s.push_word(0x1e33d7u, ecx);
    esi = s.flags.logic(0u, 4u);
    s.push_word(0x1e33dau, 0x1e33dfu);
    search_empty_records(s);
    s.flags.logic(eax, 4u);
    eax = esi;
    esi = s.pop_word(0x1e340du);
    s.finish(0x1e340eu, join, 8u);
}

inline void resolve_animation_mode(Frame &s) {
    auto overlay = [](Frame &s, Word target, Word) {
        if (target != 0x1e33d0u)
            throw std::runtime_error("Seated animation selected another overlay owner");
        find_empty_overlay(s);
    };
    auto direct = [](Frame &s, Word target) {
        switch (target) {
            case 0x1d45a0u: animation_names(s); break;
            case 0x1e3420u: select_animation(s); break;
            case 0x1e5810u: search_empty_records(s); break;
            default: no_manager_child(s);
        }
    };
    const auto *cursor = s.live_instruction_cursor();
    native_animation_mode_resolve_detail::Adapter<Frame, decltype(overlay), decltype(direct)> owner(
        s, cursor ? cursor->position : nullptr, nullptr, overlay, direct);
    owner.load();
    owner.run();
}

inline void manager_animation_request(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    esp = flags.minus(esp, 0x38u, 4u);
    edx = s.read(0x1d5323u, esp + 0x40u);
    s.push_word(0x1d5327u, ebx);
    s.push_word(0x1d5328u, ebp);
    ebp = s.read(0x1d5329u, esp + 0x4cu);
    s.push_word(0x1d532du, esi);
    esi = eax;
    eax = s.read(0x1d5330u, esp + 0x48u);
    s.push_word(0x1d5334u, edi);
    edi = ecx;
    ecx = flags.logic(none, 4u);
    s.store(0x1d533au, esp + 0x28u, eax);
    eax = s.read(0x1d533eu, edi);
    flags.minus(eax, ecx, 4u);
    group::store(s, 0x1d5342u, esp + 0x54u, 0u, 1u);
    group::store(s, 0x1d5347u, esp + 0x18u, ecx, 2u);
    group::store(s, 0x1d534cu, esp + 0x1au, ecx, 2u);
    s.store(0x1d5351u, esp + 0x2cu, edx);
    s.store(0x1d5355u, esp + 0x30u, ebp);
    s.store(0x1d5359u, esp + 0x34u, esi);
    group::store(s, 0x1d535du, esp + 0x13u, 1u, 1u);
    if (!flags.zf)
        throw std::runtime_error("Seated animation selected a live animation manager channel");
    ebx = s.read(0x1d5394u, esp + 0x58u);
    flags.logic(ebx & 0x10u, 1u);
    if (!flags.zf)
        no_manager_child(s);
    ecx = s.read(0x1d53a4u, esp + 0x50u);
    edx = s.read(0x1d53a8u, esp + 0x4cu);
    const auto state = s.read(0x1d53acu, edi + 0x6eu, 1u);
    group::store(s, 0x1d53acu, edi + 0x6eu, flags.logic(state & 0xfeu, 1u), 1u);
    eax = esp + 0x18u;
    s.push_word(0x1d53b4u, eax);
    s.push_word(0x1d53b5u, ebx);
    s.push_word(0x1d53b6u, esi);
    s.push_word(0x1d53b7u, ebp);
    s.push_word(0x1d53b8u, ecx);
    s.push_word(0x1d53b9u, edx);
    ecx = esp + 0x50u;
    edx = esp + 0x40u;
    eax = edi;
    s.push_word(0x1d53c4u, 0x1d53c9u);
    resolve_animation_mode(s);
    flags.logic(eax & 0xffu, 1u);
    ebp = s.read(0x1d53cbu, esp + 0x34u);
    if (!flags.zf)
        no_manager_child(s);
    flags.logic(ebx & 4u, 1u);
    if (!flags.zf)
        no_manager_child(s);
    s.set(0, s.read(0x1d576cu, esp + 0x54u, 1u), 1u);
    edi = s.pop_word(0x1d5770u);
    esi = s.pop_word(0x1d5771u);
    ebp = s.pop_word(0x1d5772u);
    ebx = s.pop_word(0x1d5773u);
    esp = flags.plus(esp, 0x38u, 4u);
    s.finish(0x1d5777u, 0x111bceu, 20u);
}

inline void animation_change(Frame &s) {
    auto decide = manager_animation_request;
    auto missing = no_manager_child;
    const auto *cursor = s.live_instruction_cursor();
    native_animation_change_detail::Adapter<Frame, decltype(decide), decltype(missing), decltype(missing),
        decltype(missing), decltype(missing), decltype(missing)> owner(
            s, cursor ? cursor->position : nullptr, nullptr, decide, missing, missing, missing, missing, missing);
    owner.load();
    owner.run();
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    const auto sp = abi.gp[4];
    if (call.tail || call.instruction != call_site || call.target != entry || (abi.eflags & 0x400u) ||
        abi.gp[0] != 2u || r(memory, sp, 4u) != continuation ||
        r(memory, sp + 8u, 4u) != unset || r(memory, sp + 12u, 4u) != unset ||
        r(memory, sp + 16u, 4u) != unset || r(memory, sp + 20u, 4u) != name ||
        r(memory, sp + 24u, 4u) || r(memory, sp + 28u, 4u))
        return false;
    const auto unit = r(memory, sp + 4u, 4u);
    if (unit == none)
        return false;
    const auto body = action::unit_body(memory, unit);
    if (!body || r(memory, body + 0xaau, 1u) == 1u || !has_empty_unit_graph(memory, body))
        return false;
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        animation_change(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}

inline bool admits_vehicle_exit_biped(const SourcePhysicsContactMemory &memory, Word unit) {
    if (unit == none)
        return false;
    const auto body = action::unit_body(memory, unit);
    return body && r(memory, body + 0xaau, 1u) == 0u && weapon_reset::admits_unit(memory, body) &&
           has_empty_unit_graph(memory, body) && action::admits(memory, unit, action::Scope::RequiredSeatedOwner);
}

inline void seated_refusal(Frame &frame) {
    if (!weapon_reset::admits(frame.memory, frame.save()))
        throw std::runtime_error("Seated animation input changed after native admission");
    weapon_reset::dispatch(frame);
    weapon_reset::next_seat_owner(frame, animation_change);
    frame.flags.logic(frame.gp[0] & 0xffu, 1u);
    if (!frame.flags.zf)
        no_manager_child(frame);
}

inline bool try_run_vehicle_exit(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    if (action::try_run(memory, call, abi, fp, services, observe))
        return true;
    if (call.tail || call.instruction != action::call_site || call.target != action::entry ||
        (abi.eflags & 0x400u) || abi.gp[1] != action::exit_action ||
        r(memory, abi.gp[4], 4u) != action::continuation ||
        !admits_vehicle_exit_biped(memory, r(memory, abi.gp[4] + 4u, 4u)))
        return false;
    return action::try_run(memory, call, abi, fp, services, observe, action::Scope::RequiredSeatedOwner, seated_refusal);
}

inline bool try_run_actor_reset(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    if (action::try_run_actor_reset(memory, call, abi, fp, services, observe))
        return true;
    if (call.tail || call.instruction != actor_reset::call_site || call.target != actor_reset::entry ||
        (abi.eflags & 0x400u) || abi.gp[1] == none || !abi.gp[0] ||
        r(memory, abi.gp[4], 4u) != actor_reset::continuation || !(r(memory, abi.gp[0] + 0x24u, 4u) & 0x100u))
        return false;
    const auto row = tracking::actor_row(memory, abi.gp[1]);
    if (r(memory, row + 0x26cu, 4u) == none || r(memory, row + 0x858u, 4u) != none ||
        (r(memory, row + 0x3f4u, 4u) != none && r(memory, row + 0x3f8u, 4u) != none) ||
        !admits_vehicle_exit_biped(memory, r(memory, row + 0x18u, 4u)))
        return false;
    auto scoped = services;
    scoped.required_owner = [&](auto &child_memory, const auto &child_call, auto &child, const auto &child_observe) {
        if (!try_run_vehicle_exit(child_memory, child_call, child, fp, services, child_observe))
            throw std::runtime_error("Seated animation lost its verified native action");
    };
    return actor_reset::try_run(memory, call, abi, fp, scoped, observe, actor_reset::Scope::RequiredOwners);
}

} // namespace halo2::native_campaign_ai_seated_animation_abi_tu15

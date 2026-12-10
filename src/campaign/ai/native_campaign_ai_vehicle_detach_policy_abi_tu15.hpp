#pragma once

#include "campaign/ai/native_campaign_ai_seated_weapon_reset_abi_tu15.hpp"

namespace halo2::native_campaign_ai_vehicle_detach_policy_abi_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace action = native_campaign_ai_vehicle_exit_action_abi_tu15;
namespace group = native_campaign_ai_group_orders_abi_tu15;

inline constexpr Word entry = 0xece70u;
inline constexpr Word call_site = 0xed0acu;
inline constexpr Word continuation = 0xed0b1u;
inline constexpr Word policy_entry = 0xd37f0u;
inline constexpr Word policy_site = 0xecf09u;
inline constexpr Word policy_join = 0xecf0eu;
inline constexpr Word none = group::none;
enum class PolicyScope : std::uint8_t { CompleteOnly, SubmitRequiredAction };

inline std::optional<Word> authored_seat_flags(const SourcePhysicsContactMemory &memory, Word parent, Word seat) {
    if (parent == none || seat > 0x7fffu)
        return std::nullopt;
    const auto body = action::unit_body(memory, parent);
    const auto tags = r(memory, 0x4f0414u, 4u);
    if (!body || !tags)
        return std::nullopt;
    const auto tag = r(memory, body, 4u);
    if (tag == none)
        return std::nullopt;
    const auto tag_row = tags + (tag & 0xffffu) * 16u;
    if (r(memory, tag_row, 4u) != 0x76656869u || r(memory, tag_row + 4u, 4u) != tag)
        return std::nullopt;
    const auto definition = r(memory, tag_row + 8u, 4u);
    if (!definition || seat >= r(memory, definition + 0x1c8u, 4u))
        return std::nullopt;
    const auto rows = r(memory, definition + 0x1ccu, 4u);
    if (!rows)
        return std::nullopt;
    return r(memory, rows + seat * 0xb0u, 4u);
}

inline bool admits_policy(const SourcePhysicsContactMemory &memory, Word parent, Word seat, PolicyScope scope) {
    const auto flags = authored_seat_flags(memory, parent, seat);
    if (!flags)
        return false;
    if (!(*flags & 0x8000u))
        return true;
    return scope == PolicyScope::SubmitRequiredAction &&
           r(memory, action::action_table + 0x17u * 4u, 4u) == 0x473b34u &&
           r(memory, 0x473b34u, 4u) == 0xeb8f0u;
}

inline void seat_policy(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    esp = flags.minus(esp, 0x20u, 4u);
    flags.minus(eax, none, 4u);
    if (!flags.zf) {
        flags.minus(edx, none, 4u);
        if (!flags.zf) {
            s.push_word(0xd3805u, esi);
            edx = flags.product(edx, 0xb0u);
            esi = s.read(0xd380cu, action::object_pool);
            esi = s.read(0xd3812u, esi + 0x44u);
            ecx = flags.logic(eax & 0xffffu, 4u) * 3u;
            ecx = s.read(0xd3820u, esi + ecx * 4u + 8u);
            ecx = s.read(0xd3824u, ecx);
            esi = s.read(0xd3826u, 0x4f0414u);
            ecx = flags.shift(flags.logic(ecx & 0xffffu, 4u), 4u, 4u);
            ecx = s.read(0xd3835u, ecx + esi + 8u);
            ecx = s.read(0xd3839u, ecx + 0x1ccu);
            edx = flags.right(s.read(0xd383fu, edx + ecx), 15u, 4u, false);
            flags.logic(edx & 1u, 1u);
            esi = s.pop_word(0xd3848u);
            if (!flags.zf) {
                s.set(2, s.read(0xd384bu, esp + 0x24u, 1u), 1u);
                ecx = flags.logic(0u, 4u);
                constexpr std::array<Word, 8> sites{
                    0xd3851u, 0xd3854u, 0xd3858u, 0xd385cu, 0xd3860u, 0xd3864u, 0xd3868u, 0xd386cu};
                for (unsigned i = 0; i < sites.size(); ++i)
                    s.store(sites[i], esp + 4u * i, ecx);
                s.set(1, s.read(0xd3870u, esp + 0x28u, 1u), 1u);
                s.push_word(0xd3874u, edi);
                edi = esp + 4u;
                s.store(0xd3879u, edi, 0x17u);
                group::store(s, 0xd3881u, edi + 4u, edx, 1u);
                group::store(s, 0xd3885u, edi + 5u, ecx, 1u);
                s.call(0xd3889u, 0xe8e50u, 0xd388eu);
                edi = s.pop_word(0xd388eu);
            }
        }
    }
    esp = flags.plus(esp, 0x20u, 4u);
    s.finish(0xd3892u, policy_join, 8u);
}

inline void type17_begin_frame(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(0xe8e50u, ecx);
    s.push_word(0xe8e51u, ebx);
    s.push_word(0xe8e52u, esi);
    esi = eax;
    eax = s.read(0xe8e55u, edi);
    ebx = s.read(0xe8e57u, action::action_table + eax * 4u);
    eax = esi;
    s.push_word(0xe8e60u, 0xe8e65u);
    action::mark_object(s);
    s.push_word(0xe8e65u, edi);
    s.push_word(0xe8e66u, esi);
    const auto callback = s.read(0xe8e67u, ebx);
    if (callback != 0xeb8f0u)
        throw std::runtime_error("Authored vehicle seat selected a different type-17 action");
    s.push_word(0xe8e67u, 0xe8e69u);
    s.required(0xe8e67u, callback, false);
    throw std::runtime_error("Native vehicle detach requires the type-17 action result continuation");
}

inline void detach_prefix(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    esp = flags.minus(esp, 0x14u, 4u);
    s.push_word(0xece73u, ebx);
    s.push_word(0xece74u, ebp);
    s.push_word(0xece75u, esi);
    esi = eax;
    eax = flags.logic(eax & 0xffffu, 4u);
    s.push_word(0xece7du, edi);
    edi = eax * 3u;
    eax = s.read(0xece81u, action::object_pool);
    ecx = s.read(0xece86u, eax + 0x44u);
    edi = flags.shift(edi, 2u, 4u);
    ebp = s.read(0xece8cu, ecx + edi + 8u);
    s.set(1, s.read(0xece90u, ebp + 0xaau, 1u), 1u);
    ebx = s.read(0xece96u, ebp + 0x14u);
    eax = flags.shift(1u, ecx, 4u);
    edx = flags.logic(none, 4u);
    s.store(0xecea3u, esp + 0x20u, ebx);
    eax = flags.right(eax, 1u, 4u, false);
    s.set(0, flags.logic(eax & 1u, 1u), 1u);
    flags.minus(ebx, edx, 4u);
    group::store(s, 0xeceadu, esp + 0x13u, eax, 1u);
    s.set(1, s.read(0xeceb7u, ebp + 0x1fcu, 2u), 2u);
    flags.minus(ecx, edx, 2u);
    flags.logic(eax & 0xffu, 1u);
    if (flags.zf)
        throw std::runtime_error("Native vehicle detach selected the nonvehicle animation branch");
    ecx = group::signed_half(ecx);
    s.store(0xececcu, esp + 0x18u, ecx);
    s.store(0xeced0u, esp + 0x14u, edx);
    s.store(0xeced4u, esp + 0x1cu, edx);
    edx = s.read(0xeceffu, esp + 0x18u);
    s.push_word(0xecf03u, 0u);
    s.push_word(0xecf05u, 0u);
    eax = ebx;
    s.push_word(policy_site, policy_join);
    seat_policy(s);
    edx = s.read(0xecf0eu, 0x51df54u);
    s.store(0xecf14u, ebp + 0x250u, ebx);
    eax = s.read(0xecf1au, edx + 8u);
    ebx = esi;
    s.store(0xecf1fu, ebp + 0x254u, eax);
    group::store(s, 0xecf25u, ebp + 0x1fcu, none, 2u);
    s.push_word(0xecf2eu, 0xecf33u);
    s.required(0xecf2eu, 0xbbac0u, false);
    throw std::runtime_error("Native vehicle detach requires the object unlink continuation at ECF33");
}

template<class Run>
inline void run_original_frame(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe, Run run) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        run(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

inline bool try_run_policy(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {},
    PolicyScope scope = PolicyScope::CompleteOnly) {
    const auto sp = abi.gp[4];
    if (call.tail || call.instruction != policy_site || call.target != policy_entry || (abi.eflags & 0x400u) ||
        r(memory, sp, 4u) != policy_join || r(memory, sp + 4u, 4u) || r(memory, sp + 8u, 4u) ||
        !admits_policy(memory, abi.gp[0], abi.gp[2], scope))
        return false;
    run_original_frame(memory, abi, fp, services, observe, seat_policy);
    return true;
}

inline bool try_run_type17_prefix(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    if (call.tail || call.instruction != 0xd3889u || call.target != 0xe8e50u || (abi.eflags & 0x400u) ||
        abi.gp[0] == none || r(memory, abi.gp[4], 4u) != 0xd388eu || r(memory, abi.gp[7], 4u) != 0x17u ||
        r(memory, abi.gp[7] + 4u, 4u) || r(memory, action::action_table + 0x17u * 4u, 4u) != 0x473b34u ||
        r(memory, 0x473b34u, 4u) != 0xeb8f0u)
        return false;
    run_original_frame(memory, abi, fp, services, observe, type17_begin_frame);
    return true;
}

inline bool try_run_to_required_owner(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    if (call.tail || call.instruction != call_site || call.target != entry || (abi.eflags & 0x400u) ||
        abi.gp[0] == none || r(memory, abi.gp[4], 4u) != continuation || r(memory, abi.gp[4] + 4u, 4u))
        return false;
    const auto body = action::unit_body(memory, abi.gp[0]);
    if (!body || r(memory, body + 0xaau, 1u) != 1u ||
        !admits_policy(memory, r(memory, body + 0x14u, 4u), r(memory, body + 0x1fcu, 2u), PolicyScope::SubmitRequiredAction))
        return false;
    run_original_frame(memory, abi, fp, services, observe, detach_prefix);
    return true;
}

} // namespace halo2::native_campaign_ai_vehicle_detach_policy_abi_tu15

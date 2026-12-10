#pragma once

#include "campaign/ai/native_campaign_ai_actor_tracking_cleanup_abi_tu15.hpp"
#include "gameplay/objects/native_tu15_wake_chain.hpp"
#include "halo2/native_campaign_unit_action_support_tu15.hpp"

namespace halo2::native_campaign_ai_vehicle_exit_action_abi_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace actor_reset = native_campaign_ai_actor_order_reset_abi_tu15;
namespace tracking = native_campaign_ai_actor_tracking_cleanup_abi_tu15;
namespace group = native_campaign_ai_group_orders_abi_tu15;

inline constexpr Word entry = 0xe8e10u;
inline constexpr Word call_site = 0x1ec8dbu;
inline constexpr Word continuation = 0x1ec8e0u;
inline constexpr Word object_pool = 0x4ecbd0u;
inline constexpr Word action_table = 0x473d28u;
inline constexpr Word exit_action = 0x1du;
inline constexpr Word none = group::none;
enum class Scope : std::uint8_t { CompleteOnly, RequiredSeatedOwner };
using SeatedContinuation = void (*)(Frame &);

inline Word header_offset(Word unit) { return (unit & 0xffffu) * 12u; }
inline Word unit_body(const SourcePhysicsContactMemory &memory, Word unit) {
    const auto headers = r(memory, object_pool, 4u);
    const auto rows = r(memory, headers + 0x44u, 4u);
    return r(memory, rows + header_offset(unit) + 8u, 4u);
}

inline bool admits(const SourcePhysicsContactMemory &memory, Word unit, Scope scope) {
    if (unit == none || r(memory, action_table + exit_action * 4u, 4u) != 0x473b94u ||
        r(memory, 0x473b94u, 4u) != 0xed110u)
        return false;
    const auto body = unit_body(memory, unit);
    if (!body)
        return false;
    const auto offset = group::signed_half(r(memory, body + 0x346u, 2u));
    if (offset == none)
        return false;
    const auto extension = body + offset;
    if ((r(memory, extension + 4u, 4u) & 0xa0000000u) || (r(memory, extension + 8u, 1u) & 1u))
        return true;
    constexpr std::array<Word, 4> types{0x1du, 0x1cu, 0x1fu, 0x20u};
    constexpr std::array<Word, 4> descriptors{0x473b94u, 0x473b84u, 0x473bb4u, 0x473bc4u};
    for (unsigned i = 0; i < types.size(); ++i) {
        if (r(memory, action_table + types[i] * 4u, 4u) != descriptors[i] ||
            r(memory, descriptors[i] + 0xcu, 4u) != (types[i] == 0x20u ? 0x8fdb0u : 0u))
            return false;
    }
    return r(memory, body + 0x14u, 4u) == none || r(memory, body + 0x1fcu, 2u) == 0xffffu ||
           scope == Scope::RequiredSeatedOwner;
}

inline void mark_object(Frame &s) {
    if (r(s.memory, s.gp[4], 4u) != 0xe8e65u)
        throw std::runtime_error("Unit vehicle exit lost its object-wake return");
    const auto *cursor = s.live_instruction_cursor();
    native_wake_chain_detail::Wake<Frame> wake(s, cursor ? cursor->position : nullptr, nullptr);
    wake.load();
    wake.run();
}

inline void interrupt(Frame &s, Word join) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    const auto unit = ecx;
    edx = s.read(0xe8f10u, object_pool);
    edx = s.read(0xe8f16u, edx + 0x44u);
    eax = flags.logic(ecx & 0xffffu, 4u) * 3u;
    eax = s.read(0xe8f23u, edx + eax * 4u + 8u);
    s.push_word(0xe8f27u, esi);
    esi = flags.plus(group::signed_half(s.read(0xe8f28u, eax + 0x346u, 2u)), eax, 4u);
    eax = s.read(0xe8f31u, action_table + edi * 4u);
    eax = s.read(0xe8f38u, eax + 0xcu);
    flags.logic(eax, 4u);
    if (!flags.zf) {
        if (eax != 0x8fdb0u)
            throw std::runtime_error("Unit exit interrupt descriptor changed");
        s.push_word(0xe8f3fu, edi);
        s.push_word(0xe8f40u, ecx);
        s.push_word(0xe8f41u, 0xe8f43u);
        s.finish(0x8fdb0u, 0xe8f43u, 8u);
    }
    ecx = flags.logic(edi & 31u, 4u);
    edx = flags.shift(1u, ecx, 4u);
    eax = flags.right(edi, 5u, 4u, true);
    ecx = s.read(0xe8f54u, esi + eax * 4u + 4u);
    eax = esi + eax * 4u + 4u;
    edx = ~edx;
    ecx = flags.logic(ecx & edx, 4u);
    constexpr std::array<Word, 1> sites{0xe8f60u};
    actor_reset::ChildStores stores(s, sites);
    native_campaign_unit_interrupt_action_tu15(stores, unit, edi);
    stores.finish();
    esi = s.pop_word(0xe8f62u);
    s.finish(0xe8f63u, join);
}

inline void release_seat(Frame &s, SeatedContinuation seated) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0xed060u, ecx);
    ecx = s.read(0xed061u, object_pool);
    edx = s.read(0xed067u, ecx + 0x44u);
    s.push_word(0xed06au, ebx);
    s.push_word(0xed06bu, ebp);
    s.push_word(0xed06cu, esi);
    esi = eax;
    eax = flags.logic(eax & 0xffffu, 4u) * 3u;
    s.push_word(0xed077u, edi);
    edi = s.read(0xed078u, edx + eax * 4u + 8u);
    ebp = s.read(0xed07cu, edi + 0x14u);
    s.set(3, flags.logic(0u, 1u), 1u);
    flags.minus(ebp, none, 4u);
    if (!flags.zf) {
        s.set(0, s.read(0xed086u, edi + 0x1fcu, 2u), 2u);
        flags.minus(eax, 0xffffu, 2u);
        if (!flags.zf) {
            eax = group::signed_half(eax);
            s.store(0xed096u, esp + 0x10u, eax);
            if (seated) {
                s.push_word(0xed09au, 0xed09fu);
                seated(s);
            } else {
                s.call(0xed09au, 0xd0520u, 0xed09fu);
                throw std::runtime_error("Native vehicle exit requires the seated animation continuation at ED09F");
            }
        }
    }
    edi = s.pop_word(0xed0f9u);
    esi = s.pop_word(0xed0fau);
    ebp = s.pop_word(0xed0fbu);
    s.set(0, ebx, 1u);
    ebx = s.pop_word(0xed0feu);
    ecx = s.pop_word(0xed0ffu);
    s.finish(0xed100u, 0xed1c2u);
}

inline void begin_vehicle_exit(Frame &s, SeatedContinuation seated) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0xed110u, ebx);
    ebx = s.read(0xed111u, esp + 8u);
    s.push_word(0xed115u, ebp);
    s.push_word(0xed116u, esi);
    eax = flags.logic(ebx & 0xffffu, 4u);
    s.push_word(0xed11eu, edi);
    edi = s.read(0xed11fu, object_pool);
    ecx = s.read(0xed125u, edi + 0x44u);
    eax = flags.shift(eax * 3u, 2u, 4u);
    esi = s.read(0xed12eu, ecx + eax + 8u);
    edx = group::signed_half(s.read(0xed132u, esi + 0x346u, 2u));
    ebp = group::signed_half(s.read(0xed139u, esi + 0x346u, 2u));
    edx = flags.right(s.read(0xed140u, esi + edx + 4u), 29u, 4u, false);
    ebp = flags.plus(ebp, esi, 4u);
    s.set(1, flags.logic(0u, 1u), 1u);
    flags.logic(edx & 1u, 1u);
    if (flags.zf) {
        edx = s.read(0xed154u, edi + 0x44u);
        eax = s.read(0xed157u, edx + eax + 8u);
        edx = group::signed_half(s.read(0xed15bu, eax + 0x346u, 2u));
        edx = flags.right(s.read(0xed162u, eax + edx + 4u), 31u, 4u, false);
        flags.logic(edx & 1u, 1u);
        if (flags.zf) {
            edx = group::signed_half(s.read(0xed172u, eax + 0x346u, 2u));
            flags.logic(s.read(0xed179u, eax + edx + 8u, 1u) & 1u, 1u);
            if (flags.zf) {
                constexpr std::array<Word, 4> types{0x1du, 0x1cu, 0x1fu, 0x20u};
                constexpr std::array<Word, 4> sites{0xed18bu, 0xed197u, 0xed1a3u, 0xed1afu};
                for (unsigned i = 0; i < types.size(); ++i) {
                    edi = types[i];
                    ecx = ebx;
                    s.push_word(sites[i], sites[i] + 5u);
                    interrupt(s, sites[i] + 5u);
                }
                eax = ebx;
                group::store(s, 0xed1b6u, esi + 0x258u, 0u, 1u);
                s.push_word(0xed1bdu, 0xed1c2u);
                release_seat(s, seated);
                flags.logic(eax & 0xffu, 1u);
                edi = s.pop_word(0xed204u);
                esi = s.pop_word(0xed205u);
                ebp = s.pop_word(0xed206u);
                s.set(0, flags.logic(0u, 1u), 1u);
                ebx = s.pop_word(0xed209u);
                s.finish(0xed20au, 0xe8e69u, 8u);
                return;
            }
        }
    }
    edi = s.pop_word(0xed20du);
    esi = s.pop_word(0xed20eu);
    ebp = s.pop_word(0xed20fu);
    s.set(0, ecx, 1u);
    ebx = s.pop_word(0xed212u);
    s.finish(0xed213u, 0xe8e69u, 8u);
}

inline void notify_player(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0x1efa70u, 0x4f54f4u);
    edx = s.read(0x1efa76u, ecx + 0x44u);
    eax = flags.plus(flags.product(flags.logic(eax & 0xffffu, 4u), 0x21cu), edx, 4u);
    s.set(0, s.read(0x1efa86u, eax + 0x28u, 2u), 2u);
    flags.minus(eax, 0xffffu, 2u);
    if (flags.zf) {
        s.finish(0x1efaaau, 0xe8ea2u, 8u);
        return;
    }
    edx = group::signed_half(eax);
    eax = s.read(0x1efa93u, 0x52be64u);
    edx = flags.product(edx, 0x1b0u);
    eax += edx + 0x150u;
    ecx = s.read(0x1eec30u, eax);
    s.push_word(0x1eec32u, esi);
    esi = s.read(0x1eec33u, eax + 8u);
    edx = flags.logic(0u, 4u);
    flags.minus(esi, ecx, 4u);
    if (flags.sf != flags.of) {
        edx = 1u;
        ecx = esi;
    }
    esi = s.read(0x1eec43u, eax + 0x10u);
    flags.minus(esi, ecx, 4u);
    if (flags.sf != flags.of) {
        edx = 2u;
        ecx = esi;
    }
    flags.minus(s.read(0x1eec51u, eax + 0x18u), ecx, 4u);
    esi = s.pop_word(0x1eec54u);
    if (flags.sf != flags.of)
        edx = 3u;
    ecx = s.read(0x1eec62u, s.read(0x1eec5cu, 0x51df54u) + 8u);
    constexpr std::array<Word, 3> sites{0x1eec65u, 0x1eec6du, 0x1eec78u};
    actor_reset::ChildStores stores(s, sites);
    const NativeCampaignUnitActionArgumentsTu15 arguments{
        [&] { s.set(1, s.read(0x1eec68u, esp + 4u, 2u), 2u); return std::uint16_t(ecx); },
        [&] { s.set(1, s.read(0x1eec72u, esp + 8u, 1u), 2u); return std::uint8_t(ecx); }};
    native_campaign_unit_record_action_tu15(stores, eax, arguments);
    stores.finish();
    s.finish(0x1eec7du, 0xe8ea2u, 8u);
}

inline void submit(Frame &s, SeatedContinuation seated) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0xe8e50u, ecx);
    s.push_word(0xe8e51u, ebx);
    s.push_word(0xe8e52u, esi);
    esi = eax;
    eax = s.read(0xe8e55u, edi);
    ebx = s.read(0xe8e57u, action_table + eax * 4u);
    eax = esi;
    s.push_word(0xe8e60u, 0xe8e65u);
    mark_object(s);
    s.push_word(0xe8e65u, edi);
    s.push_word(0xe8e66u, esi);
    if (s.read(0xe8e67u, ebx) != 0xed110u)
        throw std::runtime_error("Unit exit action descriptor changed");
    s.push_word(0xe8e67u, 0xe8e69u);
    begin_vehicle_exit(s, seated);
    flags.minus(esi, none, 4u);
    s.set(3, eax, 1u);
    group::store(s, 0xe8e6eu, esp + 8u, ebx, 1u);
    if (!flags.zf) {
        edx = s.read(0xe8e74u, object_pool);
        eax = s.read(0xe8e7au, edx + 0x44u);
        esi = flags.logic(esi & 0xffffu, 4u);
        ecx = esi * 3u;
        eax = s.read(0xe8e86u, eax + ecx * 4u + 8u);
        eax = s.read(0xe8e8au, eax + 0x13cu);
        flags.minus(eax, none, 4u);
        if (!flags.zf) {
            ecx = s.read(0xe8e95u, esp + 8u);
            edx = s.read(0xe8e99u, edi);
            s.push_word(0xe8e9bu, ecx);
            s.push_word(0xe8e9cu, edx);
            s.push_word(0xe8e9du, 0xe8ea2u);
            notify_player(s);
        }
    }
    esi = s.pop_word(0xe8ea2u);
    s.set(0, ebx, 1u);
    ebx = s.pop_word(0xe8ea5u);
    ecx = s.pop_word(0xe8ea6u);
    s.finish(0xe8ea7u, 0xe8e46u);
}

inline void dispatch(Frame &s, SeatedContinuation seated) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    esp = s.flags.minus(esp, 0x20u, 4u);
    eax = s.flags.logic(0u, 4u);
    constexpr std::array<Word, 7> sites{0xe8e15u, 0xe8e18u, 0xe8e1cu, 0xe8e20u, 0xe8e24u, 0xe8e28u, 0xe8e2cu};
    for (unsigned i = 0; i < sites.size(); ++i)
        s.store(sites[i], esp + i * 4u, eax);
    s.push_word(0xe8e30u, edi);
    s.store(0xe8e31u, esp + 0x20u, eax);
    eax = s.read(0xe8e35u, esp + 0x28u);
    edi = esp + 4u;
    s.store(0xe8e3du, esp + 4u, ecx);
    s.push_word(0xe8e41u, 0xe8e46u);
    submit(s, seated);
    edi = s.pop_word(0xe8e46u);
    esp = s.flags.plus(esp, 0x20u, 4u);
    s.finish(0xe8e4au, continuation, 4u);
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {},
    Scope scope = Scope::CompleteOnly, SeatedContinuation seated = nullptr) {
    if (call.tail || call.instruction != call_site || call.target != entry || (abi.eflags & 0x400u) ||
        abi.gp[1] != exit_action || r(memory, abi.gp[4], 4u) != continuation ||
        !admits(memory, r(memory, abi.gp[4] + 4u, 4u), scope))
        return false;
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        dispatch(frame, seated);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}

// Preserve the existing actor binding, then admit its optional type-1D
// request only when this native owner can complete that whole request.
inline bool try_run_actor_reset(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    if (tracking::try_run_actor_reset(memory, call, abi, fp, services, observe))
        return true;
    if (call.tail || call.instruction != actor_reset::call_site || call.target != actor_reset::entry ||
        (abi.eflags & 0x400u) || abi.gp[1] == none || !abi.gp[0] ||
        r(memory, abi.gp[4], 4u) != actor_reset::continuation || !(r(memory, abi.gp[0] + 0x24u, 4u) & 0x100u))
        return false;
    const auto row = tracking::actor_row(memory, abi.gp[1]);
    if (r(memory, row + 0x26cu, 4u) == none || r(memory, row + 0x858u, 4u) != none ||
        (r(memory, row + 0x3f4u, 4u) != none && r(memory, row + 0x3f8u, 4u) != none) ||
        !admits(memory, r(memory, row + 0x18u, 4u), Scope::CompleteOnly))
        return false;
    auto scoped = services;
    scoped.required_owner = [&](auto &child_memory, const auto &child_call, auto &child, const auto &child_observe) {
        if (!try_run(child_memory, child_call, child, fp, services, child_observe))
            throw std::runtime_error("Unit exit action changed after native admission");
    };
    return actor_reset::try_run(memory, call, abi, fp, scoped, observe, actor_reset::Scope::RequiredOwners);
}

} // namespace halo2::native_campaign_ai_vehicle_exit_action_abi_tu15

#pragma once

#include "campaign/ai/native_campaign_ai_vehicle_exit_action_abi_tu15.hpp"
#include "halo2/native_campaign_unit_animation_reset_tu15.hpp"

namespace halo2::native_campaign_ai_seated_weapon_reset_abi_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace action = native_campaign_ai_vehicle_exit_action_abi_tu15;
namespace group = native_campaign_ai_group_orders_abi_tu15;

inline constexpr Word entry = 0xd0520u;
inline constexpr Word call_site = 0xed09au;
inline constexpr Word continuation = 0xed09fu;
inline constexpr Word none = group::none;
enum class Scope : std::uint8_t { CompleteOnly, ObserveNextOwner };

struct Interrupt {
    Word type;
    Word site;
    Word descriptor;
    Word callback;
};
inline constexpr std::array interrupts{
    Interrupt{8u, 0xd052bu, 0x473ae4u, 0xeb190u},
    Interrupt{0x12u, 0xd0537u, 0x473ae4u, 0xeb190u},
    Interrupt{0u, 0xd0540u, 0x473ac4u, 0xe9910u},
    Interrupt{0xau, 0xd054cu, 0x473ac4u, 0xe9910u},
    Interrupt{0x1bu, 0xd0558u, 0x473b74u, 0xec750u}};

inline Word signed_byte(Word value) {
    return Word(std::bit_cast<std::int8_t>(std::uint8_t(value)));
}

inline bool admits_unit(const SourcePhysicsContactMemory &memory, Word body) {
    if (!body || r(memory, body + 0x14u, 4u) == none || r(memory, body + 0x1fcu, 2u) == 0xffffu ||
        r(memory, body + 0x212u, 2u) != 0xffffu)
        return false;
    const auto action_offset = group::signed_half(r(memory, body + 0x346u, 2u));
    if (action_offset == none || r(memory, body + 0x33eu, 2u) == 0xffffu ||
        (r(memory, body + action_offset + 4u, 4u) & ((1u << 8u) | (1u << 0x12u))))
        return false;
    for (const auto &interrupt : interrupts) {
        if (r(memory, action::action_table + interrupt.type * 4u, 4u) != interrupt.descriptor ||
            r(memory, interrupt.descriptor + 0xcu, 4u) != interrupt.callback)
            return false;
    }
    return r(memory, action::action_table + 0x13u * 4u, 4u) == 0x473af4u &&
           r(memory, 0x473af4u, 4u) == 0xeb360u;
}

inline bool admits(const SourcePhysicsContactMemory &memory, const SourcePhysicsWorldRuntimeAbi &abi) {
    const auto unit = abi.gp[6];
    if (unit == none)
        return false;
    const auto body = action::unit_body(memory, unit);
    return body && abi.gp[7] == body && abi.gp[5] == r(memory, body + 0x14u, 4u) &&
           abi.gp[0] == group::signed_half(r(memory, body + 0x1fcu, 2u)) && admits_unit(memory, body);
}

inline void interrupt_inactive_ready(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0xeb190u, action::object_pool);
    edx = s.read(0xeb196u, ecx + 0x44u);
    ecx = s.read(0xeb199u, esp + 8u);
    s.push_word(0xeb19du, ebx);
    s.push_word(0xeb19eu, ebp);
    s.push_word(0xeb19fu, esi);
    esi = s.read(0xeb1a0u, esp + 0x10u);
    eax = flags.shift(flags.logic(esi & 0xffffu, 4u) * 3u, 2u, 4u);
    edx = s.read(0xeb1b1u, edx + eax + 8u);
    ebp = group::signed_half(s.read(0xeb1b5u, edx + 0x346u, 2u));
    flags.minus(ecx, 8u, 4u);
    s.set(3, flags.zf, 1u);
    ebp = flags.plus(ebp, edx, 4u);
    s.push_word(0xeb1c4u, edi);
    edi = ecx;
    ecx = flags.logic(ecx & 31u, 4u);
    edx = flags.shift(1u, ecx, 4u);
    edi = flags.right(edi, 5u, 4u, true);
    flags.logic(s.read(0xeb1d4u, ebp + edi * 4u + 4u) & edx, 4u);
    if (!flags.zf)
        throw std::runtime_error("Seated weapon reset selected an active ready animation");
    edi = s.pop_word(0xeb282u);
    esi = s.pop_word(0xeb283u);
    ebp = s.pop_word(0xeb284u);
    ebx = s.pop_word(0xeb285u);
    s.finish(0xeb286u, 0xe8f43u, 8u);
}

inline void interrupt_unarmed_trigger(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    flags.minus(s.read(0xe9910u, esp + 8u), 1u, 4u);
    eax = s.read(0xe9915u, esp + 4u);
    if (!flags.zf && flags.sf == flags.of) {
        ecx = s.read(0xe991bu, action::object_pool);
        edx = s.read(0xe9921u, ecx + 0x44u);
        eax = flags.logic(eax & 0xffffu, 4u) * 3u;
        eax = s.read(0xe992cu, edx + eax * 4u + 8u);
        s.set(1, signed_byte(s.read(0xe9930u, eax + 0x213u, 1u)), 2u);
    } else {
        edx = flags.logic(eax & 0xffffu, 4u) * 3u;
        eax = s.read(0xe9955u, action::object_pool);
        ecx = s.read(0xe995au, eax + 0x44u);
        eax = s.read(0xe995du, ecx + edx * 4u + 8u);
        s.set(1, signed_byte(s.read(0xe9961u, eax + 0x212u, 1u)), 2u);
    }
    if ((ecx & 0xffffu) != 0xffffu)
        throw std::runtime_error("Seated weapon reset selected an equipped trigger");
    edx = flags.logic(none, 4u);
    flags.minus(edx, none, 4u);
    s.finish(0xe9988u, 0xe8f43u, 8u);
}

inline void clear_action_target(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0xec750u, esp + 4u);
    ecx = s.read(0xec754u, action::object_pool);
    edx = s.read(0xec75au, ecx + 0x44u);
    eax = s.flags.logic(eax & 0xffffu, 4u) * 3u;
    eax = s.read(0xec765u, edx + eax * 4u + 8u);
    ecx = group::signed_half(s.read(0xec769u, eax + 0x346u, 2u));
    s.store(0xec770u, ecx + eax + 0x2cu, none);
    s.finish(0xec778u, 0xe8f43u, 8u);
}

inline void interrupt_action(Frame &s, const Interrupt &interrupt) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    edx = s.read(0xe8f10u, action::object_pool);
    edx = s.read(0xe8f16u, edx + 0x44u);
    eax = flags.logic(ecx & 0xffffu, 4u) * 3u;
    eax = s.read(0xe8f23u, edx + eax * 4u + 8u);
    s.push_word(0xe8f27u, esi);
    esi = flags.plus(group::signed_half(s.read(0xe8f28u, eax + 0x346u, 2u)), eax, 4u);
    eax = s.read(0xe8f31u, action::action_table + edi * 4u);
    eax = s.read(0xe8f38u, eax + 0xcu);
    if (eax != interrupt.callback)
        throw std::runtime_error("Seated weapon reset interrupt descriptor changed");
    flags.logic(eax, 4u);
    s.push_word(0xe8f3fu, edi);
    s.push_word(0xe8f40u, ecx);
    s.push_word(0xe8f41u, 0xe8f43u);
    switch (interrupt.callback) {
        case 0xeb190u: interrupt_inactive_ready(s); break;
        case 0xe9910u: interrupt_unarmed_trigger(s); break;
        case 0xec750u: clear_action_target(s); break;
    }
    ecx = flags.logic(edi & 31u, 4u);
    edx = flags.shift(1u, ecx, 4u);
    eax = flags.right(edi, 5u, 4u, true);
    ecx = s.read(0xe8f54u, esi + eax * 4u + 4u);
    eax = esi + eax * 4u + 4u;
    edx = ~edx;
    ecx = flags.logic(ecx & edx, 4u);
    s.store(0xe8f60u, eax, ecx);
    esi = s.pop_word(0xe8f62u);
    s.finish(0xe8f63u, interrupt.site + 5u);
}

inline void begin_unarmed_put_away(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    esp = flags.minus(esp, 0xcu, 4u);
    eax = s.read(0xeb363u, esp + 0x14u);
    s.push_word(0xeb367u, ebx);
    s.push_word(0xeb368u, ebp);
    ebp = s.read(0xeb369u, action::object_pool);
    edx = s.read(0xeb36fu, ebp + 0x44u);
    s.push_word(0xeb372u, esi);
    esi = s.read(0xeb373u, esp + 0x1cu);
    s.push_word(0xeb377u, edi);
    flags.minus(s.read(0xeb378u, eax), 9u, 4u);
    s.set(3, flags.zf, 1u);
    ecx = flags.logic(0u, 4u);
    flags.logic(ebx & 0xffu, 1u);
    s.set(1, flags.zf, 1u);
    eax = flags.logic(esi & 0xffffu, 4u);
    edi = flags.shift(eax * 3u, 2u, 4u);
    eax = s.read(0xeb392u, edi + edx + 8u);
    group::store(s, 0xeb396u, esp + 0x13u, ebx, 1u);
    edx = signed_byte(s.read(0xeb39au, eax + ecx + 0x212u, 1u));
    eax = s.read(0xeb3a5u, edi + s.read(0xeb3a2u, ebp + 0x44u) + 8u);
    s.set(1, signed_byte(s.read(0xeb3a9u, eax + ecx + 0x212u, 1u)), 2u);
    flags.minus(ecx, 0xffffu, 2u);
    s.store(0xeb3b6u, esp + 0x18u, edx);
    s.store(0xeb3bau, esp + 0x20u, none);
    if (!flags.zf)
        throw std::runtime_error("Seated weapon reset selected an equipped put-away action");
    ecx = s.read(0xeb3d2u, esp + 0x20u);
    s.set(0, flags.logic(0u, 1u), 1u);
    flags.minus(ecx, none, 4u);
    edi = s.pop_word(0xeb570u);
    esi = s.pop_word(0xeb571u);
    ebp = s.pop_word(0xeb572u);
    ebx = s.pop_word(0xeb573u);
    esp = flags.plus(esp, 0xcu, 4u);
    s.finish(0xeb577u, 0xe8e69u, 8u);
}

inline void submit_put_away(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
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
    if (s.read(0xe8e67u, ebx) != 0xeb360u)
        throw std::runtime_error("Seated weapon reset put-away descriptor changed");
    s.push_word(0xe8e67u, 0xe8e69u);
    begin_unarmed_put_away(s);
    flags.minus(esi, none, 4u);
    s.set(3, eax, 1u);
    group::store(s, 0xe8e6eu, esp + 8u, ebx, 1u);
    edx = s.read(0xe8e74u, action::object_pool);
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
        action::notify_player(s);
    }
    esi = s.pop_word(0xe8ea2u);
    s.set(0, ebx, 1u);
    ebx = s.pop_word(0xe8ea5u);
    ecx = s.pop_word(0xe8ea6u);
    s.finish(0xe8ea7u, 0xd0592u);
}

class ChannelStores final : public SourcePhysicsContactMemory {
    Frame &frame_;
    std::span<const Word> sites_;

public:
    ChannelStores(Frame &frame, std::span<const Word> sites) : frame_(frame), sites_(sites) {}
    void read(Word address, std::span<std::byte> output) const override {
        frame_.memory.read(address, output);
    }
    void write(Word address, std::span<const std::byte> bytes) override {
        if (sites_.empty() || (bytes.size() != 1u && bytes.size() != 2u && bytes.size() != 4u))
            throw std::runtime_error("Unexpected native weapon channel store");
        Word value = 0u;
        for (unsigned lane = 0; lane < bytes.size(); ++lane)
            value |= std::to_integer<Word>(bytes[lane]) << (lane * 8u);
        const auto site = sites_.front();
        if (site == 0x11698bu)
            frame_.gp[2] = frame_.flags.logic(0u, 4u);
        group::store(frame_, site, address, value, unsigned(bytes.size()));
        sites_ = sites_.subspan(1);
    }
    void finish() const {
        if (!sites_.empty())
            throw std::runtime_error("Incomplete native weapon channel reset");
    }
};

inline void clear_weapon_channels(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    const auto unit = eax;
    ecx = s.read(0x116920u, action::object_pool);
    edx = s.read(0x116926u, ecx + 0x44u);
    s.xmm[0] = _mm_setzero_ps();
    s.xmm[1] = _mm_set_ss(std::bit_cast<float>(s.read(0x11692cu, 0x46a0d0u)));
    eax = s.flags.logic(eax & 0xffffu, 4u) * 3u;
    ecx = s.read(0x11693cu, edx + eax * 4u + 8u);
    eax = s.flags.plus(group::signed_half(s.read(0x116940u, ecx + 0x33eu, 2u)), ecx, 4u);
    ecx = s.flags.logic(none, 4u);
    constexpr std::array<Word, 28> sites{
        0x11694cu, 0x116952u, 0x116959u, 0x116960u, 0x116968u, 0x116970u, 0x116976u,
        0x11697cu, 0x116982u, 0x11698bu, 0x116991u, 0x116997u, 0x11699eu, 0x1169a5u,
        0x1169acu, 0x1169b2u, 0x1169b9u, 0x1169c0u, 0x1169c8u, 0x1169ceu, 0x1169d4u,
        0x1169dbu, 0x1169e3u, 0x1169eau, 0x1169f1u, 0x1169f7u, 0x1169fdu, 0x116a03u};
    ChannelStores stores(s, sites);
    native_campaign_unit_animation_reset_tu15(stores, unit);
    stores.finish();
    s.finish(0x116a0au, 0xd0599u);
}

inline void dispatch(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    esp = flags.minus(esp, 0x20u, 4u);
    s.push_word(0xd0523u, edi);
    for (const auto &interrupt : interrupts) {
        edi = interrupt.type;
        if (!edi)
            flags.logic(0u, 4u);
        ecx = esi;
        s.push_word(interrupt.site, interrupt.site + 5u);
        interrupt_action(s, interrupt);
    }
    eax = flags.logic(0u, 4u);
    constexpr std::array<Word, 8> sites{0xd055fu, 0xd0563u, 0xd0567u, 0xd056bu, 0xd056fu, 0xd0573u, 0xd0577u, 0xd057bu};
    for (unsigned i = 0; i < sites.size(); ++i)
        s.store(sites[i], esp + 4u + i * 4u, eax);
    edi = esp + 4u;
    eax = esi;
    s.store(0xd0585u, edi, 0x13u);
    s.push_word(0xd058du, 0xd0592u);
    submit_put_away(s);
    eax = esi;
    s.push_word(0xd0594u, 0xd0599u);
    clear_weapon_channels(s);
    edi = s.pop_word(0xd0599u);
    esp = flags.plus(esp, 0x20u, 4u);
    s.finish(0xd059du, continuation);
}

inline void next_seat_owner(Frame &s, void (*animation)(Frame &) = nullptr) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.flags.minus(s.read(0xed09fu, edi + 0xaau, 1u), 1u, 1u);
    s.push_word(0xed0a6u, 0u);
    if (s.flags.zf) {
        eax = esi;
        s.push_word(0xed0acu, 0xed0b1u);
        s.required(0xed0acu, 0xece70u, false);
    } else {
        s.push_word(0xed0b3u, 0u);
        s.push_word(0xed0b5u, 0x400004au);
        s.push_word(0xed0bau, 0x7000101u);
        s.push_word(0xed0bfu, 0x7000101u);
        s.push_word(0xed0c4u, 0x7000101u);
        s.push_word(0xed0c9u, esi);
        eax = 2u;
        s.push_word(0xed0cfu, 0xed0d4u);
        if (animation) {
            animation(s);
            return;
        }
        s.required(0xed0cfu, 0x111b10u, false);
    }
    throw std::runtime_error("Native seated weapon reset requires the following seat action continuation");
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {},
    Scope scope = Scope::CompleteOnly) {
    if (call.tail || call.instruction != call_site || call.target != entry || (abi.eflags & 0x400u) ||
        r(memory, abi.gp[4], 4u) != continuation || !admits(memory, abi))
        return false;
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        dispatch(frame);
        if (scope == Scope::ObserveNextOwner)
            next_seat_owner(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}

} // namespace halo2::native_campaign_ai_seated_weapon_reset_abi_tu15

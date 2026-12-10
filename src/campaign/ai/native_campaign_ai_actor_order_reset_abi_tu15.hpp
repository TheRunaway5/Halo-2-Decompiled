#pragma once

#include "campaign/ai/native_campaign_ai_group_orders_abi_tu15.hpp"
#include "halo2/native_campaign_ai_combat_reset_tu15.hpp"
#include "halo2/native_campaign_ai_orders_camouflage_tu15.hpp"
#include "halo2/native_campaign_ai_orders_tu15.hpp"

namespace halo2::native_campaign_ai_actor_order_reset_abi_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace group = native_campaign_ai_group_orders_abi_tu15;

inline constexpr Word entry = 0x1ec820u;
inline constexpr Word call_site = 0x20b252u;
inline constexpr Word continuation = 0x20b257u;
inline constexpr Word actor_pool = 0x5020c8u;
inline constexpr Word object_pool = 0x4ecbd0u;
inline constexpr Word assignment_none = 0x47d6c0u;
inline constexpr Word none = group::none;
enum class Scope : std::uint8_t { CompleteOnly, RequiredOwners };

// The established child algorithms own the mutations. Their typed interfaces
// omit the original scratch stack and publication PCs, which this caller keeps.
class ChildStores final : public SourcePhysicsContactMemory {
    Frame &frame_;
    std::span<const Word> sites_;
    Word last_{};

public:
    ChildStores(Frame &frame, std::span<const Word> sites) : frame_(frame), sites_(sites) {}
    void read(Word address, std::span<std::byte> output) const override {
        frame_.memory.read(address, output);
    }
    void write(Word address, std::span<const std::byte> input) override {
        if (sites_.empty() || (input.size() != 2u && input.size() != 4u))
            throw std::runtime_error("Unexpected native actor reset child store");
        last_ = 0u;
        for (unsigned lane = 0; lane < input.size(); ++lane)
            last_ |= std::to_integer<Word>(input[lane]) << (lane * 8u);
        group::store(frame_, sites_.front(), address, last_, unsigned(input.size()));
        sites_ = sites_.subspan(1);
    }
    Word finish() const {
        if (!sites_.empty())
            throw std::runtime_error("Incomplete native actor reset child stores");
        return last_;
    }
};

inline void clear_unassigned_actor(Frame &s, Word join = 0x1ec85au) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0x26c600u, ecx);
    eax = s.read(0x26c601u, esp + 8u);
    const auto actor = eax;
    ecx = s.read(0x26c605u, actor_pool);
    edx = s.read(0x26c60bu, ecx + 0x44u);
    ecx = s.read(0x26c60eu, assignment_none);
    eax = flags.product(flags.logic(eax & 0xffffu, 4u), 0x888u);
    s.push_word(0x26c61fu, ebp);
    eax = flags.plus(eax, edx, 4u);
    s.push_word(0x26c622u, esi);
    esi = eax;
    eax = s.read(0x26c625u, esi + 0x418u);
    flags.minus(eax, ecx, 4u);
    s.push_word(0x26c62du, edi);
    s.store(0x26c62eu, esp + 0xcu, esi);
    ebp = s.read(0x26c640u, esp + 0x18u);
    flags.minus(ebp, s.read(0x26c644u, assignment_none), 4u);
    edi = s.pop_word(0x26c71bu);
    constexpr std::array<Word, 1> sites{0x26c71cu};
    ChildStores stores(s, sites);
    native_campaign_ai_order_script_assignment_tu15(stores, actor, ebp);
    stores.finish();
    esi = s.pop_word(0x26c722u);
    ebp = s.pop_word(0x26c723u);
    ecx = s.pop_word(0x26c724u);
    s.finish(0x26c725u, join, 8u);
}

inline void publish_combat_mode(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x1ec7b0u);
    flags.minus(edi, 3u, 2u);
    if (!flags.zf && flags.sf == flags.of) {
        s.finish(0x1ec811u, 0x1ec895u);
        return;
    }
    ecx = s.read(0x1ec7b6u, actor_pool);
    edx = s.read(0x1ec7bcu, ecx + 0x44u);
    s.push_word(0x1ec7bfu, esi);
    esi = flags.product(flags.logic(eax & 0xffffu, 4u), 0x888u);
    ecx = group::signed_half(edi);
    esi = flags.plus(esi, edx, 4u);
    flags.minus(ecx, 2u, 4u);
    constexpr std::array<Word, 2> sites{0x1ec7ffu, 0x1ec806u};
    ChildStores stores(s, sites);
    native_campaign_ai_combat_reset_tu15(stores, eax, std::bit_cast<std::int16_t>(std::uint16_t(edi)));
    stores.finish();
    esi = s.pop_word(0x1ec810u);
    s.finish(0x1ec811u, 0x1ec895u);
}

inline void update_camouflage(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    const auto actor = eax;
    ecx = s.read(0x1eb590u, actor_pool);
    edx = s.read(0x1eb596u, ecx + 0x44u);
    eax = flags.product(flags.logic(eax & 0xffffu, 4u), 0x888u);
    eax = flags.plus(eax, edx, 4u);
    eax = s.read(0x1eb5a6u, eax + 0x18u);
    s.set(1, flags.logic(0u, 1u), 1u);
    flags.minus(eax, none, 4u);
    NativeCampaignAiOrdersFp fp{_mm_getcsr()};
    if (flags.zf) {
        if (native_campaign_ai_orders_camouflage_tu15(s.memory, actor, false, fp))
            throw std::runtime_error("Native actor reset lost its absent unit");
        s.set(0, ecx, 1u);
        s.finish(0x1eb61du, 0x1ec8b1u, 4u);
        return;
    }

    const bool enabled = s.read(0x1eb5b0u, esp + 4u, 1u) != 0;
    Word speed;
    if (enabled) {
        const auto pool = s.read(0x1eb5b8u, object_pool);
        const auto rows = s.read(0x1eb5beu, pool + 0x44u);
        const auto offset = (eax & 0xffffu) * 12u;
        ecx = s.read(0x1eb5d4u, rows + offset + 8u);
        constexpr std::array<Word, 2> sites{0x1eb5d8u, 0x1eb5dfu};
        ChildStores stores(s, sites);
        native_campaign_ai_orders_camouflage_tu15(stores, actor, true, fp);
        speed = stores.finish();
        edx = s.read(0x1eb5e7u, pool + 0x44u);
        eax = s.read(0x1eb5eeu, s.read(0x1eb5eau, edx + offset + 8u) + 0xd4u);
        flags.minus(eax, none, 4u);
    } else {
        s.push_word(0x1eb611u, 0x1eb616u);
        const auto pool = s.read(0xd3340u, object_pool);
        const auto offset = (eax & 0xffffu) * 12u;
        s.push_word(0xd3360u, esi);
        constexpr std::array<Word, 3> sites{0xd336au, 0xd3373u, 0xd3379u};
        ChildStores stores(s, sites);
        native_campaign_ai_orders_camouflage_tu15(stores, actor, false, fp);
        speed = stores.finish();
        edx = s.read(0xd3381u, pool + 0x44u);
        ecx = s.read(0xd3384u, edx + offset + 8u);
        eax = s.read(0xd3388u, ecx + 0xd4u);
        flags.minus(eax, none, 4u);
        esi = s.pop_word(0xd3391u);
        s.finish(0xd339fu, 0x1eb616u);
    }
    _mm_setcsr(fp.mxcsr);
    s.xmm[0] = _mm_set_ss(std::bit_cast<float>(speed));
    s.set(0, 1u, 1u);
    s.finish(0x1eb618u, 0x1ec8b1u, 4u);
}

inline void clear_tracking(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0x277c00u, actor_pool);
    edx = s.read(0x277c06u, ecx + 0x44u);
    s.push_word(0x277c09u, esi);
    esi = flags.product(flags.logic(eax & 0xffffu, 4u), 0x888u);
    ecx = s.read(0x277c18u, esi + edx + 0x3f8u);
    esi = flags.plus(esi, edx, 4u);
    flags.minus(ecx, edi, 4u);
    if (!flags.zf) {
        flags.minus(s.read(0x277c25u, esi + 0x3f4u), none, 4u);
        if (!flags.zf)
            s.call(0x277c2eu, 0x277930u, 0x277c33u);
        s.store(0x277c33u, esi + 0x3f8u, edi);
        group::store(s, 0x277c39u, esi + 0x3fcu, 0u, 2u);
    }
    esi = s.pop_word(0x277c42u);
    s.finish(0x277c43u, 0x1ec8efu);
}

inline void dispatch(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(entry, ecx);
    ecx = s.read(0x1ec821u, assignment_none);
    s.push_word(0x1ec827u, ebx);
    s.push_word(0x1ec828u, ebp);
    ebp = s.read(0x1ec829u, esp + 0x10u);
    s.push_word(0x1ec82du, esi);
    esi = flags.product(flags.logic(ebp & 0xffffu, 4u), 0x888u);
    s.push_word(0x1ec83cu, edi);
    edi = eax;
    eax = s.read(0x1ec83fu, actor_pool);
    ebx = s.read(0x1ec844u, eax + 0x44u);
    s.push_word(0x1ec847u, ecx);
    esi = flags.plus(esi, ebx, 4u);
    s.set(3, flags.logic(0u, 1u), 1u);
    s.push_word(0x1ec84cu, ebp);
    group::store(s, 0x1ec84du, esp + 0x18u, ebx, 1u);
    group::store(s, 0x1ec851u, esp + 0x20u, ebx, 1u);
    s.push_word(0x1ec855u, 0x1ec85au);
    clear_unassigned_actor(s);
    flags.logic(edi, 4u);
    group::store(s, 0x1ec85cu, esi + 0x227u, ebx, 1u);
    bool load_animation_flag = flags.zf;
    if (!flags.zf) {
        eax = s.read(0x1ec864u, edi + 0x24u);
        edi = group::signed_half(s.read(0x1ec867u, edi + 0x28u, 2u));
        edx = flags.right(eax, 6u, 4u, false);
        ebx = flags.right(eax, 7u, 4u, false);
        eax = flags.right(eax, 8u, 4u, false);
        s.set(2, flags.logic(edx & 1u, 1u), 1u);
        s.set(0, flags.logic(eax & 1u, 1u), 1u);
        s.set(3, flags.logic(ebx & 1u, 1u), 1u);
        flags.logic(edi & 0xffffu, 2u);
        group::store(s, 0x1ec883u, esp + 0x10u, edx, 1u);
        group::store(s, 0x1ec887u, esp + 0x18u, eax, 1u);
        if (!flags.zf && flags.sf == flags.of) {
            edi = flags.increment(edi, 4u, true);
            eax = ebp;
            s.push_word(0x1ec890u, 0x1ec895u);
            publish_combat_mode(s);
            load_animation_flag = true;
        }
    }
    if (load_animation_flag)
        s.set(0, s.read(0x1ec895u, esp + 0x18u, 1u), 1u);
    group::store(s, 0x1ec899u, esi + 0x224u, eax, 1u);
    eax = s.read(0x1ec89fu, esp + 0x10u);
    s.push_word(0x1ec8a3u, eax);
    eax = ebp;
    group::store(s, 0x1ec8a6u, esi + 0x223u, ebx, 1u);
    s.push_word(0x1ec8acu, 0x1ec8b1u);
    update_camouflage(s);
    s.set(0, s.read(0x1ec8b1u, esi + 0x224u, 1u), 1u);
    edi = flags.logic(none, 4u);
    flags.logic(eax & 0xffu, 1u);
    if (!flags.zf) {
        flags.minus(s.read(0x1ec8beu, esi + 0x26cu), edi, 4u);
        if (!flags.zf) {
            eax = s.read(0x1ec8c6u, esi + 0x18u);
            flags.minus(eax, edi, 4u);
            if (!flags.zf) {
                flags.minus(s.read(0x1ec8cdu, esi + 0x858u), edi, 4u);
                if (flags.zf) {
                    s.push_word(0x1ec8d5u, eax);
                    ecx = 0x1du;
                    s.call(0x1ec8dbu, 0xe8e10u, 0x1ec8e0u, 4u);
                }
            }
        }
    }
    flags.minus(s.read(0x1ec8e0u, esi + 0x3f4u), edi, 4u);
    if (!flags.zf) {
        eax = ebp;
        s.push_word(0x1ec8eau, 0x1ec8efu);
        clear_tracking(s);
    }
    edi = s.pop_word(0x1ec8efu);
    esi = s.pop_word(0x1ec8f0u);
    ebp = s.pop_word(0x1ec8f1u);
    ebx = s.pop_word(0x1ec8f2u);
    ecx = s.pop_word(0x1ec8f3u);
    s.finish(0x1ec8f4u, continuation, 4u);
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {},
    Scope scope = Scope::CompleteOnly) {
    if (call.tail || call.target != entry || call.instruction != call_site || (abi.eflags & 0x400u) ||
        r(memory, abi.gp[4], 4u) != continuation)
        return false;
    const auto actor = r(memory, abi.gp[4] + 4u, 4u);
    if (actor != abi.gp[1] || actor == none)
        return false;
    const auto order = abi.gp[0];
    const auto count = order ? std::bit_cast<std::int16_t>(std::uint16_t(r(memory, order + 0x28u, 2u))) : 0;
    if (count > 0 && count < 4)
        return false;
    const auto row = r(memory, r(memory, actor_pool, 4u) + 0x44u, 4u) + (actor & 0xffffu) * 0x888u;
    if (r(memory, row + 0x418u, 4u) != r(memory, assignment_none, 4u))
        return false;
    const auto unit = r(memory, row + 0x18u, 4u);
    if (unit != none) {
        const auto units = r(memory, r(memory, object_pool, 4u) + 0x44u, 4u);
        const auto unit_row = r(memory, units + (unit & 0xffffu) * 12u + 8u, 4u);
        if (r(memory, unit_row + 0xd4u, 4u) != none)
            return false;
    }
    if (scope == Scope::CompleteOnly) {
        if (r(memory, row + 0x3f4u, 4u) != none && r(memory, row + 0x3f8u, 4u) != none)
            return false;
        if (unit != none && order && (r(memory, order + 0x24u, 4u) & 0x100u) &&
            r(memory, row + 0x26cu, 4u) != none && r(memory, row + 0x858u, 4u) == none)
            return false;
    }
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

} // namespace halo2::native_campaign_ai_actor_order_reset_abi_tu15

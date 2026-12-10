#include "halo2/native_campaign_ai_save_timer_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "native_campaign_save_duration_tu15_internal.hpp"

#include <bit>

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word diagnostic_datum = 0x47c914u;
constexpr Word timer_cell_owner = 0x52d688u;
constexpr Word clock_owner = 0x51df54u;
constexpr Word timer_seconds = 0x46a110u;
constexpr Word timer_return = 0x22cba2u;
constexpr Word none = 0xffffffffu;

void replace_low_byte(Word &value, Word byte) {
    value = (value & ~0xffu) | byte;
}

bool timer_veto(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    edx = frame.read(0x22cc70u, timer_cell_owner);
    eax = frame.read(0x22cc76u, edx);
    frame.at(0x22cc78u);
    esp = frame.flags.minus(esp, 8u, 4u);
    frame.at(0x22cc7bu);
    frame.flags.minus(eax, none, 4u);
    frame.at(0x22cc7eu);

    bool expired = eax == none;
    if (!expired) {
        eax = frame.read(0x22cc80u, clock_owner);
        ecx = frame.read(0x22cc85u, eax + 8u);
        const auto rate = std::bit_cast<std::int16_t>(
            std::uint16_t(frame.read(0x22cc88u, eax + 2u, 2u)));
        eax = std::uint32_t(rate);
        frame.at(0x22cc8cu);
        frame.xmm[0] = _mm_cvtsi32_ss(frame.xmm[0], rate);
        const auto seconds = frame.scalar(0x22cc90u, timer_seconds);
        frame.xmm[0] = _mm_mul_ss(frame.xmm[0], seconds);
        frame.store(0x22cc98u, esp, std::bit_cast<Word>(_mm_cvtss_f32(frame.xmm[0])));
        const auto single_bits = frame.read(0x22cc9du, esp);
        native_campaign_save_duration_detail::store_ticks(frame, 0x22cca0u, esp + 4u, single_bits);

        // The original loads the timestamp again after both conversion stores.
        // Its deadline wraps at 32 bits and is compared as signed ticks.
        edx = frame.read(0x22cca4u, edx);
        const auto ticks = frame.read(0x22cca6u, esp + 4u);
        edx = frame.flags.plus(edx, ticks, 4u);
        frame.at(0x22ccaau);
        frame.flags.minus(ecx, edx, 4u);
        frame.at(0x22ccacu);
        expired = std::bit_cast<std::int32_t>(ecx) > std::bit_cast<std::int32_t>(edx);
    }

    const Word result_path = expired ? 0x22ccbdu : 0x22ccaeu;
    frame.at(result_path);
    if (!expired)
        frame.flags.logic(0u, 1u);
    replace_low_byte(eax, expired ? 1u : 0u);
    frame.at(result_path + 2u);
    ecx = frame.flags.logic(0u, 4u);
    frame.at(result_path + 4u);
    frame.flags.logic(eax & 0xffu, 1u);
    frame.at(result_path + 6u);
    ecx = !expired;
    frame.at(result_path + 9u);
    replace_low_byte(eax, ecx);
    frame.at(result_path + 11u);
    esp = frame.flags.plus(esp, 8u, 4u);
    frame.finish(result_path + 14u, timer_return);
    return !expired;
}
} // namespace

void native_campaign_ai_save_timer_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        timer_veto(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

NativeCampaignAiSaveSafetyStageTu15 native_campaign_ai_save_safety_timer_stage_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    bool veto{};
    try {
        auto &eax = frame.gp[0];
        auto &ebx = frame.gp[3];
        auto &esp = frame.gp[4];
        frame.push_word(0x22cb90u, ebx);
        frame.at(0x22cb91u);
        replace_low_byte(ebx, 1u);
        frame.store(0x22cb93u, diagnostic_datum, none);
        frame.push_word(0x22cb9du, timer_return);
        veto = timer_veto(frame);
        frame.at(timer_return);
        frame.flags.logic(eax & 0xffu, 1u);
        frame.at(0x22cba4u);
        if (veto) {
            frame.at(0x22cc61u);
            replace_low_byte(ebx, frame.flags.logic(0u, 1u));
            frame.at(0x22cc63u);
            replace_low_byte(eax, ebx & 0xffu);
            ebx = frame.pop_word(0x22cc65u);
            static_cast<void>(frame.read(0x22cc66u, esp));
            esp += 4u;
        }
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return veto ? NativeCampaignAiSaveSafetyStageTu15::timer_veto
                : NativeCampaignAiSaveSafetyStageTu15::actor_safety_pending;
}
} // namespace halo2

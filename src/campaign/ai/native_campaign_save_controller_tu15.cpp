#include "halo2/native_campaign_save_controller_tu15.hpp"
#include "halo2/native_campaign_save_timestamp_tu15.hpp"

#include "native_campaign_save_duration_tu15_internal.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
using Decision = NativeCampaignSaveDecisionTu15;

constexpr Word request_mode = 0x47c904u;
constexpr Word cooldown = 0x47c908u;
constexpr Word request_tick = 0x47c90cu;
constexpr Word safe_streak = 0x47c910u;
constexpr Word cinematic_state = 0x51df50u;
constexpr Word game_state = 0x4f3218u;
constexpr Word game_clock = 0x51df54u;

bool timed_out(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    ecx = frame.read(0x22cb63u, esi + 8u);
    ecx = frame.flags.minus(ecx, frame.read(0x22cb66u, request_tick), 4u);
    frame.at(0x22cb6cu);
    frame.xmm[0] = _mm_cvtsi32_ss(frame.xmm[0], std::bit_cast<std::int32_t>(ecx));
    frame.xmm[0] = _mm_mul_ss(frame.xmm[0], frame.scalar(0x22cb70u, esi + 4u));
    const auto limit = frame.scalar(0x22cb75u, 0x46a128u);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    std::uint16_t compared;
    asm volatile("comiss %2,%1; lahf" : "=a"(compared) : "x"(frame.xmm[0]), "x"(limit) : "cc");
    frame.flags.cf = (compared & 0x0100u) != 0u;
    frame.flags.pf = (compared & 0x0400u) != 0u;
    frame.flags.zf = (compared & 0x4000u) != 0u;
    frame.flags.of = frame.flags.sf = frame.flags.af = false;
#else
    throw std::runtime_error("Campaign save request timeout requires native COMISS");
#endif
    frame.at(0x22cb7cu);
    return !frame.flags.cf;
}

void update_cooldown(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    const auto rate = std::bit_cast<std::int16_t>(std::uint16_t(frame.read(0x22cb07u, esi + 2u, 2u)));
    edx = Word(rate);
    frame.at(0x22cb0bu);
    frame.xmm[0] = _mm_cvtsi32_ss(frame.xmm[0], rate);
    frame.xmm[0] = _mm_mul_ss(frame.xmm[0], frame.scalar(0x22cb0fu, 0x46a75cu));
    frame.store(0x22cb17u, esp + 0xcu, std::bit_cast<Word>(_mm_cvtss_f32(frame.xmm[0])));
    const auto duration = frame.read(0x22cb1du, esp + 0xcu);
    native_campaign_save_duration_detail::store_ticks(frame, 0x22cb21u, esp + 0x10u, duration);
    frame.at(0x22cb25u);
    frame.flags.logic(ebx & 0xffu, 1u);
    eax = frame.read(0x22cb27u, esp + 0x10u);
    frame.store(0x22cb2bu, cooldown, eax);
    frame.at(0x22cb30u);
}

Decision handle_active_request(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    frame.push_word(0x22caa2u, ebx);
    frame.at(0x22caa3u);
    frame.set(3, frame.flags.logic(0u, 1u), 1u);
    frame.at(0x22caa5u);
    frame.flags.minus(eax, 3u, 4u);
    frame.push_word(0x22caa8u, esi);
    esi = frame.read(0x22caa9u, game_clock);
    frame.at(0x22caafu);
    if (frame.flags.sf == frame.flags.of) {
        ecx = frame.read(0x22cab1u, game_state);
        frame.set(0, frame.read(0x22cab7u, ecx + 0x1121u, 1u), 1u);
        frame.at(0x22cabdu);
        frame.flags.logic(eax & 0xffu, 1u);
        frame.at(0x22cabfu);
        if (frame.flags.zf)
            return Decision::ordinary_accept;
        frame.store(0x22cac1u, request_mode, edi);
        frame.at(0x22cac7u);
    } else {
        ecx = frame.read(0x22caccu, cooldown);
        frame.at(0x22cad2u);
        frame.flags.minus(ecx, edi, 4u);
        frame.at(0x22cad4u);
        if (std::bit_cast<std::int32_t>(ecx) > 0) {
            frame.at(0x22cad6u);
            ecx = frame.flags.increment(ecx, 4u, true);
            frame.store(0x22cad7u, cooldown, ecx);
            frame.at(0x22caddu);
        } else {
            frame.call(0x22cadfu, 0x22cb90u, 0x22cae4u);
            frame.at(0x22cae4u);
            frame.flags.logic(eax & 0xffu, 1u);
            frame.at(0x22cae6u);
            if (frame.flags.zf) {
                frame.at(0x22cb00u);
                w(frame.memory, frame.observe, 0x22cb00u, safe_streak, 2u, edi);
            } else {
                frame.set(0, frame.read(0x22cae8u, safe_streak, 2u), 2u);
                frame.at(0x22caeeu);
                frame.set(0, frame.flags.increment(eax & 0xffffu, 2u, false), 2u);
                frame.at(0x22caf0u);
                frame.flags.minus(eax & 0xffffu, 3u, 2u);
                frame.at(0x22caf4u);
                w(frame.memory, frame.observe, 0x22caf4u, safe_streak, 2u, eax);
                frame.at(0x22cafau);
                if (frame.flags.sf == frame.flags.of) {
                    frame.at(0x22cafcu);
                    frame.set(3, 1u, 1u);
                    frame.at(0x22cafeu);
                }
            }
            update_cooldown(frame);
            if (!frame.flags.zf)
                return Decision::ordinary_accept;
            eax = frame.read(0x22cb59u, request_mode);
        }
        frame.at(0x22cb5eu);
        frame.flags.minus(eax, 2u, 4u);
        frame.at(0x22cb61u);
        if (frame.flags.zf) {
            esi = frame.pop_word(0x22cb84u);
            ebx = frame.pop_word(0x22cb85u);
            return Decision::returned;
        }
    }
    if (timed_out(frame))
        frame.store(0x22cb7eu, request_mode, edi);
    esi = frame.pop_word(0x22cb84u);
    ebx = frame.pop_word(0x22cb85u);
    return Decision::returned;
}

Decision decide(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    eax = frame.read(0x22ca50u, cinematic_state);
    frame.at(0x22ca55u);
    esp = frame.flags.minus(esp, 8u, 4u);
    frame.push_word(0x22ca58u, edi);
    frame.at(0x22ca59u);
    edi = frame.flags.logic(0u, 4u);
    frame.at(0x22ca5bu);
    frame.flags.minus(eax, edi, 4u);
    frame.at(0x22ca5du);
    if (eax) {
        frame.set(1, frame.read(0x22ca5fu, eax + 5u, 1u), 1u);
        frame.at(0x22ca62u);
        frame.flags.logic(ecx & 0xffu, 1u);
        frame.at(0x22ca64u);
    }
    if (!frame.flags.zf) {
        frame.flags.minus(frame.read(0x22ca66u, request_mode), 4u, 4u);
        frame.at(0x22ca6du);
        if (frame.flags.zf) {
            eax = frame.read(0x22ca73u, game_state);
            frame.set(1, frame.read(0x22ca78u, eax + 0x1121u, 1u), 1u);
            frame.at(0x22ca7eu);
            frame.flags.logic(ecx & 0xffu, 1u);
            frame.store(0x22ca80u, request_mode, edi);
            frame.at(0x22ca86u);
            if (frame.flags.zf) {
                edi = frame.pop_word(0x22ca8cu);
                frame.at(0x22ca8du);
                esp = frame.flags.plus(esp, 8u, 4u);
                return Decision::cinematic_accept;
            }
        }
    } else {
        eax = frame.read(0x22ca95u, request_mode);
        frame.at(0x22ca9au);
        frame.flags.minus(eax, edi, 4u);
        frame.at(0x22ca9cu);
        if (std::bit_cast<std::int32_t>(eax) > 0) {
            const auto decision = handle_active_request(frame);
            if (decision == Decision::ordinary_accept)
                return decision;
        }
    }
    edi = frame.pop_word(0x22cb86u);
    frame.at(0x22cb87u);
    esp = frame.flags.plus(esp, 8u, 4u);
    static_cast<void>(frame.pop_word(0x22cb8au));
    return Decision::returned;
}
} // namespace

NativeCampaignSaveDecisionTu15 native_campaign_save_controller_decide_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        const auto decision = decide(frame);
        abi = frame.save();
        return decision;
    } catch (...) {
        abi = frame.save();
        throw;
    }
}

NativeCampaignSaveDecisionTu15 native_campaign_save_controller_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    const auto decision = native_campaign_save_controller_decide_tu15(memory, abi, fp, services, observe);
    if (decision == Decision::returned)
        return decision;

    {
        FpScope controls(abi.floating_point.value_or(fp));
        Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
        frame.load(abi);
        try {
            if (decision == Decision::cinematic_accept) {
                const auto expected_sp = frame.gp[4] + 4u;
                frame.at(0x22ca90u);
                frame.required(0x22ca90u, 0x12e2a0u, true);
                if (frame.gp[4] != expected_sp)
                    throw std::runtime_error("Cinematic save publisher returned an unbalanced frame");
            } else {
                frame.store(0x22cb32u, request_mode, frame.gp[7]);
                frame.call(0x22cb38u, 0x22ccd0u, 0x22cb3du);
                frame.call(0x22cb3du, 0x12e2a0u, 0x22cb42u);
            }
        } catch (...) {
            abi = frame.save();
            throw;
        }
        abi = frame.save();
    }
    if (decision == Decision::ordinary_accept)
        native_campaign_save_timestamp_tail_tu15(memory, abi, fp, services, observe);
    return decision;
}

} // namespace halo2

#include "halo2/native_campaign_save_unit_state_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_object_scan.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word object_pool = 0x4ecbd0u;
constexpr Word diagnostic = 0x47c914u;
constexpr Word unit_state_return = 0x22cc08u;
constexpr Word none = 0xffffffffu;

enum class Veto { clear, unit_flags, model };

Word relative_offset(Frame &frame, Word site, Word address) {
    return std::bit_cast<std::int16_t>(std::uint16_t(frame.read(site, address, 2u)));
}

Veto check_unit(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    auto &flags = frame.flags;

    edi = frame.read(0xce6a0u, esp + 0x1cu);
    frame.at(0xce6a4u);
    ecx = edi;
    frame.at(0xce6a6u);
    ecx = flags.logic(ecx & 0xffffu, 4u);
    frame.at(0xce6acu);
    edx = ecx * 3u;
    edx = frame.read(0xce6afu, ebp + edx * 4u + 8u);

    ecx = relative_offset(frame, 0xce6b3u, edx + 0x12au);
    frame.at(0xce6bau);
    ecx = flags.plus(ecx, edx, 4u);
    flags.minus(frame.read(0xce6bcu, ecx + 0x68u), ebx, 4u);
    frame.at(0xce6bfu);
    esi = ebx;
    frame.at(0xce6c1u);
    if (!flags.zf) {
        flags.minus(frame.read(0xce6c3u, ecx), ebx, 4u);
        frame.at(0xce6c5u);
        if (!flags.zf) {
            flags.minus(frame.read(0xce6c7u, ecx + 6u, 2u), ebx & 0xffffu, 2u);
            frame.at(0xce6cbu);
            if (!flags.zf)
                esi = frame.read(0xce6cdu, ecx + 0x7cu);
        }
    }

    // Keep the original ordered tests and reloads. The third test changes
    // EDX, while either earlier exit retains the unit address there.
    ecx = relative_offset(frame, 0xce6d0u, edx + 0x346u);
    ecx = frame.read(0xce6d7u, edx + ecx + 4u);
    frame.at(0xce6dbu);
    ecx = flags.right(ecx, 22u, 4u, false);
    frame.at(0xce6deu);
    flags.logic(ecx & 1u, 1u);
    frame.at(0xce6e1u);
    if (!flags.zf)
        return Veto::unit_flags;

    ecx = relative_offset(frame, 0xce6e7u, edx + 0x346u);
    ecx = frame.read(0xce6eeu, edx + ecx + 4u);
    frame.at(0xce6f2u);
    ecx = flags.right(ecx, 26u, 4u, false);
    frame.at(0xce6f5u);
    flags.logic(ecx & 1u, 1u);
    frame.at(0xce6f8u);
    if (!flags.zf)
        return Veto::unit_flags;

    ecx = relative_offset(frame, 0xce6fau, edx + 0x346u);
    edx = frame.read(0xce701u, edx + ecx + 4u);
    frame.at(0xce705u);
    edx = flags.right(edx, 27u, 4u, false);
    frame.at(0xce708u);
    flags.logic(edx & 1u, 1u);
    frame.at(0xce70bu);
    if (!flags.zf)
        return Veto::unit_flags;

    frame.at(0xce70du);
    flags.minus(esi, 0x0c000043u, 4u);
    frame.at(0xce713u);
    if (!flags.zf) {
        frame.at(0xce715u);
        flags.minus(esi, 0x0d000042u, 4u);
        frame.at(0xce71bu);
        if (!flags.zf)
            return Veto::clear;
    }

    ecx = relative_offset(frame, 0xce71du, eax + 0x33eu);
    frame.set(2, frame.read(0xce724u, eax + ecx, 1u), 1u);
    frame.at(0xce727u);
    frame.set(2, flags.right(frame.reg(2, 1u), 2u, 1u, false), 1u);
    frame.at(0xce72au);
    flags.logic(frame.reg(2, 1u) & 1u, 1u);
    frame.at(0xce72du);
    if (!flags.zf)
        return Veto::clear;

    ecx = relative_offset(frame, 0xce72fu, eax + 0x12au);
    flags.logic(frame.read(0xce736u, eax + ecx + 0x6cu, 1u) & 1u, 1u);
    frame.at(0xce73bu);
    return flags.zf ? Veto::model : Veto::clear;
}

bool unit_state_veto(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    auto &flags = frame.flags;
    frame.at(0xce650u);
    esp = flags.minus(esp, 0x14u, 4u);
    frame.push_word(0xce653u, ebx);
    frame.push_word(0xce654u, ebp);
    frame.push_word(0xce655u, esi);
    frame.push_word(0xce656u, edi);
    frame.at(0xce657u);
    const auto scan = eax = esp + 0x14u;
    frame.at(0xce65bu);
    ebx = flags.logic(none, 4u);
    frame.push_word(0xce65eu, scan);
    frame.store(0xce65fu, scan + 0xcu, 0x86868686u);
    frame.store(0xce667u, scan, 3u);
    frame.at(0xce66fu);
    w(frame.memory, frame.observe, 0xce66fu, scan + 4u, 1u, 1u);
    frame.at(0xce674u);
    w(frame.memory, frame.observe, 0xce674u, scan + 6u, 2u, 0u);
    frame.store(0xce67bu, scan + 8u, ebx);
    frame.push_word(0xce67fu, 0xce684u);
    native_object_scan_detail::run_source_abi(frame);
    frame.at(0xce684u);
    flags.logic(eax, 4u);
    frame.store(0xce686u, esp + 0x10u, eax);
    frame.at(0xce68au);

    auto veto = Veto::clear;
    if (eax) {
        ecx = frame.read(0xce690u, object_pool);
        ebp = frame.read(0xce696u, ecx + 0x44u);
        frame.at(0xce699u);
        for (;;) {
            veto = check_unit(frame);
            if (veto != Veto::clear)
                break;
            frame.at(0xce73du);
            edx = esp + 0x14u;
            frame.push_word(0xce741u, edx);
            frame.push_word(0xce742u, 0xce747u);
            native_object_scan_detail::run_source_abi(frame);
            frame.at(0xce747u);
            flags.logic(eax, 4u);
            frame.store(0xce749u, esp + 0x10u, eax);
            frame.at(0xce74du);
            if (!eax)
                break;
        }
    }

    Word epilogue = 0xce753u;
    if (veto == Veto::model) {
        eax = frame.read(0xce75fu, esp + 0x28u);
        frame.store(0xce763u, eax, edi);
        epilogue = 0xce765u;
    } else if (veto == Veto::unit_flags) {
        ecx = frame.read(0xce771u, esp + 0x28u);
        frame.store(0xce775u, ecx, edi);
        epilogue = 0xce777u;
    }
    edi = frame.pop_word(epilogue);
    esi = frame.pop_word(epilogue + 1u);
    ebp = frame.pop_word(epilogue + 2u);
    frame.at(epilogue + 3u);
    const bool vetoed = veto != Veto::clear;
    frame.set(0, vetoed ? 1u : flags.logic(0u, 1u), 1u);
    ebx = frame.pop_word(epilogue + 5u);
    frame.at(epilogue + 6u);
    esp = flags.plus(esp, 0x14u, 4u);
    frame.finish(epilogue + 9u, unit_state_return, 4u);
    return vetoed;
}
} // namespace

void native_campaign_save_unit_state_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        unit_state_veto(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

NativeCampaignSaveUnitStateStageTu15 native_campaign_save_unit_state_stage_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    bool veto{};
    try {
        frame.push_word(0x22cbfeu, diagnostic);
        frame.push_word(0x22cc03u, unit_state_return);
        veto = unit_state_veto(frame);
        frame.at(unit_state_return);
        frame.flags.logic(frame.reg(0, 1u), 1u);
        frame.at(0x22cc0au);
        if (veto) {
            frame.at(0x22cc61u);
            frame.set(3, frame.flags.logic(0u, 1u), 1u);
            frame.at(0x22cc63u);
            frame.set(0, frame.reg(3, 1u), 1u);
            frame.gp[3] = frame.pop_word(0x22cc65u);
            static_cast<void>(frame.pop_word(0x22cc66u));
        }
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return veto ? NativeCampaignSaveUnitStateStageTu15::unit_state_veto
                : NativeCampaignSaveUnitStateStageTu15::next_safety_pending;
}
} // namespace halo2

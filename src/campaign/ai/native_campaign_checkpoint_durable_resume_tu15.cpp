#include "halo2/native_campaign_checkpoint_durable_resume_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_stack_probe_abi.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word caller_return = 0x191ee2u;
constexpr Word metadata_size = 0x1288u;
constexpr Word payload_size = 0x3fe000u;

bool read_and_check_metadata(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    frame.at(0x126bcbu);
    eax = esp + 4u;
    frame.push_word(0x126bcfu, eax);
    frame.at(0x126bd0u);
    eax = payload_size;
    frame.at(0x126bd5u);
    ecx = metadata_size;
    frame.at(0x126bdau);
    edi = esi;
    frame.call(0x126bdcu, 0x1272a0u, 0x126be1u, 4u);
    frame.at(0x126be1u);
    frame.flags.logic(eax & 255u, 1u);
    frame.at(0x126be3u);
    if (frame.flags.zf) return false;

    frame.at(0x126be9u);
    eax = esp + 4u;
    frame.call(0x126bedu, 0x127030u, 0x126bf2u);
    frame.at(0x126bf2u);
    frame.flags.logic(eax & 255u, 1u);
    frame.at(0x126bf4u);
    return !frame.flags.zf;
}

void restore_compatible_game(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    frame.call(0x126bfbu, 0x5a080u, 0x126c00u);
    eax = frame.read(0x126c00u, 0x4f3218u);
    frame.at(0x126c05u);
    frame.flags.logic(eax, 4u);
    ecx = frame.read(0x126c07u, 0x4f2964u);
    frame.at(0x126c0du);
    ebx = 1u;
    const auto publish = [&](Word site, Word address) {
        frame.at(site);
        w(frame.memory, frame.observe, site, address, 1u, 1u);
    };
    publish(0x126c12u, esp + 0x13cu);
    publish(0x126c19u, ecx + 0x134u);
    frame.at(0x126c1fu);
    if (frame.flags.zf) return;

    frame.set(1, frame.read(0x126c21u, eax + 0x1120u, 1u), 1u);
    frame.at(0x126c27u);
    frame.flags.logic(ecx & 255u, 1u);
    frame.at(0x126c29u);
    if (frame.flags.zf) return;

    frame.at(0x126c2bu);
    edx = esp + 0x138u;
    frame.push_word(0x126c32u, edx);
    frame.at(0x126c33u);
    eax = frame.flags.plus(eax, 8u, 4u);
    frame.push_word(0x126c36u, eax);
    frame.call(0x126c37u, 0x13af80u, 0x126c3cu, 8u);
    frame.at(0x126c3cu);
    frame.flags.logic(eax & 255u, 1u);
    frame.at(0x126c3eu);
    if (frame.flags.zf) return;

    eax = frame.read(0x126c40u, esp + 0x1250u);
    frame.push_word(0x126c47u, ebx);
    frame.push_word(0x126c48u, eax);
    frame.call(0x126c49u, 0x11e8e0u, 0x126c4eu, 8u);
    frame.at(0x126c4eu);
    frame.flags.logic(eax & 255u, 1u);
    frame.at(0x126c50u);
    if (frame.flags.zf) return;

    ecx = frame.read(0x126c52u, 0x4f2964u);
    frame.push_word(0x126c58u, ecx);
    frame.at(0x126c59u);
    edi = esp + 0xcu;
    frame.call(0x126c5du, 0x1270a0u, 0x126c62u, 4u);
    frame.at(0x126c62u);
    frame.flags.logic(eax & 255u, 1u);
    frame.at(0x126c64u);
    if (frame.flags.zf) return;

    frame.at(0x126c66u);
    ebx = 0xcu;
    frame.call(0x126c6bu, 0x19ded0u, 0x126c70u);
    edx = frame.read(0x126c70u, 0x4f2950u);
    frame.at(0x126c76u);
    ecx = payload_size;
    frame.at(0x126c7bu);
    edi = esi;
    frame.call(0x126c7du, 0x127310u, 0x126c82u);
    frame.call(0x126c82u, 0x19def0u, 0x126c87u);
    frame.call(0x126c87u, 0x126930u, 0x126c8cu);
    publish(0x126c8cu, 0x4f2968u);
}

} // namespace

void native_campaign_checkpoint_durable_resume_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if (r(memory, abi.gp[4], 4u) != caller_return)
        throw std::runtime_error("Durable checkpoint resume requires the original 191EDD caller");

    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        frame.at(0x126bc0u);
        frame.gp[0] = metadata_size;
        frame.push_word(0x126bc5u, 0x126bcau);
        native_stack_probe_detail::run_admitted(frame, [&](auto &, Word pc) { frame.at(pc); });
        frame.push_word(0x126bcau, frame.gp[7]);
        if (read_and_check_metadata(frame)) {
            frame.push_word(0x126bfau, frame.gp[3]);
            restore_compatible_game(frame);
            frame.gp[3] = frame.pop_word(0x126c93u);
        }
        frame.gp[7] = frame.pop_word(0x126c94u);
        frame.at(0x126c95u);
        frame.gp[4] = frame.flags.plus(frame.gp[4], metadata_size, 4u);
        frame.finish(0x126c9bu, caller_return);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace halo2

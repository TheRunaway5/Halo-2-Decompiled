#include "halo2/native_campaign_save_timestamp_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word clock_cell = 0x51df54u;
constexpr Word timer_cell = 0x52d688u;

} // namespace

void native_campaign_save_timestamp_tail_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    try {
        ecx = frame.read(0x22cb42u, clock_cell);
        edx = frame.read(0x22cb48u, ecx + 8u);
        eax = frame.read(0x22cb4bu, timer_cell);
        esi = frame.pop_word(0x22cb50u);
        ebx = frame.pop_word(0x22cb51u);
        frame.store(0x22cb52u, eax, edx);
        edi = frame.pop_word(0x22cb54u);
        frame.at(0x22cb55u);
        esp = frame.flags.plus(esp, 8u, 4u);
        static_cast<void>(frame.pop_word(0x22cb58u));
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

void native_campaign_publish_accepted_save_timestamp_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRecordObserver &observe) {
    const auto clock = r(memory, clock_cell);
    const auto tick = r(memory, clock + 8u);
    const auto destination = r(memory, timer_cell);
    w(memory, observe, 0x22cb52u, destination, 4u, tick);
}

} // namespace halo2

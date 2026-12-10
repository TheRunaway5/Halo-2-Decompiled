#include "halo2/native_campaign_checkpoint_staging_release_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "native_campaign_checkpoint_resource_retire_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word live_buffer = 0x50ebbcu;
constexpr Word transfer_ready = 0x50ebc0u;
constexpr Word transferred_size = 0x50ebc4u;
constexpr Word transfer_slot = 0x50ebc8u;
constexpr Word slot_result = 0x50ebcau;
constexpr Word requested_size = 0x50ebb8u;

void finish_release(Frame &s, Word site) {
    static_cast<void>(s.pop_word(site));
    s.gp[4] += 8u;
}

void publish_and_release(Frame &s, Word delta) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    // 21BB50 uses the same publication sequence 0x61 bytes earlier.
    ecx = s.read(0x21bbbau - delta, requested_size);
    eax = s.read(0x21bbc0u - delta, transferred_size);
    edx = Word(std::bit_cast<std::int16_t>(std::uint16_t(s.read(0x21bbc5u - delta, transfer_slot, 2u))));
    s.at(0x21bbccu - delta);
    s.flags.minus(eax, ecx, 4u);
    s.at(0x21bbceu - delta);
    s.set(1, s.flags.zf, 1u);
    s.push_word(0x21bbd1u - delta, esi);
    s.at(0x21bbd2u - delta);
    w(s.memory, s.observe, 0x21bbd2u - delta, slot_result + edx, 1u, ecx);
    esi = s.read(0x21bbd8u - delta, live_buffer);
    s.push_word(0x21bbdeu - delta, 0x21bbe3u - delta);
    native_campaign_checkpoint_resource_retire_tu15::retire(s, 0x21bbe3u - delta);
    s.store(0x21bbe3u - delta, live_buffer, 0u);
    esi = s.pop_word(0x21bbedu - delta);
}

void complete_staging(Frame &s) {
    s.set(0, s.read(0x21bb50u, transfer_ready, 1u), 1u);
    s.at(0x21bb55u);
    s.flags.logic(s.gp[0] & 0xffu, 1u);
    s.at(0x21bb57u);
    if (!s.flags.zf)
        publish_and_release(s, 0x61u);
    finish_release(s, 0x21bb8du);
}

void release_staging(Frame &s) {
    auto &eax = s.gp[0];
    auto &flags = s.flags;
    eax = s.read(0x21bb90u, live_buffer);
    s.at(0x21bb95u);
    flags.logic(eax, 4u);
    s.at(0x21bb97u);
    if (flags.zf) {
        finish_release(s, 0x21bbeeu);
        return;
    }
    s.at(0x21bb99u);
    for (;;) {
        s.set(0, s.read(0x21bba0u, transfer_ready, 1u), 1u);
        s.at(0x21bba5u);
        flags.logic(eax & 0xffu, 1u);
        s.at(0x21bba7u);
        if (!flags.zf)
            break;
        s.call(0x21bba9u, 0x2dbf74u, 0x21bbaeu);
        eax = s.read(0x21bbaeu, live_buffer);
        s.at(0x21bbb3u);
        flags.logic(eax, 4u);
        s.at(0x21bbb5u);
        if (flags.zf) {
            // The wait may have run the same completion on another owner.
            finish_release(s, 0x21bbb7u);
            return;
        }
    }
    publish_and_release(s, 0u);
    finish_release(s, 0x21bbeeu);
}

void run_staging(void (*owner)(Frame &), SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        owner(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace

void native_campaign_checkpoint_staging_release_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run_staging(release_staging, memory, abi, fp, services, observe);
}

void native_campaign_checkpoint_staging_complete_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run_staging(complete_staging, memory, abi, fp, services, observe);
}

} // namespace halo2

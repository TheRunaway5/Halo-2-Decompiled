#include "halo2/native_campaign_checkpoint_read_payload_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word caller_return = 0x126c82u;
constexpr Word request_space = 0x10cu;

bool read_completed(Frame &frame, Word load, Word test, Word branch) {
    frame.set(0, frame.read(load, frame.gp[4], 1u), 1u);
    frame.at(test);
    frame.flags.logic(frame.gp[0] & 0xffu, 1u);
    frame.at(branch);
    return !frame.flags.zf;
}

void read_payload(Frame &frame) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = frame.gp;
    frame.at(0x127310u);
    esp = frame.flags.minus(esp, request_space, 4u);
    frame.at(0x127316u);
    eax = esp;
    frame.push_word(0x127319u, eax);
    frame.push_word(0x12731au, ecx);
    frame.push_word(0x12731bu, edx);
    frame.push_word(0x12731cu, 0u);
    frame.push_word(0x12731eu, 0u);
    frame.call(0x127320u, 0x21dec0u, 0x127325u, 20u);
    frame.at(0x127325u);
    frame.flags.logic(eax & 0xffu, 1u);
    frame.at(0x127327u);
    if (!frame.flags.zf && !read_completed(frame, 0x127329u, 0x12732cu, 0x12732eu) &&
        !read_completed(frame, 0x127330u, 0x127333u, 0x127335u)) {
        do {
            frame.call(0x127337u, 0x2dbf74u, 0x12733cu);
            frame.call(0x12733cu, 0x128870u, 0x127341u);
        } while (!read_completed(frame, 0x127341u, 0x127344u, 0x127346u));
    }
    frame.at(0x127348u);
    esp = frame.flags.plus(esp, request_space, 4u);
    frame.finish(0x12734eu, caller_return);
}

} // namespace

void native_campaign_checkpoint_read_payload_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if (r(memory, abi.gp[4], 4u) != caller_return)
        throw std::runtime_error("Checkpoint payload read requires the original 126C7D caller");

    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        read_payload(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace halo2

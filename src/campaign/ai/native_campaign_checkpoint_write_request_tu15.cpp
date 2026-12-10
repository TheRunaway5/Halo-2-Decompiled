#include "halo2/native_campaign_checkpoint_write_request_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word submitted_count = 0x4ef1c0u;
constexpr Word write_worker = 0x1aabc0u;
constexpr Word descriptor_size = 0x28u;

void publish_write_request(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    edx = s.read(0x1aacd6u, esp + 0x48u);
    s.at(0x1aacdau);
    edi = eax + 8u;
    s.at(0x1aacddu);
    ecx = descriptor_size / 4u;
    s.at(0x1aace2u);
    esi = esp + 8u;
    const Word stride = (s.other_flags & 0x400u) ? 0u - 4u : 4u;
    while (ecx) {
        const auto value = s.read(0x1aace6u, esi);
        if (s.observe) {
            w(s.memory, [&](const auto &event) {
                edi += stride;
                esi += stride;
                --ecx;
                s.observe(event);
            }, 0x1aace6u, edi, 4u, value);
        } else {
            w(s.memory, {}, 0x1aace6u, edi, 4u, value);
            edi += stride;
            esi += stride;
            --ecx;
        }
    }

    ecx = s.read(0x1aace8u, esp + 0x4cu);
    s.store(0x1aacecu, eax + 0x38u, ebx);
    s.store(0x1aacefu, eax, ecx);
    s.store(0x1aacf1u, eax + 0x34u, write_worker);
    s.store(0x1aacf8u, eax + 0x30u, edx);
    s.call(0x1aacfbu, 0x123380u, 0x1aad00u);
    edi = s.pop_word(0x1aad00u);
    esi = s.pop_word(0x1aad01u);
    s.at(0x1aad02u);
    esp = s.flags.plus(esp, descriptor_size, 4u);
    static_cast<void>(s.pop_word(0x1aad05u));
    esp += 28u;
}

void prepare_write_request(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    const Word entry = esp;
    s.at(0x1aac60u);
    const Word descriptor = esp = s.flags.minus(esp, descriptor_size, 4u);
    s.at(0x1aac63u);
    s.flags.logic(eax, 4u);
    s.at(0x1aac65u);
    if (!s.flags.zf)
        s.store(0x1aac67u, eax, 0u);

    edx = s.read(0x1aac6du, entry + 4u);
    s.at(0x1aac71u);
    ecx = s.flags.logic(0u, 4u);
    s.store(0x1aac73u, descriptor, ecx);
    for (Word offset = 4u; offset < descriptor_size; offset += 4u)
        s.store(0x1aac72u + offset, descriptor + offset, ecx);
    ecx = s.read(0x1aac9au, entry + 8u);
    s.store(0x1aac9eu, descriptor, edx);
    edx = s.read(0x1aaca1u, entry + 12u);
    s.store(0x1aaca5u, descriptor + 0x10u, eax);
    eax = s.read(0x1aaca9u, submitted_count);
    s.push_word(0x1aacaeu, esi);
    s.store(0x1aacafu, descriptor + 4u, ecx);
    ecx = s.read(0x1aacb3u, entry + 16u);
    s.store(0x1aacb7u, descriptor + 8u, edx);
    edx = s.read(0x1aacbbu, entry + 20u);
    s.at(0x1aacbfu);
    eax = s.flags.increment(eax, 4u, false);
    s.store(0x1aacc0u, submitted_count, eax);
    s.push_word(0x1aacc5u, edi);
    s.store(0x1aacc6u, descriptor + 0xcu, ecx);
    s.store(0x1aaccau, descriptor + 0x18u, edx);
    s.at(0x1aacceu);
    w(s.memory, s.observe, 0x1aacceu, ebx, 1u, 0u);
    s.call(0x1aacd1u, 0x123270u, 0x1aacd6u);
    publish_write_request(s);
}

} // namespace

void native_campaign_checkpoint_write_request_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe,
    NativeCheckpointWriteRequestPhaseTu15 phase) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        switch (phase) {
        case NativeCheckpointWriteRequestPhaseTu15::begin: prepare_write_request(frame); break;
        case NativeCheckpointWriteRequestPhaseTu15::record_acquired: publish_write_request(frame); break;
        }
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace halo2

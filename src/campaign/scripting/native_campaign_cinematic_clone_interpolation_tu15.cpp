#include "halo2/native_campaign_cinematic_clone_interpolation_tu15.hpp"

#include "native_campaign_cinematic_clone_internal_tu15.hpp"
#include "gameplay/objects/native_tu15_observed_wake_chain.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
constexpr Word none = UINT32_MAX;
constexpr Word call_site = 0xb9708u;
constexpr Word entry = 0xbc380u;
constexpr Word continuation = 0xb970du;

void decline_zero_time_interpolation(Frame &frame) {
    auto &g = frame.gp;
    frame.push_word(0x1d38a0u, g[ebx]);
    frame.push_word(0x1d38a1u, g[esi]);
    frame.at(0x1d38a2u);
    g[esi] = g[eax];
    frame.at(0x1d38a4u);
    g[ebx] = frame.flags.logic(0u, 4u);
    frame.at(0x1d38a6u);
    frame.flags.minus(g[esi], g[ebx], 4u);
    frame.at(0x1d38a8u);
    if (!frame.flags.zf && frame.flags.sf == frame.flags.of) {
        frame.xmm[1] = frame.scalar(0x1d38aau, g[esp] + 0x10u);
        frame.flags.scalar_compare(frame.xmm[1], frame.scalar(0x1d38b0u, 0x46a0e8u), false);
        frame.at(0x1d38b7u);
        if (!frame.flags.cf && !frame.flags.zf)
            throw std::runtime_error("Cinematic clone interpolation requires its original zero duration");
    }
    g[esi] = frame.pop_word(0x1d391eu);
    frame.at(0x1d391fu);
    frame.set(eax, 0u, 1u);
    g[ebx] = frame.pop_word(0x1d3921u);
    frame.finish(0x1d3922u, 0xbc3f1u, 16u);
}

void run_zero_time_interpolation(Frame &frame) {
    auto &g = frame.gp;
    g[ecx] = frame.read(0xbc380u, 0x4ecbd0u);
    g[edx] = frame.read(0xbc386u, g[ecx] + 0x44u);
    frame.at(0xbc389u);
    g[eax] = g[esi];
    frame.at(0xbc38bu);
    g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4u);
    frame.at(0xbc390u);
    g[eax] *= 3u;
    g[ecx] = frame.read(0xbc393u, g[edx] + g[eax] * 4u + 8u);
    frame.at(0xbc397u);
    g[eax] = frame.flags.logic(none, 4u);
    frame.flags.minus(frame.read(0xbc39au, g[ecx] + 0x112u, 2u), g[eax] & 0xffffu, 2u);
    frame.at(0xbc3a1u);
    if (!frame.flags.zf) {
        g[edx] = frame.read(0xbc3a3u, g[ecx]);
        frame.at(0xbc3a5u);
        g[edx] = frame.flags.logic(g[edx] & 0xffffu, 4u);
        frame.push_word(0xbc3abu, g[edi]);
        g[edi] = frame.read(0xbc3acu, 0x4f0414u);
        frame.at(0xbc3b2u);
        g[edx] = frame.flags.shift(g[edx], 4u, 4u);
        g[edx] = frame.read(0xbc3b5u, g[edx] + g[edi] + 8u);
        frame.flags.minus(frame.read(0xbc3b9u, g[edx] + 0x38u), g[eax], 4u);
        g[edi] = frame.pop_word(0xbc3bcu);
        frame.at(0xbc3bdu);
        if (!frame.flags.zf) {
            g[eax] = std::int16_t(frame.read(0xbc3bfu, g[ecx] + 0x112u, 2u));
            g[edx] = std::int16_t(frame.read(0xbc3c6u, g[ecx] + 0x10eu, 2u));
            frame.at(0xbc3cdu);
            g[eax] = frame.flags.plus(g[eax], g[ecx], 4u);
            frame.push_word(0xbc3cfu, g[eax]);
            g[eax] = std::int16_t(frame.read(0xbc3d0u, g[ecx] + 0x110u, 2u));
            frame.at(0xbc3d7u);
            g[edx] = frame.flags.plus(g[edx], g[ecx], 4u);
            frame.push_word(0xbc3d9u, g[edx]);
            g[edx] = frame.read(0xbc3dau, g[esp] + 0xcu);
            frame.push_word(0xbc3deu, g[edx]);
            g[edx] = std::int16_t(frame.read(0xbc3dfu, g[ecx] + 0x12au, 2u));
            frame.at(0xbc3e6u);
            g[edx] = frame.flags.plus(g[edx], g[ecx], 4u);
            frame.at(0xbc3e8u);
            g[eax] = frame.flags.right(g[eax], 5u, 4u, false);
            frame.push_word(0xbc3ebu, g[edx]);
            frame.push_word(0xbc3ecu, 0xbc3f1u);
            decline_zero_time_interpolation(frame);
            frame.at(0xbc3f1u);
            g[eax] = g[esi];
            frame.push_word(0xbc3f3u, 0xbc3f8u);
            native_tu15_observed_wake_chain::wake(frame);
        }
    }
    frame.finish(0xbc3f8u, continuation, 4u);
}
} // namespace

bool native_campaign_clone_scale_zero_time_interpolation_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    if (call.tail || call.instruction != call_site || call.target != entry)
        return false;
    const auto sp = abi.gp[esp];
    if (sp < 0x20u || sp > none - 8u || r(memory, sp, 4u) != continuation ||
        r(memory, sp + 4u, 4u) != 0u || abi.gp[esi] == none || abi.active_mmx)
        throw std::runtime_error("Cinematic clone interpolation requires its original zero-duration caller frame");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        run_zero_time_interpolation(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}
} // namespace halo2

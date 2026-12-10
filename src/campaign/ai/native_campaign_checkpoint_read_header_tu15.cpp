#include "halo2/native_campaign_checkpoint_read_header_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word local_bytes = 0x10cu;
constexpr Word caller_return = 0x126be1u;

void submit_header_read(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x1272a0u);
    esp = s.flags.minus(esp, local_bytes, 4u);
    s.push_word(0x1272a6u, ebx);
    s.at(0x1272a7u);
    edx = esp + 4u;
    s.push_word(0x1272abu, edx);
    s.at(0x1272acu);
    eax = s.flags.minus(eax, ecx, 4u);
    s.push_word(0x1272aeu, eax);
    eax = s.read(0x1272afu, esp + 0x11cu);
    s.push_word(0x1272b6u, 0u);
    s.push_word(0x1272b8u, ecx);
    s.push_word(0x1272b9u, eax);
    s.at(0x1272bau);
    s.set(3, s.flags.logic(0u, 1u), 1u);
    s.call(0x1272bcu, 0x21dec0u, 0x1272c1u, 20u);
}

bool read_completed(Frame &s, Word read_site, Word test_site, Word branch_site) {
    s.set(0, s.read(read_site, s.gp[4] + 4u, 1u), 1u);
    s.at(test_site);
    s.flags.logic(s.gp[0] & 0xffu, 1u);
    s.at(branch_site);
    return !s.flags.zf;
}

void finish_header_read(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x1272c1u);
    s.flags.logic(eax & 0xffu, 1u);
    s.at(0x1272c3u);
    if (s.flags.zf) {
        s.at(0x1272f5u);
        s.set(0, ebx & 0xffu, 1u);
        ebx = s.pop_word(0x1272f7u);
        s.at(0x1272f8u);
        esp = s.flags.plus(esp, local_bytes, 4u);
        s.finish(0x1272feu, caller_return, 4u);
        return;
    }

    if (!read_completed(s, 0x1272c5u, 0x1272c9u, 0x1272cbu) &&
        !read_completed(s, 0x1272cdu, 0x1272d1u, 0x1272d3u)) {
        do {
            s.call(0x1272d5u, 0x2dbf74u, 0x1272dau);
            s.call(0x1272dau, 0x128870u, 0x1272dfu);
        } while (!read_completed(s, 0x1272dfu, 0x1272e3u, 0x1272e5u));
    }
    s.set(0, s.read(0x1272e7u, esp + 6u, 1u), 1u);
    ebx = s.pop_word(0x1272ebu);
    s.at(0x1272ecu);
    esp = s.flags.plus(esp, local_bytes, 4u);
    s.finish(0x1272f2u, caller_return, 4u);
}

} // namespace

void native_campaign_checkpoint_read_header_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe,
    NativeCheckpointReadHeaderPhaseTu15 phase) {
    const auto entry = abi.gp[4] + (phase == NativeCheckpointReadHeaderPhaseTu15::begin ? 0u : local_bytes + 4u);
    if (r(memory, entry, 4u) != caller_return)
        throw std::runtime_error("Checkpoint header read requires the original 126BDC caller");

    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        if (phase == NativeCheckpointReadHeaderPhaseTu15::begin)
            submit_header_read(frame);
        finish_header_read(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace halo2

#include "halo2/native_campaign_checkpoint_write_progress_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word file = 0x00u;
constexpr Word buffer = 0x04u;
constexpr Word total = 0x08u;
constexpr Word position = 0x0cu;
constexpr Word count_output = 0x10u;
constexpr Word progress = 0x14u;
constexpr Word close_on_finish = 0x18u;
constexpr Word chunk_limit = 0x47b14cu;

void finish_write(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.flags.logic(s.read(0x1aac3bu, esi + close_on_finish, 1u) & 1u, 1u);
    s.at(0x1aac3fu);
    edi = 1u;
    s.at(0x1aac44u);
    if (!s.flags.zf) {
        ecx = s.read(0x1aac46u, esi + file);
        s.push_word(0x1aac48u, ecx);
        s.call(0x1aac49u, 0x2dc5a0u, 0x1aac4eu, 4u);
    }
    s.at(0x1aac4eu);
    eax = edi;
    edi = s.pop_word(0x1aac50u);
    esi = s.pop_word(0x1aac51u);
    ebx = s.pop_word(0x1aac52u);
    ecx = s.pop_word(0x1aac53u);
    static_cast<void>(s.pop_word(0x1aac54u));
    esp += 4u;
}

void account_for_write(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x1aac15u, esp + 0xcu);
    edx = s.read(0x1aac19u, esi + position);
    ecx = s.read(0x1aac1cu, esi + progress);
    s.at(0x1aac1fu);
    edx = s.flags.plus(edx, eax, 4u);
    s.at(0x1aac21u);
    ecx = s.flags.plus(ecx, eax, 4u);
    s.store(0x1aac23u, esi + position, edx);
    s.flags.minus(s.read(0x1aac26u, esi + total), ecx, 4u);
    s.store(0x1aac29u, esi + progress, ecx);
    s.at(0x1aac2cu);
    if (!s.flags.zf) {
        s.at(0x1aac2eu);
        s.flags.minus(eax, edi, 4u);
        s.at(0x1aac30u);
        if (!s.flags.cf) {
            edi = s.pop_word(0x1aac57u);
            esi = s.pop_word(0x1aac58u);
            s.at(0x1aac59u);
            eax = ebx;
            ebx = s.pop_word(0x1aac5bu);
            ecx = s.pop_word(0x1aac5cu);
            static_cast<void>(s.pop_word(0x1aac5du));
            esp += 4u;
            return;
        }
    }
    eax = s.read(0x1aac32u, esi + count_output);
    s.at(0x1aac35u);
    s.flags.minus(eax, ebx, 4u);
    s.at(0x1aac37u);
    if (!s.flags.zf)
        s.store(0x1aac39u, eax, ecx);
    finish_write(s);
}

void write_chunk(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x1aabe8u);
    s.flags.minus(eax, 0xffffffffu, 4u);
    s.at(0x1aabebu);
    if (s.flags.zf) {
        finish_write(s);
        return;
    }
    ecx = s.read(0x1aabedu, esi + progress);
    eax = s.read(0x1aabf0u, esi + total);
    edi = s.read(0x1aabf3u, chunk_limit);
    edx = s.read(0x1aabf9u, esi + buffer);
    s.at(0x1aabfcu);
    eax = s.flags.minus(eax, ecx, 4u);
    s.at(0x1aabfeu);
    s.flags.minus(eax, edi, 4u);
    s.at(0x1aac00u);
    if (s.flags.cf || s.flags.zf)
        edi = eax;
    s.push_word(0x1aac03u, ebx);
    s.at(0x1aac04u);
    eax = esp + 0x10u;
    s.push_word(0x1aac08u, eax);
    eax = s.read(0x1aac09u, esi + file);
    s.push_word(0x1aac0bu, edi);
    s.at(0x1aac0cu);
    edx = s.flags.plus(edx, ecx, 4u);
    s.push_word(0x1aac0eu, edx);
    s.push_word(0x1aac0fu, eax);
    s.call(0x1aac10u, 0x2dc21eu, 0x1aac15u, 20u);
    account_for_write(s);
}

void seek_write_position(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(0x1aabc0u, ecx);
    s.push_word(0x1aabc1u, ebx);
    s.push_word(0x1aabc2u, esi);
    esi = s.read(0x1aabc3u, esp + 0x10u);
    eax = s.read(0x1aabc7u, esi + position);
    ecx = s.read(0x1aabcau, esi + file);
    s.push_word(0x1aabccu, edi);
    s.at(0x1aabcdu);
    ebx = s.flags.logic(0u, 4u);
    s.push_word(0x1aabcfu, ebx);
    s.at(0x1aabd0u);
    edx = esp + 0x18u;
    s.push_word(0x1aabd4u, edx);
    s.push_word(0x1aabd5u, eax);
    s.push_word(0x1aabd6u, ecx);
    s.store(0x1aabd7u, esp + 0x1cu, 0xffffffffu);
    s.store(0x1aabdfu, esp + 0x24u, ebx);
    s.call(0x1aabe3u, 0x2dc378u, 0x1aabe8u, 16u);
    write_chunk(s);
}

} // namespace

void native_campaign_checkpoint_write_progress_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe,
    NativeCheckpointWriteProgressPhaseTu15 phase) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        switch (phase) {
        case NativeCheckpointWriteProgressPhaseTu15::begin: seek_write_position(frame); break;
        case NativeCheckpointWriteProgressPhaseTu15::seek_returned: write_chunk(frame); break;
        case NativeCheckpointWriteProgressPhaseTu15::write_returned: account_for_write(frame); break;
        }
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace halo2

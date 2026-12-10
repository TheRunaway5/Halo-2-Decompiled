#include "halo2/native_campaign_checkpoint_file_publish_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word source_buffer = 0x50ebb4u;
constexpr Word requested_size = 0x50ebb8u;
constexpr Word staging_buffer = 0x50ebbcu;
constexpr Word transfer_ready = 0x50ebc0u;
constexpr Word transferred_size = 0x50ebc4u;
constexpr Word staging_slot = 0x50ebc8u;
constexpr Word slot_result = 0x50ebcau;
constexpr Word slot_handles = 0x50ebd0u;

void store(Frame &s, Word pc, Word address, unsigned width, Word value) {
    s.at(pc);
    w(s.memory, s.observe, pc, address, width, value);
}

void copy_staging_bytes(Frame &s, Word site, Word width) {
    auto &remaining = s.gp[1];
    auto &source = s.gp[6];
    auto &destination = s.gp[7];
    const Word stride = (s.other_flags & 0x400u) ? 0u - width : width;
    const auto advance = [&] {
        source += stride;
        destination += stride;
        --remaining;
    };
    if (!remaining)
        s.at(site);
    while (remaining) {
        const auto value = s.read(site, source, width);
        if (s.observe) {
            w(s.memory, [&](const auto &event) {
                advance();
                s.observe(event);
            }, site, destination, width, value);
        } else {
            w(s.memory, {}, site, destination, width, value);
            advance();
        }
    }
}

void wait_for_direct_write(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.set(0, s.read(0x21bcaau, transfer_ready, 1u), 1u);
    s.at(0x21bcafu);
    s.flags.logic(eax & 0xffu, 1u);
    s.at(0x21bcb1u);
    if (s.flags.zf) {
        // The worker can publish completion between these two original reads.
        s.set(0, s.read(0x21bcb3u, transfer_ready, 1u), 1u);
        s.at(0x21bcb8u);
        s.flags.logic(eax & 0xffu, 1u);
        s.at(0x21bcbau);
        if (s.flags.zf) {
            s.at(0x21bcbcu);
            do {
                s.call(0x21bcc0u, 0x2dbf74u, 0x21bcc5u);
                s.call(0x21bcc5u, 0x128870u, 0x21bccau);
                s.set(0, s.read(0x21bccau, transfer_ready, 1u), 1u);
                s.at(0x21bccfu);
                s.flags.logic(eax & 0xffu, 1u);
                s.at(0x21bcd1u);
            } while (s.flags.zf);
        }
    }
    ecx = s.read(0x21bcd3u, requested_size);
    eax = s.read(0x21bcd9u, transferred_size);
    s.at(0x21bcdeu);
    s.flags.minus(eax, ecx, 4u);
    s.at(0x21bce0u);
    s.set(1, s.flags.zf, 1u);
    store(s, 0x21bce3u, slot_result + ebp, 1u, ecx);
}

void finish_submission(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    eax = s.read(0x21bca0u, staging_buffer);
    s.at(0x21bca5u);
    s.flags.logic(eax, 4u);
    ebx = s.pop_word(0x21bca7u);
    s.at(0x21bca8u);
    if (s.flags.zf)
        wait_for_direct_write(s);
    esi = s.pop_word(0x21bce9u);
    ebp = s.pop_word(0x21bceau);
    static_cast<void>(s.pop_word(0x21bcebu));
}

void submit_with_allocation(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.at(0x21bc39u);
    s.flags.logic(eax, 4u);
    store(s, 0x21bc3bu, staging_slot, 2u, esi);
    esi = s.read(0x21bc42u, source_buffer);
    s.store(0x21bc48u, staging_buffer, eax);
    s.at(0x21bc4du);
    ecx = esi;
    s.at(0x21bc4fu);
    edx = 3u;
    s.at(0x21bc54u);
    if (!s.flags.zf) {
        ecx = s.read(0x21bc56u, requested_size);
        s.at(0x21bc5cu);
        edx = ecx;
        s.push_word(0x21bc5eu, edi);
        s.at(0x21bc5fu);
        ecx = s.flags.right(ecx, 2u, 4u, false);
        s.at(0x21bc62u);
        edi = eax;
        copy_staging_bytes(s, 0x21bc64u, 4u);
        s.at(0x21bc66u);
        ecx = edx;
        s.at(0x21bc68u);
        ecx = s.flags.logic(ecx & 3u, 4u);
        copy_staging_bytes(s, 0x21bc6bu, 1u);
        ecx = s.read(0x21bc6du, staging_buffer);
        s.at(0x21bc73u);
        edx = 2u;
        edi = s.pop_word(0x21bc78u);
    }
    eax = s.read(0x21bc79u, slot_handles + ebp * 4u);
    s.push_word(0x21bc80u, ebx);
    s.push_word(0x21bc81u, edx);
    edx = s.read(0x21bc82u, requested_size);
    s.push_word(0x21bc88u, 8u);
    s.at(0x21bc8au);
    esi = s.flags.logic(0u, 4u);
    s.push_word(0x21bc8cu, esi);
    s.push_word(0x21bc8du, esi);
    s.push_word(0x21bc8eu, edx);
    s.push_word(0x21bc8fu, ecx);
    s.push_word(0x21bc90u, eax);
    s.at(0x21bc91u);
    ebx = transfer_ready;
    s.at(0x21bc96u);
    eax = transferred_size;
    s.call(0x21bc9bu, 0x1aac60u, 0x21bca0u, 28u);
    finish_submission(s);
}

void publish_file(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    s.push_word(0x21bc00u, ebp);
    s.push_word(0x21bc01u, esi);
    s.at(0x21bc02u);
    s.set(6, eax, 2u);
    eax = s.read(0x21bc05u, staging_buffer);
    s.at(0x21bc0au);
    s.flags.logic(eax, 4u);
    s.at(0x21bc0cu);
    if (!s.flags.zf) {
        s.push_word(0x21bc0eu, 0u);
        s.push_word(0x21bc10u, eax);
        s.call(0x21bc11u, 0x21bb90u, 0x21bc16u, 8u);
    }
    s.push_word(0x21bc16u, 0x21bb90u);
    s.at(0x21bc1bu);
    ebp = Word(std::bit_cast<std::int16_t>(std::uint16_t(esi)));
    s.push_word(0x21bc1eu, 0x21bb50u);
    store(s, 0x21bc23u, slot_result + ebp, 1u, 0u);
    eax = s.read(0x21bc2au, requested_size);
    s.push_word(0x21bc2fu, 0u);
    s.push_word(0x21bc31u, eax);
    s.at(0x21bc32u);
    ecx = s.flags.logic(0u, 4u);
    s.call(0x21bc34u, 0x12ff10u, 0x21bc39u, 16u);
    submit_with_allocation(s);
}

} // namespace

void native_campaign_checkpoint_file_publish_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe,
    NativeCheckpointFilePublishPhaseTu15 phase) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        switch (phase) {
        case NativeCheckpointFilePublishPhaseTu15::begin: publish_file(frame); break;
        case NativeCheckpointFilePublishPhaseTu15::allocation_returned: submit_with_allocation(frame); break;
        case NativeCheckpointFilePublishPhaseTu15::submission_returned: finish_submission(frame); break;
        }
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace halo2

#include "halo2/native_campaign_checkpoint_allocate_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_datum_specific.hpp"
#include "physics/runtime/native_tu15_page_allocate_abi.hpp"
#include "physics/runtime/native_tu15_physical_allocation_abi.hpp"
#include "platform/native_tu15_physical_protection_abi.hpp"
#include "platform/native_tu15_tick_conversion.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word physical_manager = 0x4f2d34u;

void read_cycles(Frame &s, Word site) {
    s.at(site);
    const auto value = s.services.timestamp_counter();
    s.gp[0] = Word(value);
    s.gp[2] = Word(value >> 32u);
}

void physical_allocation_child(Frame &s, Word owner, Word site, bool tail) {
    const auto call = [](Frame &child, Word target, Word instruction, bool is_tail) {
        child.required(instruction, target, is_tail);
    };
    const auto before = [](Frame &child, Word pc) { child.at(pc); };
    if (!tail) {
        if (owner == 0x13fe50u && native_page_allocate_detail::run(s, call, before))
            return;
        if (owner == 0x16e770u && native_datum_specific_detail::bridge(s, call, before))
            return;
        if (owner == native_physical_protection_detail::entry && native_physical_protection_detail::run(s, call))
            return;
    }
    s.required(site, owner, tail);
}

void allocate_block(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    edx = s.read(0x12ff91u, esp + 0x38u);
    eax = s.read(0x12ff95u, esp + 0x34u);
    ecx = s.read(0x12ff99u, esp + 0x30u);
    s.push_word(0x12ff9du, edx);
    edx = s.read(0x12ff9eu, esp + 0x30u);
    s.push_word(0x12ffa2u, eax);
    s.push_word(0x12ffa3u, ecx);
    s.push_word(0x12ffa4u, edx);
    const auto expected_esp = esp + 16u;
    s.push_word(0x12ffa5u, 0x12ffaau);
    if (!native_physical_allocation_detail::run(s, physical_allocation_child))
        s.required(0x12ffa5u, 0x12fe00u, false);
    if (esp != expected_esp)
        throw std::runtime_error("Checkpoint physical allocator returned an unbalanced frame");
    s.at(0x12ffaau);
    ebx = eax;
    s.at(0x12ffacu);
    s.flags.minus(ebx, esi, 4u);
    s.at(0x12ffaeu);
}

void end_allocation_attempt(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    eax = s.read(0x12ffb0u, esp + 0x14u);
    flags.minus(eax, s.read(0x12ffb4u, esp + 0x10u), 4u);
    s.at(0x12ffb8u);
    if (flags.sf != flags.of)
        throw std::runtime_error("Checkpoint allocation reached a nonzero cache retry policy");
    s.store(0x12ffc6u, esp + 0x20u, esi);
    s.store(0x12ffcau, esp + 0x24u, esi);
    read_cycles(s, 0x12ffceu);
    s.at(0x12ffd0u);
    eax = flags.minus(eax, edi, 4u);
    s.at(0x12ffd2u);
    edx = flags.borrow(edx, ebp, 4u);
    s.at(0x12ffd4u);
    flags.minus(edx, esi, 4u);
    s.at(0x12ffd6u);
    if (flags.zf || flags.sf != flags.of) {
        s.at(0x12ffd8u);
        if (flags.sf == flags.of) {
            s.at(0x12ffdau);
            flags.minus(eax, esi, 4u);
            s.at(0x12ffdcu);
        }
        if (std::bit_cast<std::int32_t>(edx) < 0 || (edx == esi && eax < esi)) {
            s.at(0x12ffdeu);
            eax = flags.logic(0u, 4u);
            s.at(0x12ffe0u);
            edx = flags.logic(0u, 4u);
        }
    }
    s.push_word(0x12ffe2u, edx);
    s.push_word(0x12ffe3u, eax);
    const auto expected_esp = esp + 8u;
    s.push_word(0x12ffe4u, 0x12ffe9u);
    if (!native_tick_conversion_detail::convert(s, [](Frame &frame, Word pc) { frame.at(pc); }))
        s.required(0x12ffe4u, 0x22a5c0u, false);
    if (esp != expected_esp)
        throw std::runtime_error("Checkpoint tick converter returned an unbalanced frame");
    const auto deadline = std::bit_cast<float>(s.read(0x12ffe9u, esp + 0x18u));
    s.fp.push(physics_step_detail::ext(deadline));
    s.at(0x12ffedu);
    s.compare_and_pop(s.fp.st(1));
    s.at(0x12ffefu);
    s.fp.pop();
    s.at(0x12fff1u);
    // The checkpoint deadline is zero, and the converted, signed-clamped
    // cycle delta is nonnegative. The graphics-wait policies use other modes.
    if (!flags.cf && !flags.zf)
        throw std::runtime_error("Checkpoint allocation reached a nonzero renderer wait policy");
}

void allocate_checkpoint(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x12ff10u);
    esp = flags.minus(esp, 0x18u, 4u);
    s.push_word(0x12ff13u, ebp);
    s.push_word(0x12ff14u, esi);
    s.at(0x12ff15u);
    esi = flags.logic(0u, 4u);
    s.push_word(0x12ff17u, edi);
    s.store(0x12ff18u, esp + 0x14u, esi);
    s.store(0x12ff1cu, esp + 0x18u, esi);
    read_cycles(s, 0x12ff20u);
    s.at(0x12ff22u);
    s.xmm[0] = _mm_setzero_ps();
    s.at(0x12ff25u);
    edi = eax;
    s.at(0x12ff27u);
    eax = flags.logic(0u, 4u);
    s.at(0x12ff29u);
    ecx = flags.increment(ecx, 4u, true);
    s.at(0x12ff2au);
    ebp = edx;
    s.store(0x12ff2cu, esp + 0x14u, 0u);
    s.store(0x12ff32u, esp + 0xcu, esi);
    s.store(0x12ff36u, esp + 0x10u, 5u);
    s.at(0x12ff3eu);
    s.at(0x12ff40u);
    ecx = flags.increment(ecx, 4u, true);
    s.at(0x12ff41u);
    flags.minus(s.read(0x12ff73u, esp + 0x28u), esi, 4u);
    s.at(0x12ff77u);
    bool has_pages = false;
    if (!flags.zf && flags.sf == flags.of) {
        ecx = s.read(0x12ff7du, physical_manager);
        flags.minus(s.read(0x12ff83u, ecx + 0x30u), esi, 4u);
        s.at(0x12ff86u);
        has_pages = !flags.zf && flags.sf == flags.of;
    }
    if (has_pages) {
        s.store(0x12ff8cu, esp + 0x10u, esi);
        s.push_word(0x12ff90u, ebx);
        allocate_block(s);
        if (flags.zf)
            end_allocation_attempt(s);
        s.at(0x130022u);
        eax = ebx;
        ebx = s.pop_word(0x130024u);
    }
    edi = s.pop_word(0x130025u);
    esi = s.pop_word(0x130026u);
    ebp = s.pop_word(0x130027u);
    s.at(0x130028u);
    esp = flags.plus(esp, 0x18u, 4u);
    s.finish(0x13002bu, 0x21bc39u, 16u);
}
} // namespace

void native_campaign_checkpoint_allocate_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    if (abi.gp[1] || !services.timestamp_counter || r(memory, abi.gp[4], 4u) != 0x21bc39u)
        throw std::runtime_error("Checkpoint allocation requires its original zero-mode caller and timestamp source");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        allocate_checkpoint(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace halo2

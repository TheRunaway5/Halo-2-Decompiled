#include "halo2/native_campaign_cinematic_clone_attachment_tu15.hpp"

#include "native_campaign_cinematic_clone_internal_tu15.hpp"
#include "physics/runtime/native_tu15_affine_inverse.hpp"

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "physics/runtime/native_tu15_basis_matrix.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#endif

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
constexpr Word none = 0xffffffffu;
constexpr Word object_pool = 0x4ecbd0u;
constexpr Word one = 0x46a0d0u;

template<class Action>
void with_frame(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe, Action action) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        action(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

void finish(Frame &frame) {
    auto &g = frame.gp;
    g[ebp] = frame.pop_word(0x13f06au);
    g[ebx] = frame.pop_word(0x13f06bu);
    g[esi] = frame.pop_word(0x13f06cu);
    g[edi] = frame.pop_word(0x13f06du);
    frame.at(0x13f06eu);
    g[esp] = frame.flags.plus(g[esp], 0xd8u, 4u);
    static_cast<void>(frame.pop_word(0x13f074u));
    g[esp] += 12u;
}

} // namespace

namespace {
void read_attachment_markers(Frame &frame) {
    auto &g = frame.gp;
    g[ecx] = frame.read(0xbaf10u, object_pool);
    g[edx] = frame.read(0xbaf16u, g[ecx] + 0x44u);
    frame.at(0xbaf19u);
    g[esp] = frame.flags.minus(g[esp], 0x138u, 4u);
    frame.push_word(0xbaf1fu, g[ebx]);
    frame.push_word(0xbaf20u, g[ebp]);
    g[ebp] = frame.read(0xbaf21u, g[esp] + 0x14cu);
    frame.push_word(0xbaf28u, g[esi]);
    frame.push_word(0xbaf29u, g[edi]);
    g[edi] = g[eax];
    g[eax] = frame.flags.logic(g[ebp] & 0xffffu, 4u) * 3u;
    g[esi] = frame.read(0xbaf36u, g[edx] + g[eax] * 4u + 8u);
    g[edx] = g[ebp];
    frame.push_word(0xbaf3cu, 0xbaf41u);
    native_campaign_clone_detail::unpark_child(frame, 0xbaf41u);
    g[eax] = frame.read(0xbaf41u, g[esi] + 4u);
    g[eax] = frame.flags.right(g[eax], 8u, 4u, false);
    if (frame.flags.logic(frame.reg(eax, 1u) & 1u, 1u)) {
        frame.push_word(0xbaf4bu, g[ebp]);
        frame.call(0xbaf4cu, 0xba7e0u, 0xbaf51u, 4u);
    }
    g[ecx] = frame.read(0xbaf51u, g[esp] + 0x150u);
    g[edx] = frame.read(0xbaf58u, g[esp] + 0x14cu);
    frame.push_word(0xbaf5fu, 1u);
    frame.push_word(0xbaf61u, g[ecx]);
    frame.push_word(0xbaf62u, g[edx]);
    frame.set(ecx, frame.flags.logic(0, 1u), 1u);
    g[ebx] = g[esp] + 0x74u;
    frame.call(0xbaf69u, 0xbad60u, 0xbaf6eu, 12u);
    frame.push_word(0xbaf6eu, 1u);
    frame.push_word(0xbaf70u, g[edi]);
    frame.push_word(0xbaf71u, g[ebp]);
    frame.set(ecx, frame.flags.logic(0, 1u), 1u);
    g[ebx] = g[esp] + 0xe4u;
    frame.call(0xbaf7bu, 0xbad60u, 0xbaf80u, 12u);
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
void compose_matrix(Frame &frame) {
    using namespace native_tu15_leaves;
    Machine<decltype(frame.flags)> machine{};
    machine.gp = frame.gp;
    machine.flags = frame.flags;
    std::copy_n(frame.xmm, 8u, machine.x);
    const auto *cursor = frame.live_instruction_cursor();
    RealIo<Frame> operands{frame, cursor ? cursor->position : nullptr};
    try {
        kernel_145560(operands, machine);
    } catch (...) {
        publish_machine(frame, machine);
        throw;
    }
    publish_machine(frame, machine);
}

void compose_named_pose(Frame &frame) {
    auto &g = frame.gp;
    frame.at(0xbb300u);
    g[esp] = frame.flags.minus(g[esp], 0x80u, 4u);
    g[ecx] = frame.read(0xbb306u, object_pool);
    g[edx] = frame.read(0xbb30cu, g[ecx] + 0x44u);
    g[eax] = frame.flags.logic(g[ebx] & 0xffffu, 4u) * 3u;
    g[edx] = frame.read(0xbb319u, g[edx] + g[eax] * 4u + 8u);
    frame.push_word(0xbb31du, g[esi]);
    g[eax] = g[edx] + 0x7cu;
    g[ecx] = g[edx] + 0x70u;
    g[esi] = g[edx] + 0x64u;
    frame.push_word(0xbb327u, g[edi]);
    const auto stack = g[esp];
    const auto object_matrix = stack + 0x20u;
    const auto relative_matrix = stack + 0x54u;
    g[edx] = object_matrix;
    frame.push_word(0xbb32cu, 0xbb331u);
    const auto *cursor = frame.live_instruction_cursor();
    native_basis_matrix_detail::Basis<Frame> basis(frame, cursor ? cursor->position : nullptr, nullptr);
    basis.load();
    basis.run();

    g[eax] = relative_matrix;
    g[ecx] = object_matrix;
    frame.push_word(0xbb339u, 0xbb33eu);
    native_affine_inverse_detail::run_private(frame);
    g[edx] = frame.read(0xbb33eu, stack + 0x8cu);
    g[eax] = relative_matrix;
    frame.push_word(0xbb349u, g[eax]);
    g[edx] = frame.flags.plus(g[edx], 0x38u, 4u);
    g[ecx] = g[eax];
    frame.push_word(0xbb34fu, 0xbb354u);
    compose_matrix(frame);
    g[eax] = g[ecx];
    frame.push_word(0xbb356u, 0xbb35bu);
    native_affine_inverse_detail::run_private(frame);

    g[ecx] = object_matrix;
    frame.push_word(0xbb35fu, g[ecx]);
    g[ecx] = frame.read(0xbb360u, stack + 0x90u);
    g[edx] = relative_matrix;
    frame.push_word(0xbb36bu, 0xbb370u);
    compose_matrix(frame);

    g[eax] = frame.read(0xbb370u, stack + 0x28u);
    g[edx] = frame.read(0xbb374u, stack + 0x24u);
    g[ecx] = frame.read(0xbb378u, stack + 0x2cu);
    frame.store(0xbb37cu, stack + 0x18u, g[eax]);
    g[eax] = frame.read(0xbb380u, stack + 0x40u);
    frame.store(0xbb384u, stack + 0x14u, g[edx]);
    g[edx] = frame.read(0xbb388u, stack + 0x3cu);
    frame.store(0xbb38cu, stack + 0x1cu, g[ecx]);
    g[ecx] = frame.read(0xbb390u, stack + 0x44u);
    frame.store(0xbb394u, stack + 0x0cu, g[eax]);
    g[edi] = stack + 8u;
    g[esi] = stack + 0x14u;
    g[eax] = g[ebx];
    frame.store(0xbb3a2u, stack + 8u, g[edx]);
    frame.store(0xbb3a6u, stack + 0x10u, g[ecx]);
    frame.push_word(0xbb3aau, 0xbb3afu);
}

__m128 multiply(__m128 first, __m128 second) {
    asm volatile("mulss %1,%0" : "+x"(first) : "x"(second));
    return first;
}

__m128 add(__m128 first, __m128 second) {
    asm volatile("addss %1,%0" : "+x"(first) : "x"(second));
    return first;
}

Word scalar_bits(__m128 value) {
    return Word(_mm_cvtsi128_si32(_mm_castps_si128(value)));
}

void compose_unnamed_pose(Frame &frame) {
    auto &g = frame.gp;
    auto &x = frame.xmm;
    const auto stack = g[esp];
    g[eax] = stack + 0x10u;
    g[ecx] = stack + 0xdcu;
    frame.push_word(0xbafabu, 0xbafb0u);
    native_affine_inverse_detail::run_private(frame);

    // The unnamed child supplies its local marker matrix. The parent marker
    // supplies the world translation, forward and up to be composed.
    x[1] = frame.scalar(0xbafb0u, stack + 0x10u);
    frame.flags.scalar_compare(x[1], frame.scalar(0xbafb6u, one), true);
    x[2] = frame.scalar(0xbafbdu, stack + 0xc8u);
    x[5] = frame.scalar(0xbafc6u, stack + 0xccu);
    x[4] = frame.scalar(0xbafcfu, stack + 0xd0u);
    frame.set(eax, (frame.flags.bits() & 0xd5u) | 2u, 1u, 8u);
    frame.flags.logic(frame.reg(eax, 1u, 8u) & 0x44u, 1u);
    x[0] = x[2];
    x[3] = x[5];
    if (frame.flags.pf) {
        x[0] = multiply(x[1], x[2]);
        x[3] = multiply(x[1], x[5]);
        x[4] = multiply(x[4], x[1]);
    }
    x[5] = frame.scalar(0xbaff6u, stack + 0x2cu);
    x[1] = frame.scalar(0xbaffcu, stack + 0x20u);
    x[2] = add(multiply(x[5], x[4]), multiply(x[1], x[3]));
    x[1] = frame.scalar(0xbb011u, stack + 0x14u);
    x[6] = multiply(x[1], x[0]);
    x[2] = add(add(x[2], x[6]), frame.scalar(0xbb022u, stack + 0x38u));
    x[6] = multiply(frame.scalar(0xbb028u, stack + 0x30u), x[4]);
    frame.store(0xbb032u, stack + 0x5cu, scalar_bits(x[2]));
    x[2] = multiply(frame.scalar(0xbb038u, stack + 0x24u), x[3]);
    x[6] = add(x[6], x[2]);
    x[2] = frame.scalar(0xbb046u, stack + 0x18u);
    x[7] = multiply(x[2], x[0]);
    x[6] = add(add(x[6], x[7]), frame.scalar(0xbb057u, stack + 0x3cu));
    frame.store(0xbb05du, stack + 0x60u, scalar_bits(x[6]));
    x[6] = multiply(frame.scalar(0xbb063u, stack + 0x28u), x[3]);
    x[3] = frame.scalar(0xbb06du, stack + 0x1cu);
    x[7] = multiply(x[3], x[0]);
    x[0] = frame.scalar(0xbb07au, stack + 0x34u);
    x[6] = add(x[6], x[7]);
    x[0] = multiply(x[0], x[4]);
    x[4] = frame.scalar(0xbb088u, stack + 0xacu);
    x[6] = add(add(x[6], x[0]), frame.scalar(0xbb095u, stack + 0x40u));
    x[0] = frame.scalar(0xbb09bu, stack + 0xa8u);
    frame.store(0xbb0a4u, stack + 0x64u, scalar_bits(x[6]));

    x[6] = multiply(x[4], x[5]);
    x[5] = multiply(x[0], frame.scalar(0xbb0b4u, stack + 0x20u));
    x[6] = add(x[6], x[5]);
    x[5] = multiply(x[1], frame.scalar(0xbb0c1u, stack + 0xa4u));
    x[6] = add(x[6], x[5]);
    frame.store(0xbb0ceu, stack + 0x44u, scalar_bits(x[6]));
    x[6] = multiply(x[4], frame.scalar(0xbb0d7u, stack + 0x30u));
    x[4] = multiply(x[4], frame.scalar(0xbb0ddu, stack + 0x34u));
    x[5] = multiply(x[0], frame.scalar(0xbb0e6u, stack + 0x24u));
    x[6] = add(x[6], x[5]);
    x[5] = frame.scalar(0xbb0f0u, stack + 0xa4u);
    x[7] = multiply(x[2], x[5]);
    x[6] = add(x[6], x[7]);
    frame.store(0xbb104u, stack + 0x48u, scalar_bits(x[6]));
    x[6] = frame.scalar(0xbb10au, stack + 0x28u);
    x[0] = add(multiply(x[0], x[6]), x[4]);
    x[4] = multiply(x[3], x[5]);
    x[0] = add(x[0], x[4]);
    x[4] = frame.scalar(0xbb123u, stack + 0xc4u);
    frame.store(0xbb12cu, stack + 0x4cu, scalar_bits(x[0]));

    x[0] = frame.scalar(0xbb132u, stack + 0xc0u);
    x[7] = multiply(x[4], frame.scalar(0xbb13eu, stack + 0x2cu));
    x[5] = multiply(x[0], frame.scalar(0xbb147u, stack + 0x20u));
    x[7] = add(x[7], x[5]);
    x[5] = frame.scalar(0xbb151u, stack + 0xbcu);
    x[1] = multiply(x[1], x[5]);
    x[7] = add(x[7], x[1]);
    frame.store(0xbb162u, stack + 0x50u, scalar_bits(x[7]));
    x[1] = multiply(x[4], frame.scalar(0xbb16bu, stack + 0x30u));
    x[7] = multiply(x[0], frame.scalar(0xbb174u, stack + 0x24u));
    x[1] = add(x[1], x[7]);
    x[2] = multiply(x[2], x[5]);
    x[1] = add(x[1], x[2]);
    x[4] = multiply(x[4], frame.scalar(0xbb186u, stack + 0x34u));
    x[0] = add(multiply(x[0], x[6]), x[4]);
    x[3] = multiply(x[3], x[5]);
    x[0] = add(x[0], x[3]);
    g[edi] = stack + 0x50u;
    g[esi] = stack + 0x44u;
    g[eax] = g[ebp];
    frame.store(0xbb1a6u, stack + 0x54u, scalar_bits(x[1]));
    frame.store(0xbb1acu, stack + 0x58u, scalar_bits(x[0]));
    frame.push_word(0xbb1b2u, 0xbb1b7u);
}
#endif
} // namespace

NativeCampaignCloneBirthStageTu15 native_campaign_clone_after_birth_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    auto result = NativeCampaignCloneBirthStageTu15::allocation_failed;
    with_frame(memory, abi, fp, services, observe, [&](Frame &frame) {
        auto &g = frame.gp;
        frame.at(0x13f03cu);
        g[esi] = g[eax];
        frame.at(0x13f03eu);
        frame.flags.minus(g[esi], none, 4u);
        frame.at(0x13f041u);
        if (g[esi] == none) {
            finish(frame);
            return;
        }
        g[edx] = frame.read(0x13f043u, g[esp] + 0xf0u);
        g[eax] = frame.read(0x13f04au, g[esp] + 0xf4u);
        frame.push_word(0x13f051u, g[esi]);
        frame.push_word(0x13f052u, g[edx]);
        frame.push_word(0x13f053u, g[edi]);
        frame.push_word(0x13f054u, 0x13f059u);
        result = NativeCampaignCloneBirthStageTu15::attachment_pending;
    });
    return result;
}

NativeCampaignCloneMarkerStageTu15 native_campaign_clone_attachment_markers_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    auto result = NativeCampaignCloneMarkerStageTu15::named_matrix_pending;
    with_frame(memory, abi, fp, services, observe, [&](Frame &frame) {
        read_attachment_markers(frame);
        auto &g = frame.gp;
        frame.at(0xbaf80u);
        frame.flags.minus(g[edi], none, 4u);
        if (g[edi] != none && frame.flags.logic(g[edi], 4u)) {
            g[eax] = g[esp] + 0xa0u;
            g[ecx] = g[ebx];
            frame.push_word(0xbaf92u, g[eax]);
            frame.push_word(0xbaf93u, g[ecx]);
            g[ebx] = g[ebp];
            frame.push_word(0xbaf96u, 0xbaf9bu);
        } else {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
            compose_unnamed_pose(frame);
            result = NativeCampaignCloneMarkerStageTu15::pose_basis_pending;
#else
            throw std::runtime_error("Exact native clone attachment composition requires the x86 SIMD backend");
#endif
        }
    });
    return result;
}

bool native_campaign_clone_attachment_named_matrix_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRuntimeCall &call, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto stack = abi.gp[esp];
    if (call.instruction != 0xbaf96u || call.target != 0xbb300u || call.tail || abi.active_mmx ||
        stack < 0xa0u || stack > none - 0x154u || abi.gp[ebx] == none ||
        r(memory, stack, 4u) != 0xbaf9bu || r(memory, stack + 0x154u, 4u) != 0x13f059u ||
        r(memory, stack + 4u, 4u) != stack + 0xe4u || r(memory, stack + 8u, 4u) != stack + 0xacu)
        return false;
    with_frame(memory, abi, fp, services, observe, compose_named_pose);
    return true;
#else
    (void)memory;
    (void)call;
    (void)abi;
    (void)fp;
    (void)services;
    (void)observe;
    return false;
#endif
}

void native_campaign_clone_attachment_finish_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    with_frame(memory, abi, fp, services, observe, [](Frame &frame) {
        auto &g = frame.gp;
        g[edi] = frame.pop_word(0xbb1e5u);
        g[esi] = frame.pop_word(0xbb1e6u);
        g[ebp] = frame.pop_word(0xbb1e7u);
        g[ebx] = frame.pop_word(0xbb1e8u);
        frame.at(0xbb1e9u);
        g[esp] = frame.flags.plus(g[esp], 0x138u, 4u);
        frame.finish(0xbb1efu, 0x13f059u, 12u);
    });
}

void native_campaign_clone_scale_call_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    with_frame(memory, abi, fp, services, observe, [](Frame &frame) {
        frame.xmm[3] = frame.scalar(0x13f059u, one);
        frame.push_word(0x13f061u, 0);
        frame.at(0x13f063u);
        frame.gp[eax] = frame.gp[esi];
        frame.push_word(0x13f065u, 0x13f06au);
    });
}

void native_campaign_clone_scale_owner_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (abi.gp[esp] < 0x10u || abi.gp[esp] > UINT32_MAX - 8u ||
        r(memory, abi.gp[esp], 4u) != 0x13f06au || abi.active_mmx)
        throw std::runtime_error("Cinematic clone scale requires its original B96B0 call frame");
    with_frame(memory, abi, fp, services, observe, [&](Frame &frame) {
        auto &g = frame.gp;
        auto &x = frame.xmm;
        frame.push_word(0xb96b0u, g[esi]);
        frame.at(0xb96b1u);
        g[esi] = g[eax];
        frame.at(0xb96b3u);
        frame.flags.minus(g[esi], none, 4u);
        frame.at(0xb96b6u);
        if (!frame.flags.zf) {
            frame.flags.scalar_compare(x[3], frame.scalar(0xb96bcu, 0x46a0e8u), false);
            frame.at(0xb96c3u);
            if (!frame.flags.cf && !frame.flags.zf) {
                g[ecx] = frame.read(0xb96c9u, object_pool);
                g[edx] = frame.read(0xb96cfu, g[ecx] + 0x44u);
                frame.at(0xb96d2u);
                g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4u);
                frame.at(0xb96d7u);
                g[eax] *= 3u;
                frame.at(0xb96dau);
                g[eax] = frame.flags.shift(g[eax], 2u, 4u);
                frame.push_word(0xb96ddu, g[edi]);
                g[edi] = frame.read(0xb96deu, g[eax] + g[edx] + 8u);
                x[2] = frame.scalar(0xb96e2u, g[edi] + 0xa0u);
                frame.store(0xb96eau, g[edi] + 0xa0u, scalar_bits(x[3]));
                g[ecx] = frame.read(0xb96f2u, g[ecx] + 0x44u);
                g[edx] = frame.read(0xb96f5u, g[eax] + g[ecx] + 8u);
                frame.flags.minus(frame.read(0xb96f9u, g[edx] + 0x112u, 2u), 0xffffu, 2u);
                frame.at(0xb9701u);
                if (!frame.flags.zf) {
                    g[eax] = frame.read(0xb9703u, g[esp] + 0xcu);
                    frame.push_word(0xb9707u, g[eax]);
                    frame.call(0xb9708u, 0xbc380u, 0xb970du, 4u);
                    g[eax] = std::int16_t(frame.read(0xb970du, g[edi] + 0x10eu, 2u));
                    x[1] = frame.scalar(0xb9714u, g[eax] + g[edi] + 0x1cu);
                    frame.at(0xb971au);
                    g[eax] = frame.flags.plus(g[eax], g[edi], 4u);
                    frame.at(0xb971cu);
                    asm volatile("divss %1,%0" : "+x"(x[2]) : "x"(x[3]));
                    frame.at(0xb9720u);
                    x[0] = x[2];
                    frame.at(0xb9723u);
                    x[1] = multiply(x[1], x[0]);
                    frame.store(0xb9727u, g[eax] + 0x1cu, scalar_bits(x[1]));
                    for (Word offset = 0; offset < 3u; ++offset) {
                        const auto address = g[eax] + 0x10u + offset * 4u;
                        const auto pc = 0xb972cu + offset * 0xeu;
                        x[1] = frame.scalar(pc, address);
                        frame.at(pc + 5u);
                        x[1] = multiply(x[1], x[0]);
                        frame.store(pc + 9u, address, scalar_bits(x[1]));
                    }
                }
                frame.push_word(0xb9756u, g[esi]);
                frame.call(0xb9757u, 0xbf050u, 0xb975cu, 4u);
                g[edi] = frame.pop_word(0xb975cu);
            }
        }
        g[esi] = frame.pop_word(0xb975du);
        frame.finish(0xb975eu, 0x13f06au, 4u);
    });
#else
    (void)memory;
    (void)abi;
    (void)fp;
    (void)services;
    (void)observe;
    throw std::runtime_error("Exact native clone scale requires the x86 backend");
#endif
}

void native_campaign_clone_finish_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    with_frame(memory, abi, fp, services, observe, finish);
}

} // namespace halo2

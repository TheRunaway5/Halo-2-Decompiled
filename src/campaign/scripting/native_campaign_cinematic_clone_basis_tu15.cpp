#include "halo2/native_campaign_cinematic_clone_basis_tu15.hpp"

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_perpendicular.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
namespace x87 = native_raw_x87_detail;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
using Caller = NativeCampaignCloneBasisSpaceTu15;
using Stage = NativeCampaignCloneBasisStageTu15;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
__m128 multiply(__m128 first, __m128 second) {
    asm volatile("mulss %1,%0" : "+x"(first) : "x"(second));
    return first;
}

Word bits(__m128 value) {
    return Word(_mm_cvtsi128_si32(_mm_castps_si128(value)));
}

void length_and_compare(Frame &frame) {
    auto &g = frame.gp;
    x87::Scope scope(frame);
    scope.require_capacity(5);
    const auto read = [&](Word site, Word address) {
        Word value{};
        scope.io([&] { value = frame.read(site, address); });
        return value;
    };
    const auto z = read(0x30bd1u, g[eax] + 8u);
    asm volatile("flds %0" :: "m"(z) : "memory", "st");
    const auto y = read(0x30bd4u, g[eax] + 4u);
    asm volatile("flds %0" :: "m"(y) : "memory", "st");
    const auto x = read(0x30bd7u, g[eax]);
    asm volatile("flds %0; fld %%st(0); fmul %%st(1),%%st; fld %%st(2); fmul %%st(3),%%st; faddp; "
        "fld %%st(3); fmul %%st(4),%%st; faddp; fsqrt; fstp %%st(3); fstp %%st(0); fstp %%st(0)"
        :: "m"(x) : "memory", "st", "st(1)", "st(2)", "st(3)", "st(4)");

    constexpr Word spill_site = 0x30bf1u;
    scope.io([&] { frame.at(spill_site); });
    const auto pending = scope.stage_single(false);
    SourcePhysicsContactRecordStore store{spill_site, g[esp], {}, std::vector<std::byte>(4)};
    for (unsigned index = 0; index < 4; ++index)
        store.written[index] = std::byte(pending.bits >> (index * 8u));
    scope.io([&] {
        if (frame.observe) {
            store.before.resize(4);
            frame.memory.read(store.address, store.before);
        }
        frame.memory.write(store.address, store.written);
    });
    scope.commit(pending);
    if (frame.observe)
        scope.io([&] { frame.observe(store); });

    asm volatile("fabs" ::: "memory", "st");
    const auto epsilon = read(0x30bf6u, 0x46a0ecu);
    unsigned char carry{}, zero{}, parity{};
    asm volatile("flds %3; fcomip %%st(1),%%st; setb %0; sete %1; setp %2; fstp %%st(0)"
        : "=qm"(carry), "=qm"(zero), "=qm"(parity) : "m"(epsilon) : "memory", "cc", "st", "st(1)");
    frame.flags.load(unsigned(carry) | (unsigned(parity) << 2u) | (unsigned(zero) << 6u));
}

bool normalize(Frame &frame, Word call, Word continuation, Word compare) {
    auto &g = frame.gp;
    auto &x = frame.xmm;
    frame.push_word(call, continuation);
    frame.push_word(0x30bd0u, g[ecx]);
    length_and_compare(frame);
    const bool below_epsilon = !frame.flags.cf && !frame.flags.zf;
    if (below_epsilon) {
        x[0] = _mm_setzero_ps();
    } else {
        x[1] = frame.scalar(0x30c02u, 0x46a0d0u);
        x[0] = frame.scalar(0x30c0au, g[esp]);
        x[2] = frame.scalar(0x30c0fu, g[eax]);
        x[1] = _mm_div_ss(x[1], x[0]);
        x[2] = multiply(x[2], x[1]);
        frame.store(0x30c1bu, g[eax], bits(x[2]));
        x[2] = multiply(x[1], frame.scalar(0x30c22u, g[eax] + 4u));
        x[1] = multiply(x[1], frame.scalar(0x30c27u, g[eax] + 8u));
        frame.store(0x30c2cu, g[eax] + 4u, bits(x[2]));
        frame.store(0x30c31u, g[eax] + 8u, bits(x[1]));
    }
    g[ecx] = frame.pop_word(below_epsilon ? 0x30c3bu : 0x30c36u);
    frame.finish(below_epsilon ? 0x30c3cu : 0x30c37u, continuation);
    frame.flags.scalar_compare(x[0], frame.scalar(compare, 0x46a0e8u), false);
    return !frame.flags.cf && !frame.flags.zf;
}

void cross_up(Frame &frame) {
    auto &g = frame.gp;
    auto &x = frame.xmm;
    const auto product = [&](Word site, Word first, Word multiply_site, Word second) {
        const auto value = frame.scalar(site, first);
        return multiply(value, frame.scalar(multiply_site, second));
    };
    x[0] = product(0xbb200u, g[esi] + 8u, 0xbb205u, g[edi] + 4u);
    x[1] = product(0xbb20au, g[edi] + 8u, 0xbb20fu, g[esi] + 4u);
    x[2] = product(0xbb214u, g[esi] + 8u, 0xbb219u, g[edi]);
    x[3] = product(0xbb21du, g[edi], 0xbb221u, g[esi] + 4u);
    x[4] = frame.scalar(0xbb226u, g[esi]);
    x[5] = frame.scalar(0xbb22au, g[esi] + 8u);
    x[1] = _mm_sub_ss(x[1], x[0]);
    x[0] = product(0xbb233u, g[edi] + 8u, 0xbb238u, g[esi]);
    x[2] = _mm_sub_ss(x[2], x[0]);
    x[0] = product(0xbb240u, g[esi], 0xbb244u, g[edi] + 4u);
    x[0] = _mm_sub_ss(x[0], x[3]);
    x[3] = multiply(x[1], frame.scalar(0xbb250u, g[esi] + 4u));
    x[3] = _mm_sub_ss(x[3], multiply(x[4], x[2]));
    x[4] = frame.scalar(0xbb25du, g[esi]);
    x[5] = multiply(x[5], x[1]);
    x[1] = frame.scalar(0xbb265u, g[esi] + 8u);
    x[4] = multiply(x[4], x[0]);
    x[0] = multiply(x[0], frame.scalar(0xbb26eu, g[esi] + 4u));
    frame.push_word(0xbb273u, g[ebx]);
    g[ebx] = g[eax];
    x[1] = multiply(x[1], x[2]);
    x[4] = _mm_sub_ss(x[4], x[5]);
    x[1] = _mm_sub_ss(x[1], x[0]);
    g[eax] = g[esi];
    frame.store(0xbb284u, g[edi], bits(x[1]));
    frame.store(0xbb288u, g[edi] + 4u, bits(x[4]));
    frame.store(0xbb28du, g[edi] + 8u, bits(x[3]));
}

void copy_current_basis(Frame &frame) {
    auto &g = frame.gp;
    g[ecx] = frame.read(0xbb2bau, 0x4ecbd0u);
    g[edx] = frame.read(0xbb2c0u, g[ecx] + 0x44u);
    g[ebx] = frame.flags.logic(g[ebx] & 0xffffu, 4u);
    g[eax] = frame.read(0xbb2ceu, g[edx] + g[ebx] * 12u + 8u);
    g[ecx] = g[eax] + 0x70u;
    g[edx] = frame.read(0xbb2d5u, g[ecx]);
    frame.store(0xbb2d7u, g[esi], g[edx]);
    g[edx] = frame.read(0xbb2d9u, g[ecx] + 4u);
    frame.store(0xbb2dcu, g[esi] + 4u, g[edx]);
    g[ecx] = frame.read(0xbb2dfu, g[ecx] + 8u);
    frame.store(0xbb2e2u, g[esi] + 8u, g[ecx]);
    g[eax] = frame.flags.plus(g[eax], 0x7cu, 4u);
    g[edx] = frame.read(0xbb2e8u, g[eax]);
    frame.store(0xbb2eau, g[edi], g[edx]);
    g[ecx] = frame.read(0xbb2ecu, g[eax] + 4u);
    frame.store(0xbb2efu, g[edi] + 4u, g[ecx]);
    g[edx] = frame.read(0xbb2f2u, g[eax] + 8u);
    frame.store(0xbb2f5u, g[edi] + 8u, g[edx]);
}

void position_flags(Frame &frame, Word site) {
    frame.push_word(site, 0u);
    frame.push_word(site + 2u, 0u);
    frame.push_word(site + 4u, 1u);
    frame.push_word(site + 6u, 1u);
    frame.push_word(site + 8u, 0u);
}

void world_position_call(Frame &frame) {
    auto &g = frame.gp;
    position_flags(frame, 0xbb1b7u);
    g[edx] = g[edi];
    frame.push_word(0xbb1c3u, g[edx]);
    g[eax] = g[esi];
    frame.push_word(0xbb1c6u, g[eax]);
    g[ecx] = g[esp] + 0x78u;
    frame.push_word(0xbb1cbu, g[ecx]);
    frame.push_word(0xbb1ccu, g[ebp]);
    frame.push_word(0xbb1cdu, 0xbb1d2u);
}

void local_position_call(Frame &frame) {
    auto &g = frame.gp;
    position_flags(frame, 0xbb7c2u);
    g[edx] = g[edi];
    frame.push_word(0xbb7ceu, g[edx]);
    g[eax] = g[esi];
    g[esi] = frame.read(0xbb7d1u, g[esp] + 0x94u);
    frame.push_word(0xbb7d8u, g[eax]);
    g[ecx] = g[esp] + 0x50u;
    frame.push_word(0xbb7ddu, g[ecx]);
    frame.push_word(0xbb7deu, g[esi]);
    frame.push_word(0xbb7dfu, 0xbb7e4u);
}

void prepare_position_call(Frame &frame, Caller caller) {
    if (caller == Caller::world_pose)
        world_position_call(frame);
    else
        local_position_call(frame);
}

Stage attach_basis(Frame &frame, Caller caller) {
    auto &g = frame.gp;
    cross_up(frame);
    if (!normalize(frame, 0xbb292u, 0xbb297u, 0xbb297u)) {
        copy_current_basis(frame);
    } else {
        g[eax] = g[edi];
        if (!normalize(frame, 0xbb2a2u, 0xbb2a7u, 0xbb2a7u)) {
            g[edx] = g[edi];
            g[ecx] = g[esi];
            g[ebx] = frame.pop_word(0xbb2b4u);
            return Stage::perpendicular_pending;
        }
    }
    g[ebx] = frame.pop_word(0xbb2f8u);
    frame.finish(0xbb2f9u, caller == Caller::world_pose ? 0xbb1b7u : 0xbb7c2u);
    prepare_position_call(frame, caller);
    return Stage::position_pending;
}
#endif

Stage run_basis(Caller caller, SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        const auto result = attach_basis(frame, caller);
        abi = frame.save();
        return result;
    } catch (...) {
        abi = frame.save();
        throw;
    }
#else
    throw std::runtime_error("Exact native clone attachment basis requires the x86 FP backend");
#endif
}
} // namespace

NativeCampaignCloneBasisStageTu15 native_campaign_clone_attachment_basis_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    return run_basis(Caller::world_pose, memory, abi, fp, services, observe);
}

NativeCampaignCloneBasisStageTu15 native_campaign_clone_attachment_local_basis_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    return run_basis(Caller::parent_node_pose, memory, abi, fp, services, observe);
}

void native_campaign_clone_attachment_perpendicular_tu15(Caller caller,
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    if (frame.active_mmx || frame.fp.count > 6u)
        throw std::runtime_error("Original perpendicular vector requires two free x87 registers");
    try {
        native_perpendicular_detail::Perpendicular perpendicular(frame, nullptr,
            static_cast<native_object_tick_detail::Trace<Frame> *>(nullptr));
        perpendicular.load();
        perpendicular.run();
        prepare_position_call(frame, caller);
        abi = frame.save();
    } catch (...) {
        abi = frame.save();
        throw;
    }
#else
    throw std::runtime_error("Exact native clone perpendicular vector requires the x86 FP backend");
#endif
}

} // namespace halo2

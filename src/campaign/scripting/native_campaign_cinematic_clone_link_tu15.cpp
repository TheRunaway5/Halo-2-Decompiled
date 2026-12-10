#include "halo2/native_campaign_cinematic_clone_link_tu15.hpp"

#include "native_campaign_cinematic_clone_internal_tu15.hpp"
#include "physics/runtime/native_tu15_affine_inverse.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
using Stage = NativeCampaignCloneLinkStageTu15;
constexpr Word none = 0xffffffffu;
constexpr Word object_pool = 0x4ecbd0u;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
void store_width(Frame &frame, Word site, Word address, unsigned width, Word value) {
    frame.at(site);
    w(frame.memory, frame.observe, site, address, width, value);
}

bool admit_link(Frame &frame) {
    auto &g = frame.gp;
    auto &flags = frame.flags;
    g[eax] = frame.read(0xbb3e0u, g[esp] + 8u);
    g[esp] = flags.minus(g[esp], 0x64u, 4u);
    frame.push_word(0xbb3e7u, g[ebx]);
    g[ebx] = frame.read(0xbb3e8u, object_pool);
    frame.push_word(0xbb3eeu, g[ebp]);
    g[eax] = flags.logic(g[eax] & 0xffffu, 4u);
    frame.push_word(0xbb3f4u, g[esi]);
    g[esi] = 3u * g[eax];
    frame.push_word(0xbb3f8u, g[edi]);
    g[edi] = frame.read(0xbb3f9u, g[ebx] + 0x44u);
    g[esi] = flags.shift(g[esi], 2u, 4u);
    g[ebp] = frame.read(0xbb3ffu, g[edi] + g[esi] + 8u);
    g[ecx] = frame.read(0xbb403u, g[ebp] + 0x14u);
    g[eax] = flags.logic(none, 4u);
    flags.minus(g[ecx], g[eax], 4u);
    frame.set(edx, 1u, 1u);
    if (!flags.zf || flags.minus(frame.read(0xbb40fu, g[ebp] + 0xcu), g[eax], 4u))
        frame.set(edx, flags.logic(0u, 1u), 1u);

    frame.set(ecx, frame.read(0xbb416u, g[ebp] + 0xaau, 1u), 1u);
    g[eax] = flags.shift(1u, frame.reg(ecx, 1u), 4u);
    if (flags.logic(g[eax] & 0x1cu, 1u) && flags.logic(frame.read(0xbb427u, g[ebp] + 0x12cu, 1u) & 1u, 1u)) {
        g[ecx] = frame.read(0xbb430u, g[esp] + 0x78u);
        if (flags.minus(frame.read(0xbb434u, g[ebp] + 0x154u), g[ecx], 4u))
            frame.set(edx, flags.logic(0u, 1u), 1u);
    } else {
        g[ecx] = frame.read(0xbb440u, g[esp] + 0x78u);
    }
    flags.minus(g[ecx], none, 4u);
    g[eax] = g[ecx];
    while (!flags.zf) {
        if (!flags.minus(g[eax], frame.read(0xbb450u, g[esp] + 0x7cu), 4u))
            return false;
        g[eax] = flags.logic(g[eax] & 0xffffu, 4u) * 3u;
        g[eax] = frame.read(0xbb462u, g[edi] + g[eax] * 4u + 8u);
        g[eax] = frame.read(0xbb466u, g[eax] + 0x14u);
        flags.minus(g[eax], none, 4u);
    }
    return flags.logic(frame.reg(edx, 1u), 1u) != 0;
}

void prepare_local_frame(Frame &frame) {
    auto &g = frame.gp;
    auto &flags = frame.flags;
    g[ebx] = frame.read(0xbb476u, g[ebx] + 0x44u);
    g[edx] = frame.read(0xbb479u, g[ebp] + 4u);
    g[eax] = flags.logic(g[ecx] & 0xffffu, 4u);
    g[edi] = g[eax] * 3u;
    frame.set(eax, frame.read(0xbb486u, g[ebx] + g[esi] + 2u, 1u), 1u);
    g[edi] = flags.shift(g[edi], 2u, 4u);
    g[ecx] = frame.read(0xbb48du, g[edi] + g[ebx] + 8u);
    frame.store(0xbb491u, g[esp] + 0x14u, g[ebx]);
    g[ebx] += g[esi] + 2u;
    frame.set(eax, flags.right(g[eax], 2u, 1u, false), 1u);
    frame.set(eax, flags.logic(g[eax] & 1u, 1u), 1u);
    g[edx] = flags.right(g[edx], 7u, 4u, false);
    const bool reconnect = flags.logic(g[edx] & 1u, 1u) != 0;
    frame.store(0xbb4a4u, g[esp] + 0x18u, g[ecx]);
    store_width(frame, 0xbb4a8u, g[esp] + 0x13u, 1u, g[eax]);
    if (reconnect) {
        g[eax] = flags.logic(frame.read(0xbb4aeu, g[ebp] + 4u) & 0xffffff7fu, 4u);
        frame.store(0xbb4b6u, g[ebp] + 4u, g[eax]);
        g[eax] = flags.right(g[eax], 8u, 4u, false);
        if (!flags.logic(g[eax] & 1u, 1u)) {
            g[eax] = frame.read(0xbb4c0u, 0x4eabc4u);
            if (flags.logic(g[eax], 4u) && flags.minus(frame.read(0xbb4c9u, g[eax], 1u), 0u, 1u)) {
                g[ecx] = frame.read(0xbb4ceu, g[esp] + 0x7cu);
                frame.push_word(0xbb4d2u, 0u);
                frame.push_word(0xbb4d4u, g[ecx]);
                frame.call(0xbb4d5u, 0xba630u, 0xbb4dau, 8u);
            }
        }
    }
    g[edx] = frame.read(0xbb4dau, g[esp] + 0x7cu);
    frame.push_word(0xbb4deu, 0xbb4e3u);
    native_campaign_clone_detail::unpark_child(frame, 0xbb4e3u);
    g[edx] = frame.read(0xbb4e3u, g[ebp] + 4u);
    g[edx] = flags.right(g[edx], 8u, 4u, false);
    if (flags.logic(g[edx] & 1u, 1u)) {
        g[eax] = frame.read(0xbb4eeu, g[esp] + 0x7cu);
        frame.push_word(0xbb4f2u, g[eax]);
        frame.call(0xbb4f3u, 0xba7e0u, 0xbb4f8u, 4u);
    }
    frame.set(ecx, frame.read(0xbb4f8u, g[ebp] + 0xc0u, 1u), 1u);
    frame.set(ecx, flags.right(g[ecx], 6u, 1u, false), 1u);
    if (flags.logic(g[ecx] & 1u, 1u)) {
        g[eax] = frame.read(0xbb506u, g[esp] + 0x14u);
        frame.set(ecx, frame.read(0xbb50au, g[eax] + g[esi] + 3u, 1u), 1u);
        g[edx] = flags.shift(1u, frame.reg(ecx, 1u), 4u);
        flags.logic(g[edx], 1u);
        if (!flags.sf) {
            g[eax] = frame.read(0xbb519u, g[esp] + 0x7cu);
            frame.call(0xbb51du, 0xba870u, 0xbb522u);
        }
    }
}

void publish_hierarchy(Frame &frame) {
    auto &g = frame.gp;
    auto &flags = frame.flags;
    g[ecx] = frame.read(0xbb522u, object_pool);
    g[edx] = frame.read(0xbb528u, g[ecx] + 0x44u);
    g[edi] = frame.read(0xbb52bu, g[edi] + g[edx] + 8u);
    g[eax] = Word(std::int16_t(frame.read(0xbb52fu, g[edi] + 0x116u, 2u)));
    g[edx] = frame.read(0xbb536u, g[esp] + 0x78u);
    frame.store(0xbb53au, g[ebp] + 0x14u, g[edx]);
    frame.set(edx, frame.read(0xbb53du, g[esp] + 0x80u, 2u), 2u);
    store_width(frame, 0xbb545u, g[ebp] + 0x18u, 1u, g[edx]);
    g[ecx] = frame.read(0xbb548u, g[ecx] + 0x44u);
    g[esi] = frame.read(0xbb54bu, g[esi] + g[ecx] + 8u);
    g[ecx] = frame.read(0xbb54fu, g[esp] + 0x18u);
    g[eax] = flags.plus(g[eax], g[edi], 4u);
    g[edi] = frame.read(0xbb555u, g[ecx] + 0x10u);
    frame.store(0xbb558u, g[esi] + 0xcu, g[edi]);
    g[esi] = frame.read(0xbb55bu, g[esp] + 0x7cu);
    frame.store(0xbb55fu, g[ecx] + 0x10u, g[esi]);
    const auto attached = flags.logic(frame.read(0xbb562u, g[ebx], 1u) | 0x80u, 1u);
    store_width(frame, 0xbb562u, g[ebx], 1u, attached);
    g[ecx] = none;
    frame.store(0xbb56au, g[ebp] + 0x28u, g[ecx]);
    store_width(frame, 0xbb56du, g[ebp] + 0x2cu, 2u, g[ecx]);
    frame.set(ecx, frame.read(0xbb571u, 0x474c24u, 2u), 2u);
    store_width(frame, 0xbb578u, g[ebp] + 0x2eu, 2u, g[ecx]);
    g[ecx] = flags.plus(Word(std::int16_t(g[edx])) * 0x34u, g[eax], 4u);
    g[eax] = g[esp] + 0x40u;
    frame.push_word(0xbb588u, 0xbb58du);
    native_affine_inverse_detail::run_private(frame);
}

__m128 multiply(__m128 first, __m128 second) {
    asm volatile("mulss %1,%0" : "+x"(first) : "x"(second));
    return first;
}

__m128 add(__m128 first, __m128 second) {
    asm volatile("addss %1,%0" : "+x"(first) : "x"(second));
    return first;
}

void project_local_frame(Frame &frame) {
    auto &g = frame.gp;
    auto &x = frame.xmm;
    const auto sp = g[esp];
    const auto load = [&](Word site, Word offset) { return frame.scalar(site, sp + offset); };
    const auto body = [&](Word site, Word offset) { return frame.scalar(site, g[ebp] + offset); };
    const auto store = [&](Word site, Word offset, __m128 value) {
        frame.store(site, sp + offset, Word(_mm_cvtsi128_si32(_mm_castps_si128(value))));
    };

    x[0] = load(0xbb58du, 0x40u);
    frame.flags.scalar_compare(x[0], frame.scalar(0xbb593u, 0x46a0d0u), true);
    x[2] = body(0xbb59au, 0x64u);
    x[6] = body(0xbb59fu, 0x6cu);
    x[5] = body(0xbb5a4u, 0x68u);
    frame.set(eax, (frame.flags.bits() & 0xd5u) | 2u, 1u, 8u);
    frame.flags.logic(frame.reg(eax, 1u, 8u) & 0x44u, 1u);
    store(0xbb5adu, 0x14u, x[2]);
    store(0xbb5b3u, 0x80u, x[6]);
    if (frame.flags.pf) {
        x[2] = multiply(x[0], x[2]);
        x[6] = multiply(x[0], x[6]);
        x[5] = multiply(x[0], x[5]);
        store(0xbb5d6u, 0x14u, x[2]);
        store(0xbb5dfu, 0x80u, x[6]);
    }

    x[0] = load(0xbb5e8u, 0x5cu);
    x[3] = load(0xbb5eeu, 0x50u);
    x[1] = add(multiply(x[0], x[6]), multiply(x[3], x[5]));
    x[4] = load(0xbb606u, 0x44u);
    x[1] = add(x[1], multiply(x[4], x[2]));
    x[1] = add(x[1], load(0xbb617u, 0x68u));
    store(0xbb61du, 0x34u, x[1]);
    x[1] = load(0xbb623u, 0x60u);
    x[7] = multiply(x[1], x[6]);
    x[6] = multiply(load(0xbb630u, 0x54u), x[5]);
    x[7] = add(x[7], x[6]);
    x[6] = multiply(load(0xbb63eu, 0x48u), x[2]);
    x[7] = add(x[7], x[6]);
    x[7] = add(x[7], load(0xbb64cu, 0x6cu));
    x[2] = load(0xbb652u, 0x64u);
    store(0xbb658u, 0x38u, x[7]);
    x[7] = multiply(load(0xbb65eu, 0x58u), x[5]);
    x[5] = load(0xbb668u, 0x4cu);
    x[5] = multiply(x[5], load(0xbb66eu, 0x14u));
    x[6] = multiply(x[2], load(0xbb677u, 0x80u));
    x[6] = add(add(x[6], x[7]), x[5]);
    x[6] = add(x[6], load(0xbb688u, 0x70u));
    x[5] = body(0xbb68eu, 0x74u);
    store(0xbb693u, 0x3cu, x[6]);

    x[6] = body(0xbb699u, 0x78u);
    x[7] = add(multiply(x[0], x[6]), multiply(x[3], x[5]));
    x[5] = body(0xbb6acu, 0x70u);
    x[6] = multiply(x[4], x[5]);
    x[5] = body(0xbb6bcu, 0x78u);
    x[7] = add(x[7], x[6]);
    store(0xbb6c5u, 0x28u, x[7]);
    x[7] = load(0xbb6cbu, 0x54u);
    x[6] = multiply(x[1], x[5]);
    x[5] = body(0xbb6d8u, 0x74u);
    x[7] = multiply(x[7], x[5]);
    x[5] = body(0xbb6e1u, 0x70u);
    x[6] = add(x[6], x[7]);
    x[7] = multiply(load(0xbb6eau, 0x48u), x[5]);
    x[5] = body(0xbb6f4u, 0x78u);
    x[6] = add(x[6], x[7]);
    x[7] = load(0xbb6fdu, 0x58u);
    store(0xbb703u, 0x2cu, x[6]);
    x[6] = multiply(x[2], x[5]);
    x[5] = body(0xbb710u, 0x74u);
    x[7] = multiply(x[7], x[5]);
    x[5] = body(0xbb719u, 0x70u);
    x[6] = add(x[6], x[7]);
    x[7] = multiply(load(0xbb722u, 0x4cu), x[5]);
    x[5] = body(0xbb72cu, 0x7cu);
    x[6] = add(x[6], x[7]);
    x[7] = body(0xbb735u, 0x84u);
    store(0xbb73du, 0x30u, x[6]);

    x[6] = body(0xbb743u, 0x80u);
    x[3] = multiply(x[3], x[6]);
    x[0] = add(multiply(x[0], x[7]), x[3]);
    x[4] = multiply(x[4], x[5]);
    x[0] = add(x[0], x[4]);
    store(0xbb75fu, 0x1cu, x[0]);
    x[1] = multiply(x[1], x[7]);
    x[0] = load(0xbb769u, 0x54u);
    g[eax] = frame.read(0xbb76fu, sp + 0x7cu);
    x[1] = add(x[1], multiply(x[0], x[6]));
    x[0] = multiply(load(0xbb77bu, 0x48u), x[5]);
    x[1] = add(x[1], x[0]);
    x[0] = multiply(load(0xbb789u, 0x58u), x[6]);
    x[2] = add(multiply(x[2], x[7]), x[0]);
    x[0] = multiply(load(0xbb79bu, 0x4cu), x[5]);
    x[2] = add(x[2], x[0]);
    g[edi] = sp + 0x1cu;
    g[esi] = sp + 0x28u;
    store(0xbb7b1u, 0x20u, x[1]);
    store(0xbb7b7u, 0x24u, x[2]);
    frame.push_word(0xbb7bdu, 0xbb7c2u);
}

Stage link(Frame &frame) {
    if (admit_link(frame)) {
        prepare_local_frame(frame);
        publish_hierarchy(frame);
        project_local_frame(frame);
        return Stage::local_basis_pending;
    }
    auto &g = frame.gp;
    g[edi] = frame.pop_word(0xbb8aau);
    g[esi] = frame.pop_word(0xbb8abu);
    g[ebp] = frame.pop_word(0xbb8acu);
    g[ebx] = frame.pop_word(0xbb8adu);
    g[esp] = frame.flags.plus(g[esp], 0x64u, 4u);
    frame.finish(0xbb8b1u, 0xbb1e5u, 12u);
    return Stage::rejected;
}
#endif
} // namespace

NativeCampaignCloneLinkStageTu15 native_campaign_clone_attachment_link_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        const auto result = link(frame);
        abi = frame.save();
        return result;
    } catch (...) {
        abi = frame.save();
        throw;
    }
#else
    throw std::runtime_error("Exact native clone hierarchy attachment requires the x86 FP backend");
#endif
}

} // namespace halo2

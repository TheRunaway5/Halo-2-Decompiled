#include "halo2/native_campaign_cinematic_clone_wake_tu15.hpp"

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "gameplay/objects/native_tu15_wake_chain.hpp"
#include "gameplay/objects/native_tu15_wake_children.hpp"
#include "gameplay/objects/native_tu15_wake_tree.hpp"
#include "physics/runtime/native_tu15_entity_dirty_frame.hpp"
#include "physics/runtime/native_tu15_root_flag.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
using namespace native_object_tick_detail::boundary;
constexpr Word object_pool = 0x4ecbd0u;
constexpr Word none = 0xffffffffu;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
using WakeTrace = native_object_tick_detail::Trace<Frame>;

void run_wake_chain(Frame &frame) {
    native_wake_chain_detail::Wake wake(frame, nullptr, static_cast<WakeTrace *>(nullptr));
    wake.load();
    wake.run();
}

void wake_ancestors(Frame &frame, Word site, Word continuation) {
    frame.push_word(site, continuation);
    run_wake_chain(frame);
}

void wake_held_object(Frame &frame) {
    auto &g = frame.gp;
    auto &flags = frame.flags;
    if (!frame.reg(edx, 1u))
        throw std::runtime_error("Clone attachment wake requires its actual deferred caller");
    g[eax] = frame.read(0xbbbc0u, g[esp] + 4u);
    frame.push_word(0xbbbc4u, g[ebx]);
    frame.push_word(0xbbbc5u, g[ebp]);
    g[eax] = flags.logic(g[eax] & 0xffffu, 4u);
    frame.push_word(0xbbbcbu, g[esi]);
    g[esi] = frame.read(0xbbbccu, object_pool);
    frame.push_word(0xbbbd2u, g[edi]);
    g[edi] = g[eax] * 3u;
    g[eax] = frame.read(0xbbbd6u, g[esi] + 0x44u);
    g[edi] = flags.shift(g[edi], 2u, 4u);
    g[ecx] = frame.read(0xbbbdcu, g[eax] + g[edi] + 3u, 1u);
    g[ebp] = frame.read(0xbbbe1u, g[eax] + g[edi] + 8u);
    g[eax] = flags.plus(g[eax], g[edi], 4u);
    g[ebx] = flags.shift(1u, g[ecx], 4u);
    bool physics_active = false;
    if (flags.logic(g[ebx] & 0x1883u, 4u)) {
        frame.set(ecx, frame.read(0xbbbf6u, g[ebp] + 0xc0u, 1u), 1u);
        frame.set(ecx, flags.right(g[ecx], 6u, 1u, false), 1u);
        if (flags.logic(g[ecx] & 1u, 1u)) {
            g[eax] = frame.read(0xbbc04u, g[ebp] + 0xb4u);
            physics_active = flags.minus(g[eax], none, 4u) != 0;
        }
    }
    flags.logic(frame.reg(edx, 1u), 1u);
    if (!physics_active) {
        const auto address = g[ebp] + 0xc1u;
        const auto marked = flags.logic(frame.read(0xbbc56u, address, 1u) | 1u, 1u);
        w(frame.memory, frame.observe, 0xbbc56u, address, 1u, marked);
    }

    const bool item = flags.logic(g[ebx] & 0x1cu, 1u) != 0;
    const bool projectile = !item && flags.logic(g[ebx] & 0x20u, 1u) != 0;
    if (item || projectile) {
        const auto header_register = item ? eax : ecx;
        g[header_register] = frame.read(item ? 0xbbc49u : 0xbbc64u, g[esi] + 0x44u);
        g[edi] = frame.read(item ? 0xbbc4cu : 0xbbc67u, g[header_register] + g[edi] + 8u);
        g[eax] = frame.read(0xbbc6bu, g[edi] + 0xd4u);
        if (flags.minus(g[eax], none, 4u)) {
            frame.push_word(0xbbc76u, 0x400u);
            frame.push_word(0xbbc7bu, g[eax]);
            frame.push_word(0xbbc7cu, 0xbbc81u);
            native_tu15_mark_entity_dirty_frame(frame, 0xbbc81u);
        }
    }
    g[edi] = frame.pop_word(0xbbc81u);
    g[esi] = frame.pop_word(0xbbc82u);
    g[ebp] = frame.pop_word(0xbbc83u);
    g[ebx] = frame.pop_word(0xbbc84u);
    frame.finish(0xbbc85u, 0xbb7ecu, 4u);
}

void prepare_rebuild(Frame &frame) {
    auto &g = frame.gp;
    g[eax] = frame.read(0xbb7ecu, g[esp] + 0x78u);
    frame.push_word(0xbb7f0u, 0xbb7f5u);
    native_root_flag_detail::RootFlag root(frame, nullptr, static_cast<native_object_tick_detail::Trace<Frame> *>(nullptr));
    root.load();
    root.run();
    if (frame.flags.logic(frame.reg(eax, 1u), 1u)) {
        frame.push_word(0xbb7f9u, 0u);
        frame.push_word(0xbb7fbu, 0u);
        frame.push_word(0xbb7fdu, 1u);
        frame.push_word(0xbb7ffu, 0u);
        frame.push_word(0xbb801u, g[esi]);
        frame.call(0xbb802u, 0xc0f60u, 0xbb807u, 20u);
    }
    frame.push_word(0xbb807u, g[esi]);
    frame.push_word(0xbb808u, 0xbb80du);
}

void root_ancestor(Frame &frame, Word continuation) {
    auto &g = frame.gp;
    auto &flags = frame.flags;
    g[eax] = flags.logic(none, 4u);
    if (flags.minus(g[ecx], none, 4u)) {
        g[eax] = frame.read(0xbcfb8u, object_pool);
        g[edx] = frame.read(0xbcfbdu, g[eax] + 0x44u);
        do {
            g[eax] = g[ecx];
            g[ecx] = flags.logic(g[ecx] & 0xffffu, 4u) * 3u;
            g[ecx] = frame.read(0xbcfcbu, g[edx] + g[ecx] * 4u + 8u);
            g[ecx] = frame.read(0xbcfcfu, g[ecx] + 0x14u);
        } while (flags.minus(g[ecx], none, 4u));
    }
    frame.finish(0xbcfd7u, continuation);
}

void wake_children(Frame &frame) {
    auto chain = run_wake_chain;
    auto child = wake_children;
    native_wake_children_detail::WakeChildren wake(frame, nullptr, static_cast<WakeTrace *>(nullptr), chain, child);
    wake.load();
    wake.run();
}

void wake_attachment_tree(Frame &frame) {
    auto resolve = [](Frame &state) { root_ancestor(state, 0xbda79u); };
    auto chain = run_wake_chain;
    auto children = wake_children;
    native_wake_tree_detail::Wake wake(frame, nullptr, static_cast<WakeTrace *>(nullptr), resolve, chain, children);
    wake.load();
    wake.run();
}

void publish_and_finish(Frame &frame) {
    auto &g = frame.gp;
    auto &flags = frame.flags;
    frame.set(edx, frame.read(0xbb80du, g[ebx], 1u), 1u);
    frame.set(edx, flags.logic(g[edx] | 0x20u, 1u), 1u);
    g[ecx] = g[esi];
    frame.at(0xbb814u);
    w(frame.memory, frame.observe, 0xbb814u, g[ebx], 1u, g[edx]);
    frame.push_word(0xbb816u, 0xbb81bu);
    root_ancestor(frame, 0xbb81bu);
    g[edi] = g[eax];
    g[eax] = flags.logic(g[eax] & 0xffffu, 4u);
    g[edx] = g[eax] * 3u;
    g[eax] = frame.read(0xbb825u, object_pool);
    g[ecx] = frame.read(0xbb82au, g[eax] + 0x44u);
    frame.set(eax, frame.read(0xbb82du, g[ecx] + g[edx] * 4u + 2u, 1u), 1u);
    const bool parked = flags.logic(g[eax] & 1u, 1u) != 0;
    g[ebx] = g[ecx] + g[edx] * 4u;
    if (!parked && flags.minus(frame.read(0xbb838u, g[ebx] + 4u, 2u), 0xffffu, 2u)) {
        g[eax] = Word(std::int16_t(frame.read(0xbb83fu, g[ebx] + 4u, 2u)));
        g[ecx] = flags.logic(g[eax] & 0x1fu, 4u);
        g[edx] = flags.shift(1u, g[ecx], 4u);
        g[ecx] = frame.read(0xbb84fu, 0x4f3218u);
        g[eax] = flags.right(g[eax], 5u, 4u, true);
        if (flags.logic(frame.read(0xbb858u, g[ecx] + g[eax] * 4u + 0x11b8u) & g[edx], 4u))
            frame.call(0xbb861u, 0xb92c0u, 0xbb866u);
    }
    frame.set(eax, frame.read(0xbb866u, g[esp] + 0x13u, 1u), 1u);
    if (flags.logic(frame.reg(eax, 1u), 1u) && !flags.logic(frame.read(0xbb86eu, g[ebx] + 2u, 1u) & 4u, 1u)) {
        g[eax] = g[edi];
        frame.push_word(0xbb876u, 0xbb87bu);
        wake_attachment_tree(frame);
    }
    g[eax] = frame.read(0xbb87bu, g[esp] + 0x78u);
    wake_ancestors(frame, 0xbb87fu, 0xbb884u);
    g[eax] = g[esi];
    wake_ancestors(frame, 0xbb886u, 0xbb88bu);
    if (!flags.minus(frame.read(0xbb88bu, g[ebp] + 0xb4u), none, 4u)) {
        frame.call(0xbb894u, 0x1496f0u, 0xbb899u);
        frame.push_word(0xbb899u, g[esi]);
        frame.push_word(0xbb89au, g[esi]);
        frame.call(0xbb89bu, 0x1cc290u, 0xbb8a0u, 8u);
        frame.call(0xbb8a0u, 0x282c10u, 0xbb8a5u);
        frame.call(0xbb8a5u, 0x1496f0u, 0xbb8aau);
    }
    g[edi] = frame.pop_word(0xbb8aau);
    g[esi] = frame.pop_word(0xbb8abu);
    g[ebp] = frame.pop_word(0xbb8acu);
    g[ebx] = frame.pop_word(0xbb8adu);
    g[esp] = flags.plus(g[esp], 0x64u, 4u);
    frame.finish(0xbb8b1u, 0xbb1e5u, 12u);
}
#endif

enum class Entry { deferred_wake, after_refresh };
void run(Entry entry, SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        if (entry == Entry::deferred_wake) {
            wake_held_object(frame);
            prepare_rebuild(frame);
        } else {
            publish_and_finish(frame);
        }
        abi = frame.save();
    } catch (...) {
        abi = frame.save();
        throw;
    }
#else
    throw std::runtime_error("Exact native clone attachment wake requires the x86 FP backend");
#endif
}
} // namespace

void native_campaign_clone_attachment_wake_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run(Entry::deferred_wake, memory, abi, fp, services, observe);
}

void native_campaign_clone_attachment_after_refresh_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run(Entry::after_refresh, memory, abi, fp, services, observe);
}

} // namespace halo2

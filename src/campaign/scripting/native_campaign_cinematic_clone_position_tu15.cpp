#include "halo2/native_campaign_cinematic_clone_position_tu15.hpp"

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_cluster_notify.hpp"
#include "physics/runtime/native_tu15_entity_dirty_frame.hpp"
#include "physics/runtime/native_tu15_object_motion_update.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
using namespace native_object_tick_detail::boundary;
enum class Caller { world_pose, parent_node_pose };

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
void relocate(Frame &frame) {
    Word instruction = 0xb9460u;
    const auto disconnect = [](Frame &child) { child.required(0xb949cu, 0xba7e0u, false); };
    const auto notify_entity = [&](Frame &child) { native_tu15_mark_entity_dirty_frame(child, instruction + 5u); };
    const auto update_cluster = [&](Frame &child) {
        const auto notify_cluster = [](Frame &cluster) { cluster.required(0x1cd68du, 0x1dc270u, false); };
        native_cluster_notify_detail::ClusterNotify notify(child, &instruction,
            static_cast<native_object_tick_detail::Trace<Frame> *>(nullptr), notify_cluster);
        notify.load();
        notify.run();
    };
    const auto reconnect = [](Frame &child) { child.required(0xb95bbu, 0xba630u, false); };
    native_object_motion_update_detail::Adapter motion(frame, &instruction,
        static_cast<native_object_tick_detail::Trace<Frame> *>(nullptr), disconnect, notify_entity,
        update_cluster, reconnect);
    motion.load();
    motion.run();
}

void prepare_link(Frame &frame) {
    auto &g = frame.gp;
    g[edx] = frame.read(0xbb1d2u, g[esp] + 0x68u);
    g[eax] = frame.read(0xbb1d6u, g[esp] + 0x14cu);
    frame.push_word(0xbb1ddu, g[edx]);
    frame.push_word(0xbb1deu, g[ebp]);
    frame.push_word(0xbb1dfu, g[eax]);
    frame.push_word(0xbb1e0u, 0xbb1e5u);
}

void prepare_wake(Frame &frame) {
    frame.push_word(0xbb7e4u, frame.gp[esi]);
    frame.set(edx, 1u, 1u);
    frame.push_word(0xbb7e7u, 0xbb7ecu);
}
#endif

void run_relocation(Caller caller,
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        relocate(frame);
        if (caller == Caller::world_pose)
            prepare_link(frame);
        else
            prepare_wake(frame);
        abi = frame.save();
    } catch (...) {
        abi = frame.save();
        throw;
    }
#else
    throw std::runtime_error("Exact native clone attachment relocation requires the x86 FP backend");
#endif
}
} // namespace

void native_campaign_clone_attachment_position_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run_relocation(Caller::world_pose, memory, abi, fp, services, observe);
}

void native_campaign_clone_attachment_local_position_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    run_relocation(Caller::parent_node_pose, memory, abi, fp, services, observe);
}

} // namespace halo2

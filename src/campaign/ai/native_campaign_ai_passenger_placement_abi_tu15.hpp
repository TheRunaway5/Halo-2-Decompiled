#pragma once

#include "campaign/ai/native_campaign_ai_passenger_unlink_abi_tu15.hpp"
#include "physics/runtime/native_tu15_cluster_notify.hpp"
#include "physics/runtime/native_tu15_object_motion_update.hpp"

namespace halo2::native_campaign_ai_passenger_placement_abi_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace action = native_campaign_ai_vehicle_exit_action_abi_tu15;
namespace detach = native_campaign_ai_vehicle_detach_policy_abi_tu15;

inline constexpr Word entry = 0xb9460u;
inline constexpr Word call_site = 0xb9650u;
inline constexpr Word continuation = 0xb9655u;
inline constexpr Word rebuild_site = 0xb959cu;
inline constexpr Word rebuild_owner = 0xbf050u;

inline bool admits_placement(const SourcePhysicsContactMemory &memory, Word unit) {
    if (unit == action::none)
        return false;
    const auto body = action::unit_body(memory, unit);
    if (!body || r(memory, body + 0xaau, 1u) != 1u ||
        r(memory, body + 0x14u, 4u) != action::none || r(memory, body + 0xd4u, 4u) != action::none ||
        (r(memory, body + 4u, 4u) & 0x100u))
        return false;
    const auto cluster = r(memory, body + 0xb4u, 4u);
    if (cluster == action::none)
        return true;
    const auto pool = r(memory, native_cluster_notify::globals::clusters, 4u);
    if (!pool || (cluster & 0xffffu) >= r(memory, pool + 0x20u, 4u))
        return false;
    const auto records = r(memory, pool + native_cluster_notify::datum_data, 4u);
    if (!records)
        return false;
    constexpr Word stride = sizeof(native_cluster_notify::ClusterRecord);
    const auto row = records + stride * (cluster & 0xffffu);
    if (r(memory, row, 2u) != (cluster >> 16u))
        return false;
    const auto flags = r(memory, row + offsetof(native_cluster_notify::ClusterRecord, flags), 4u);
    // The placement frame passes a clear second cluster-notice argument.
    return (flags & (native_cluster_notify::cluster_flags::sealed |
        native_cluster_notify::cluster_flags::second_gate)) != 0;
}

inline void notify_cluster(Frame &frame) {
    const auto notify = [](Frame &child) { child.required(0x1cd68du, 0x1dc270u, false); };
    const auto *cursor = frame.live_instruction_cursor();
    native_cluster_notify_detail::ClusterNotify<Frame, decltype(notify)> owner(
        frame, cursor ? cursor->position : nullptr, nullptr, notify);
    owner.load();
    owner.run();
}

inline void publish_placement(Frame &frame) {
    const auto disconnect = [](Frame &child) { child.required(0xb949cu, 0xba7e0u, false); };
    const auto entity_notice = [](Frame &) {
        throw std::runtime_error("Passenger placement entered the replicated-object notification path");
    };
    const auto reconnect = [](Frame &child) { child.required(0xb95bbu, 0xba630u, false); };
    const auto *cursor = frame.live_instruction_cursor();
    native_object_motion_update_detail::Adapter<Frame, decltype(disconnect), decltype(entity_notice),
        decltype(notify_cluster), decltype(reconnect)> owner(
        frame, cursor ? cursor->position : nullptr, nullptr, disconnect, entity_notice, notify_cluster, reconnect);
    owner.load();
    owner.run();
}

inline bool try_run_to_node_rebuild(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    const auto sp = abi.gp[4];
    if (call.tail || call.instruction != call_site || call.target != entry || (abi.eflags & 0x400u) ||
        r(memory, sp, 4u) != continuation || !r(memory, sp + 8u, 4u) || !r(memory, sp + 12u, 4u) ||
        !r(memory, sp + 16u, 4u) || r(memory, sp + 20u, 4u) || r(memory, sp + 24u, 4u) != 1u ||
        r(memory, sp + 28u, 4u) != 1u || r(memory, sp + 32u, 4u) || r(memory, sp + 36u, 4u) ||
        !admits_placement(memory, r(memory, sp + 4u, 4u)))
        return false;
    detach::run_original_frame(memory, abi, fp, services, observe, publish_placement);
    return true;
}

} // namespace halo2::native_campaign_ai_passenger_placement_abi_tu15

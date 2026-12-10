#pragma once

#include "campaign/native_campaign_map_player_cold_services_tu15.hpp"
#include "campaign/native_campaign_map_player_creation_tu15.hpp"

namespace halo2::native_campaign_map_player_cold_roster_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace creation = native_campaign_map_player_creation_tu15;
namespace record = native_campaign_map_player_record_tu15;
namespace configuration = native_campaign_map_player_configuration_tu15;
namespace profile = native_campaign_map_player_profile_tu15;
namespace leaves = native_campaign_map_player_cold_services_tu15;

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe = {}) {
    if (call.tail || call.target != creation::entry || call.instruction != creation::call_site || abi.gp[7] >= 16u)
        return false;
    if (r(memory, abi.gp[4], 4u) != creation::continuation)
        return false;
    const auto game = r(memory, 0x4f3218u, 4u);
    const auto options = abi.gp[3];
    if (options != game + 0x2dcu + 0xe4u * abi.gp[7] ||
        !r(memory, options, 1u) ||
        r(memory, options + 2u, 2u) != 0xffffu || r(memory, options + 4u, 4u) != 0xffffffffu ||
        (r(memory, 0x4dc040u, 1u) && !r(memory, 0x4dc04bu, 1u)))
        return false;
    const Frame admission(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    if (abi.active_mmx || native_datum_specific_detail::initialize_reference_mode() ||
        !native_datum_specific_detail::admitted(admission, 0x16e7f0u, 0x16e891u) ||
        !leaves::no_rule_owner(admission))
        return false;

    auto owned = services;
    owned.required_owner = [&](auto &bank, const auto &child, auto &state, const auto &observer) {
        if (!child.tail) {
            if (child.instruction == 0x14e747u && child.target == record::entry) {
                record::run(bank, state, fp, owned, observer);
                return;
            }
            if (child.instruction == 0x14edc9u && child.target == configuration::entry) {
                configuration::run(bank, state, fp, owned, observer);
                return;
            }
            if (child.instruction == 0x14ea3cu && child.target == profile::entry) {
                profile::run(bank, state, fp, owned, observer);
                return;
            }
        }
        if (!leaves::run(bank, state, child, fp, owned, observer))
            throw std::runtime_error("No native owner for the admitted cold campaign player child");
    };
    creation::run(memory, abi, fp, owned, observe);
    return true;
}
} // namespace halo2::native_campaign_map_player_cold_roster_tu15

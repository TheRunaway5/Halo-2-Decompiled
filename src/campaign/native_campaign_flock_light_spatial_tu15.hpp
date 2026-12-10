#pragma once

#include "physics/runtime/native_tu15_datum_delete_abi.hpp"
#include "physics/runtime/native_tu15_partition_removal.hpp"
#include "physics/runtime/native_tu15_partition_unlink.hpp"

namespace halo2::native_campaign_flock_light_spatial_tu15 {

inline bool partition_present(const SourcePhysicsContactMemory &memory) {
    using physics_step_detail::r;
    return r(memory,0x4ecbe0u,4) && r(memory,0x4ecbe4u,4) && r(memory,0x4ecbe8u,4);
}

// C5250 and C3750 each publish the original 1D30F0 frame. Its reference
// and entry chains share the native 16E8A0 datum-free owner.
template<class State> void remove_partition(State &s) {
    const auto *instruction=s.literal_service_sites?s.live_instruction_cursor():nullptr;
    auto *cursor=instruction?instruction->position:nullptr;
    const auto release=[](State &selected,std::uint32_t,std::uint32_t) {
        native_datum_delete_detail::run_source_abi(selected);
    };
    native_partition_removal_detail::Removal<State,decltype(release)> removal(s,cursor,nullptr,release);
    removal.load();
    removal.run();
}

template<class State> void unlink_light(State &s) {
    const auto *instruction=s.literal_service_sites?s.live_instruction_cursor():nullptr;
    auto *cursor=instruction?instruction->position:nullptr;
    const auto remove=[](State &child) {remove_partition(child);};
    native_partition_unlink_detail::PartitionUnlink<State,decltype(remove)> unlink(s,cursor,nullptr,remove);
    unlink.load();
    unlink.run();
}

} // namespace halo2::native_campaign_flock_light_spatial_tu15

#pragma once
#include "halo2/source_physics_store_observers_tu15.hpp"
#include "gameplay/objects/native_tu15_object_body_source_owner.hpp"

namespace halo2::native_object_lookup_copies_detail {
// Complete Scene/Sandbox/Particle owners are authenticated independently.
template<bool Literal=true,class State>std::uint32_t bridge(State&state){
    if constexpr(Literal) {
        if(state.image==SourcePhysicsContactImage::TitleUpdate15 && state.observe &&
           source_physics_store_observer_is_read_only_tu15(state.observe) &&
           !native_object_body_owner_detail::reference()) {
            if constexpr(requires{state.selected_observation_pcs;}) {
                if(!state.selected_observation_pcs) return 0u;
            }
            native_object_body_detail::run_observed(state);
            return 0xffffffffu;
        }
    }
    return native_object_body_owner_detail::bridge<Literal>(state);
}
} // namespace halo2::native_object_lookup_copies_detail

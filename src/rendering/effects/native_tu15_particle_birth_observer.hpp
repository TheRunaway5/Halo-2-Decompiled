#pragma once

#include "halo2/native_weapon_effect_birth_color_observer.hpp"
#include <cstdlib>

namespace halo2::native_particle_birth_observer_detail {
inline bool qualified(const SourcePhysicsContactRecordObserver &observer) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PARTICLE_BIRTH_OBSERVER");
        return value && *value;
    }();
    return !reference && NativeWeaponEffectBirthColorCollector::qualified(observer);
}

// Borrow the observer only while the exact instruction policy remains
// active. Each caller must repeat this check after a service call. Stores
// continue to notify the collector, including nested birth colors.
template<class State> bool active(const State& s) {
    if (!s.observe || !s.services.instruction || !s.instruction_cursor) return false;
    const auto* cursor = s.live_instruction_cursor();
    return cursor && State::has_literal_service_sites(*cursor) &&
        !cursor->observation_only_stores && qualified(s.observe);
}
} // namespace halo2::native_particle_birth_observer_detail

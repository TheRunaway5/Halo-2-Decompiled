#pragma once

// These copies of the TU1.5 routines have the same operations as LiveSupport,
// with different local and dispatched children. Keep a single implementation
// and use the authenticated route and verifier from the actual caller.
#include "physics/runtime/native_tu15_scalar_sse.hpp"
#include "physics/runtime/native_tu15_update_filter_service.hpp"
#include "physics/runtime/native_tu15_update_occlusion_service.hpp"
#include "physics/runtime/native_tu15_update_radial_service.hpp"
#include "physics/runtime/native_tu15_update_radial_target_service.hpp"

namespace halo2::native_area_damage {
using native_update_common::Word;
namespace action = native_update_common::actions;
using Resolve = Word (*)(Word, SourcePhysicsContactImage);

template<Word Entry, Word End, class State, class Route, class Reference>
Word bridge(State& s, Route route, Reference reference, Resolve resolve = nullptr) {
    static_assert(native_update_common::entry(Entry).last == End);
    if constexpr (Entry == 0xd94e0) {
        return action::radial_occlusion(s, reference, route, resolve);
    } else if constexpr (Entry == 0xd91d0) {
        return action::service<Entry, action::RadialService>(s, reference, route);
    } else if constexpr (Entry == 0xd9a30) {
        return action::service<Entry, action::RadialTargetService>(s, reference, route);
    } else {
        static_assert(Entry == 0xd9830 || Entry == 0xd9910 || Entry == 0xd9a00 || Entry == 0xbd020);
        return action::service<Entry, action::FilterService>(s, reference, route);
    }
}
} // namespace halo2::native_area_damage

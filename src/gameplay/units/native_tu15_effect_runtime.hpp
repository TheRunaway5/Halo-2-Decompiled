#pragma once

#include "gameplay/units/native_tu15_effect_runtime_rows.hpp"
#include "gameplay/units/native_tu15_effect_runtime_transform.hpp"
#include "gameplay/units/native_tu15_effect_runtime_locations.hpp"
#include "gameplay/units/native_tu15_effect_runtime_event.hpp"
#include "gameplay/units/native_tu15_effect_runtime_part.hpp"
#include "gameplay/units/native_tu15_effect_runtime_release.hpp"
#include "gameplay/units/native_tu15_effect_runtime_transition.hpp"
#include "gameplay/units/native_tu15_effect_runtime_animation.hpp"

namespace halo2::native_effect_runtime {
template<Word Entry, Word End, class State, class Route>
Word bridge(State& state, Spill spill, Resolve resolve, Route route) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_EFFECT_RUNTIME");
    if (disabled) return none;
    using Base = Call<Entry, End, State, Route>;
    constexpr bool location = Entry == 0x17b1f0 || Entry == 0x17b450 || Entry == 0x17b580;
    constexpr bool release = Entry == 0x17a030 || Entry == 0x17a2f0 || Entry == 0x17a380;
    constexpr bool transition = Entry == 0x1e10f0 || Entry == 0x10af40 || Entry == 0x10a8d0 ||
                                Entry == 0xcc1e0 || Entry == 0xc0680;
    using Records = std::conditional_t<location, Locations<Entry, Base>,
                    std::conditional_t<Entry == 0x179230, Transform<Base>, Rows<Entry, Base>>>;
    using Effects = std::conditional_t<Entry == 0x17d210, Event<Base>,
                  std::conditional_t<Entry == 0x17d730, Part<Base>,
                  std::conditional_t<release, Release<Entry, Base>, Records>>>;
    using Owner = std::conditional_t<Entry == 0x112a80, Animation<Base>,
                  std::conditional_t<transition, Transition<Entry, Base>, Effects>>;
    Owner owner(state, spill, resolve, route);
    return owner.run([&] { owner.execute(); });
}
} // namespace halo2::native_effect_runtime

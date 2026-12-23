#pragma once
// Included only after the authenticated SandboxSpecial dispatch and model
// owner. Its private LiveState and child selection must stay in that unit.
#include "gameplay/objects/native_tu15_first_person_model_preparation.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"

namespace halo2::native_frame_first_person_models {
template<class Live, class Route>
void collect(State &parent, Word *cursor, const Input &a, Route route) {
    Live child{parent.memory, parent.observe, parent.services, parent.image};
    native_frame_tick::copy_live_state(child, parent);
    using Model = native_first_person_model_preparation::Frame<Live, Route, false>;
    Model frame{child, cursor, nullptr, route, &a};
    try {
        frame.load();
        frame.run();
        native_first_person_model_preparation::coverage().fetch_or(frame.hit, std::memory_order_relaxed);
    } catch (...) {
        native_frame_tick::copy_live_state(parent, child);
        throw;
    }
    native_frame_tick::copy_live_state(parent, child);
}

void enter(State &parent, Word *cursor, const Input &a) {
    collect<LiveState>(parent, cursor, a, [](auto &v, Word target, Word site) {
        dispatch(v, target, site, false);
    });
}
} // namespace halo2::native_frame_first_person_models

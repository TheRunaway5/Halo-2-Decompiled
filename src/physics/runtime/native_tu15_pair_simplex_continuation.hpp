#pragma once
#include "physics/runtime/native_tu15_simplex_owner_source.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace halo2::native_frame_simplex {
inline void copy_pair_state(State &to, const State &from) {
    native_frame_tick::copy_live_state(to, from);
}

template<class Selected, class Call>
void resume_pair(State &parent, Call child) {
    Selected selected{parent.memory, parent.observe, parent.services, parent.image};
    selected.selected_observation_pcs = true;
    copy_pair_state(selected, parent);
    native_simplex_source_owner_detail::NoInstructionHook hook;
    native_simplex_owner_retained_detail::Frame<Selected, Call, decltype(hook)> solver{selected, child, hook};
    try {
        native_tu15_simplex_after_initialization(solver);
    } catch (...) {
        copy_pair_state(parent, selected);
        throw;
    }
    copy_pair_state(parent, selected);
}
} // namespace halo2::native_frame_simplex
#endif

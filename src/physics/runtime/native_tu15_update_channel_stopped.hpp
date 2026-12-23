#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_animation_systems.hpp"

namespace halo2::native_update_common::actions {
// E8D50 is the channel predicate called by 1D5320. The AI provider
// observes title-update addresses directly. A disabled channel never
// consults its state byte, even if it crosses a page boundary.
template<Word Entry, class State, class Route>
struct ChannelStopped : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::s; using Base::f; using Base::g; using Base::flags;
    using Channel = native_frame_animation::logic::Channel;
    bool running() {
        constexpr Word offset = offsetof(Channel, state);
        const Fields state(s.memory, g[eax] + offset, 2);
        return flags.logic(f.template field<1>(0xe8d50, state, offsetof(Channel, controls) - offset) & 1, 1) &&
               !flags.logic(f.template field<1>(0xe8d56, state, 0) & 9, 1);
    }
    Word run() {
        static_assert(Entry == 0xe8d50);
        const bool active = running();
        // The original TEST records the active bit before SETE inverts
        // the answer in AL. Both EAX and ECX return that inverted bit.
        flags.logic(Word(active), 1);
        g[eax] = g[ecx] = Word(!active);
        return Base::leave(active ? 0xe8d6a : 0xe8d76, 0);
    }
};
} // namespace halo2::native_update_common::actions

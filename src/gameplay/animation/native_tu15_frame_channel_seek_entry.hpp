#pragma once
#include "gameplay/animation/native_tu15_frame_channel_seek.hpp"
#include "gameplay/animation/native_tu15_channel_advance.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"

namespace halo2::native_frame_channel_seek {
// The channel is consumed before any child can run. The remaining five
// roles can be forwarded only when 1E5C80 cannot call out before the first
// event. The event may change the argument slots, channel, owner or variant.
// Every later role goes back to the live address, including re-reads of
// the same slot. Commit all stores before publishing a forwarded copy.
template<class Frame>
struct Prepared : native_object_tick_detail::boundary::Memory<Frame> {
    using Base = native_object_tick_detail::boundary::Memory<Frame>;
    using Access = native_channel_advance_detail::Access;
    const Input &a;
    Word step{}, old_frame{};

    Word load32(Access role, Word address) {
        if (a.resources && role != Access::channel_argument) return Base::load32(role, address);
        Word value;
        switch (role) {
        case Access::channel_argument: value = a.channel; break;
        case Access::frame_argument: value = a.frame; break;
        case Access::context_load: value = a.context; break;
        case Access::owner_load: value = a.owner; break;
        case Access::step_load: value = step; break;
        case Access::old_frame_load: value = old_frame; break;
        default: return Base::load32(role, address);
        }
        this->b.loaded(role, address, value);
        return value;
    }
    void store32(Access role, Word address, Word value) {
        Base::store32(role, address, value);
        if (role == Access::step_store || role == Access::step_zero) step = value;
        if (role == Access::old_frame_store) old_frame = value;
    }
};

template<class Live, class Definition, class Animation, class Fire, class Next, class Answer, class Place>
void deliver(State &parent, Word *cursor, const Input &a, Definition definition, Animation animation,
             Fire fire, Next next, Answer answer, Place place) {
    Live child{parent.memory, parent.observe, parent.services, parent.image};
    native_frame_tick::copy_live_state(child, parent);
    using Frame = native_channel_advance_detail::Adapter<Live, Definition, Animation, Fire, Next, Answer, Place>;
    Frame frame(child, cursor, nullptr, definition, animation, fire, next, answer, place);
    Prepared<Frame> memory{{frame}, a};
    try {
        frame.load();
        frame.run_with(memory);
        native_channel_advance_detail::coverage().fetch_or(frame.hit, std::memory_order_relaxed);
    } catch (...) {
        native_frame_tick::copy_live_state(parent, child);
        throw;
    }
    native_frame_tick::copy_live_state(parent, child);
}
} // namespace halo2::native_frame_channel_seek

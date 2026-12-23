#pragma once

#include "physics/runtime/native_tu15_object_tick_systems.hpp"

namespace halo2::native_frame_animation::logic {
using Word = std::uint32_t;
using native_object_update::none;

// A live manager has a primary animation, a blend and a transition. Either
// half of the animation handle may be NONE independently. Only the high
// half is the animation index. The low half selects an inherited graph.
struct Channel {
    Word graph;
    std::uint16_t child, animation;
    Word key, unused;
    std::uint8_t delay, state;
    std::uint16_t controls;
    Word events, rate, frame;
};
struct Keys { Word mode, item_class, item, activity; };
struct Manager {
    Channel primary, blend, transition;
    Word fades[2], graph;
    std::uint8_t flags, reserved, transition_flags, unused;
    Keys keys;
    Word blend_weight;
};
static_assert(sizeof(Channel) == 0x20 && offsetof(Channel, animation) == 6 &&
    offsetof(Channel, state) == 0x11 && offsetof(Channel, controls) == 0x12 &&
    offsetof(Channel, frame) == 0x1c);
static_assert(offsetof(Manager, blend) == 0x20 && offsetof(Manager, transition) == 0x40 &&
    offsetof(Manager, graph) == 0x68 && offsetof(Manager, flags) == 0x6c &&
    offsetof(Manager, transition_flags) == 0x6e && offsetof(Manager, keys) == 0x70 &&
    offsetof(Manager, blend_weight) == 0x80 && sizeof(Manager) == 0x84);

namespace option {
inline constexpr Word keep_keys = 4, skip_start = 8, reset_before_selection = 0x10;
inline constexpr Word sync_phase = 0x20, reverse_phase = 0x40;
inline constexpr Word skip_blend = 0x100, skip_transition = 0x200, allow_transition = 0x400;
}
inline constexpr Word tags = 0x4f0414, frame_count = 0x14, animation_flags = 0x18;
inline constexpr Word zero = 0x46a0e8, frame_epsilon = 0x46a0ec, one = 0x46a0d0;

// TU1.5 1D5320. The factory's manager_set_state describes the same
// channels. The live route also handles the physical transition and
// blend queries and publishes every result through the original services.
template<class ManagerRequest> void set_state(ManagerRequest &request) {
    request.begin();
    if (request.reset_requested()) request.reset_before_selection();
    if (request.select_animation() && request.select_transition()) {
        request.capture_phase();
        request.select_blend();
        if (request.start_primary()) {
            request.start_transition();
            request.restore_phase();
            request.start_blend();
            request.publish_keys();
            request.finish();
            return;
        }
        request.reload_options();
    }
    if (request.keep_keys_on_failure()) {
        request.accept();
        request.publish_keys();
    }
    request.finish();
}
} // namespace halo2::native_frame_animation::logic

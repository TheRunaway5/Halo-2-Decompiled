#pragma once

#include "physics/runtime/native_tu15_frame_animation_systems.hpp"

namespace halo2::native_frame_animation_queries::logic {
using native_frame_animation::logic::Word;
using native_frame_animation::logic::Manager;
using native_frame_animation::logic::Channel;
using native_frame_animation::logic::Keys;
using native_object_update::none;

struct Selector { Word activity, blend; };
struct Event { std::int16_t type, frame; };
struct Animation {
    std::byte header[0x1c];
    Word weight;
    std::byte playback[0x10];
    std::int16_t alias, next;
    std::byte resources[0x18];
    Word event_count, events;
    std::byte tail[0x18];
};
static_assert(sizeof(Selector) == 8 && sizeof(Event) == 4);
static_assert(sizeof(Animation) == 0x6c && offsetof(Animation, weight) == 0x1c &&
    offsetof(Animation, alias) == 0x30 && offsetof(Animation, next) == 0x32 &&
    offsetof(Animation, event_count) == 0x4c && offsetof(Animation, events) == 0x50);
inline constexpr Word policy = 0x47c1b4, selectors = 0x47c1b8, selector_count = 4;
inline constexpr Word blend_limit = 0x46a188, blend_scale = 0x46a184, blend_threshold = 0x46a234;
inline constexpr Word graph_animations = 0x30, seeds = 0x4f3cd8, unsigned_correction = 0x46a0c8;
inline constexpr Word random_unit = 0x46a160, multiplier = 0x19660d, increment = 0x3c6ef35f;

// Manager variants and physical query selectors share the factory's layout
// and policy. The live graph searches, residence requests and seed streams
// stay with their TU1.5 owners, including when they change the channel.
template<class Query> void manager_variant(Query &q) {
    if (q.has_graph()) q.choose_variant();
    else q.keep_handle();
}

template<class Query> void random_variant(Query &q) {
    if (!q.begin_variant()) {
        q.return_missing();
        return;
    }
    if (q.has_alternates()) {
        q.find_owner();
        q.resolve_alias();
        if (q.needs_draw() && q.draw_variant()) {
            while (q.below_draw() && q.advance_variant()) {}
        }
    }
    q.require_resident();
    q.finish_variant();
}

template<class Query> void blend(Query &q) {
    q.begin_blend();
    q.find_selector();
    if (q.enable_selector()) {
        if (q.select_blend()) q.publish_blend();
        else q.reject_blend();
    }
    q.finish_blend();
}

// A transition has an initial lookup and four optional searches for event
// types 5 through 8. A candidate must be within two frames ahead of the
// current truncated frame. The first selected candidate wins, but later
// searches and their child requests still run.
template<class Query> void transition(Query &q) {
    if (!q.begin_transition()) {
        q.disabled_transition();
        return;
    }
    q.choose_activity();
    q.base_transition();
    if (q.has_channel()) {
        q.begin_passes();
        do {
            if (q.pass_transition()) {
                q.find_event();
                while (q.unselected_event()) {
                    if (q.in_window()) q.select_event();
                    else q.next_event();
                }
                q.restore_pass();
            }
        } while (q.next_pass());
        q.finish_passes();
    }
    q.publish_transition();
}
} // namespace halo2::native_frame_animation_queries::logic

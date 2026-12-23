#pragma once

#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/effects/native_tu15_particle_birth_observer.hpp"

namespace halo2::native_observed_effect {
using Word = std::uint32_t;
namespace tick = native_object_tick_detail;

// The active collector forwards every store in order. Its outer observer
// belongs to the caller and may change during any service call. Never keep
// a cursor from the previous call after such a change.
struct Resume { Word pc; };

template<class State> struct EffectPort : tick::boundary::Port<State> {
    using Base = tick::boundary::Port<State>;
    using Base::Base;
    bool watched{};
    bool in_child{};

    template<class Child> void call(Word pc, Word next, Word target, Child &&child) {
        this->push(pc, next);
        in_child = true;
        this->enter(target, child);
        in_child = false;
        if (!watched) return;
        const auto *live = this->s.live_instruction_cursor();
        if (!native_particle_birth_observer_detail::active(this->s) || !live ||
            !live->position || (live->first_trace && *live->first_trace) ||
            (live->second_trace && *live->second_trace) || this->s.active_mmx)
            throw Resume{next};
        this->cursor = live->position;
    }

    template<class Route> void call_routed(Route &route, Word pc, Word next, Word target) {
        call(pc, next, target, [&](State &s) { route(s, target, pc); });
    }
};

template<class State, class Summary, class Reference, class Make>
bool run(State &s, bool resumable, Word first, Word last, bool reference, bool verifying,
         std::atomic<std::uint64_t> &coverage, Summary &summary,
         Reference original, Make make) {
    if (s.active_mmx) return false;
    Word *cursor{};
    if (!resumable || !native_particle_birth_observer_detail::active(s)) {
        if (!tick::admitted(s, first, last, cursor, reference)) return false;
        tick::execute(s, cursor, verifying, coverage, summary.calls, summary, original, make);
        if constexpr (requires { summary.hit = coverage.load(); }) summary.hit = coverage.load();
        return true;
    }

    // Verification uses the original observer and its own trace. Keep that
    // path available without borrowing an observer for a second execution.
    if (verifying || !tick::admitted(s, first, last, cursor, reference, true))
        return false;
    auto frame = make(s, cursor, nullptr);
    constexpr bool has_children = std::is_base_of_v<EffectPort<State>, decltype(frame)>;
    if constexpr (has_children) frame.watched = true;
    frame.load();
    try {
        frame.run();
    } catch (...) {
        // A throwing child already published its own state. For a leaf
        // or a failing local access, publish exactly the completed prefix.
        if constexpr (has_children) if (frame.in_child) throw;
        s.gp = frame.gp;
        s.flags = frame.flags;
        throw;
    }
    coverage.fetch_or(frame.hit, std::memory_order_relaxed);
    return true;
}

template<class Body> Word enter(Body body) {
    try {
        return body() ? 0u : 0xffffffffu;
    } catch (Resume resume) {
        return resume.pc;
    }
}
} // namespace halo2::native_observed_effect

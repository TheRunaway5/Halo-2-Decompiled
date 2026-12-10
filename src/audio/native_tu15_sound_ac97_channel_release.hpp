#pragma once
// Boundary adapter for sound AC97 channel release/teardown helper, 38F1A6
// (native_tu15_sound_ac97_channel_release_systems.hpp).
// ABI: ECX = Ac97Channel* -> void (RET 0).
// HALO2_REFERENCE_SOUND_AC97_CHANNEL_RELEASE=1 restores the translated body.
// HALO2_VERIFY_SOUND_AC97_CHANNEL_RELEASE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_ac97_channel_release_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_channel_release_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_channel_release;
using Access = logic::sound_ac97_channel_release::Access;
using Outcome = logic::sound_ac97_channel_release::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_CHANNEL_RELEASE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_CHANNEL_RELEASE"); return v; }
enum Branch : unsigned { freed_none, freed_a_only, freed_b_only, freed_both, branch_count };
static_assert(unsigned(Outcome::freed_both) == Branch::freed_both);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 channel release"}; return v; }

template<class State, class Route, class ChannelReset> struct Adapter : Port<State> {
    Route route;
    ChannelReset channel_reset;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, ChannelReset cr)
        : Port<State>(s, c, t, {}), route(r), channel_reset(cr) {}

    std::uint32_t ebp_off(std::int32_t off) const { return this->gp[ebp] + static_cast<std::uint32_t>(off); }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::irql_guard_clear_read: return 0x38f1abu;
        case Access::irql_guard_clear_write: return 0x38f1abu;
        case Access::buf_a_read: return 0x38f1c3u;
        case Access::buf_a_zero_read: return 0x38f1d0u;
        case Access::buf_a_zero_write: return 0x38f1d0u;
        case Access::buf_b_read: return 0x38f1d4u;
        case Access::buf_b_zero_read: return 0x38f1e1u;
        case Access::buf_b_zero_write: return 0x38f1e1u;
        case Access::count_zero_read: return 0x38f1e5u;
        case Access::count_zero_write: return 0x38f1e5u;
        }
        return 0x38f1a6u;
    }

    void prologue_frame() {
        this->push(0x38f1a6u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x38f1a9u, this->gp[ecx]);
        this->push(0x38f1aau, this->gp[ecx]);
    }

    std::uint32_t and_zero(std::uint32_t val) {
        return this->flags.logic(val & 0u, 4);
    }

    void save_raise_and_reset(std::uint32_t channel, std::uint32_t raise_t, std::uint32_t reset_t) {
        this->push(0x38f1afu, this->gp[esi]);
        this->gp[esi] = channel;
        this->gp[ecx] = ebp_off(-8);
        this->call_routed(route, 0x38f1b5u, 0x38f1bau, raise_t);
        this->push(0x38f1bau, 1u);
        this->gp[ecx] = channel;
        this->call(0x38f1beu, 0x38f1c3u, reset_t, channel_reset);
    }

    bool test_nonnull(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    void call_free_a(std::uint32_t ptr, std::uint32_t target) {
        this->push(0x38f1cau, ptr);
        this->call_routed(route, 0x38f1cbu, 0x38f1d0u, target);
    }

    void call_free_b(std::uint32_t ptr, std::uint32_t target) {
        this->push(0x38f1dbu, ptr);
        this->call_routed(route, 0x38f1dcu, 0x38f1e1u, target);
    }

    void lower_and_finish(std::uint32_t lower_target) {
        this->gp[ecx] = ebp_off(-8);
        this->call_routed(route, 0x38f1ecu, 0x38f1f1u, lower_target);
        this->gp[esi] = this->pop(0x38f1f1u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x38f1f2u);
        this->ret(0x38f1f3u, 0u);
        this->publish(0x38f1f3u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::buf_a_read || a == Access::buf_b_read) {
            this->gp[eax] = value;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_ac97_channel_release::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class ChannelReset>
bool bridge(State &s, Reference reference, Route route, ChannelReset channel_reset) {
    return run_owner(s, 0x38f1a6u, 0x38f1f3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, ChannelReset>(v, c, t, route, channel_reset);
        });
}
} // namespace halo2::native_sound_ac97_channel_release_detail

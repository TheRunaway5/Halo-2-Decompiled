#pragma once
// Boundary adapter for session lifecycle state setter, 6C830
// (native_tu15_session_lifecycle_state_set_systems.hpp).
// ABI: void (EAX = session, [ESP+4] = new_state) -> RET 4.
// HALO2_REFERENCE_SESSION_LIFECYCLE_STATE_SET=1 restores the translated body.
// HALO2_VERIFY_SESSION_LIFECYCLE_STATE_SET=1 records the native run and replays
// the unmodified translated body against it.
#include "platform/native_tu15_session_lifecycle_state_set_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_session_lifecycle_state_set_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_session_lifecycle_state_set;
using Access = logic::session_lifecycle_state_set::Access;
using Outcome = logic::session_lifecycle_state_set::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SESSION_LIFECYCLE_STATE_SET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SESSION_LIFECYCLE_STATE_SET"); return v; }
enum Branch : unsigned {
    other_state,
    from_paused_custom_clock,
    from_paused_system_clock,
    from_active_to_paused,
    from_active_elapsed_and_count,
    from_active_release_transport,
    branch_count,
};
static_assert(unsigned(Outcome::from_active_release_transport) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Session lifecycle state set"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x6c831u, // arg_new_state_read
    0x6c83du, // channels_active_read
    0x6c842u, // secondary_active_clear
    0x6c848u, // session_mode_drain_read
    0x6c84cu, // channels_active_clear
    0x6c858u, // current_state_read
    0x6c867u, // clock_flag_state4_read
    0x6c870u, // custom_clock_state4_read
    0x6c875u, // state_write_state4_custom
    0x6c878u, // timestamp_write_state4_custom
    0x6c885u, // state_write_state4_system
    0x6c888u, // timestamp_write_state4_system
    0x6c890u, // session_mode_elapsed_read
    0x6c89du, // clock_flag_state3_read
    0x6c8a5u, // active_start_ms_read
    0x6c8aau, // custom_clock_state3_read
    0x6c8b6u, // accumulated_ms_read
    0x6c8bdu, // accumulated_ms_write
    0x6c8c6u, // session_mode_teardown_read
    0x6c8e1u, // transport_peer_index_read
    0x6c8f4u, // transition_count_read
    0x6c8f4u, // transition_count_write
    0x6c8f7u, // state_write_common
};

template<class State, class Route, class DrainChannels, class ReleaseTransport> struct Adapter : Port<State> {
    Route &route;
    DrainChannels &drain_channels;
    ReleaseTransport &release_transport;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, DrainChannels &dc, ReleaseTransport &rt)
        : Port<State>(s, c, t, {}), route(r), drain_channels(dc), release_transport(rt) {}

    enum class StateKind : unsigned { active, paused, other };

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void save_ebp() { this->push(0x6c830u, this->gp[ebp]); }
    std::uint32_t current_esp() const { return this->gp[esp]; }
    std::uint32_t session_ptr() const { return this->gp[edi]; }
    std::uint32_t new_state_reg() const { return this->gp[ebp]; }
    std::uint32_t eax_reg() const { return this->gp[eax]; }

    bool compare_new_state_and_save_session(std::uint32_t new_state, std::uint32_t paused_val) {
        this->flags.minus(new_state, paused_val, 4);
        this->push(0x6c838u, this->gp[edi]);
        this->gp[edi] = this->gp[eax];
        return this->flags.zf;
    }

    bool test_channels_active(std::uint32_t val) {
        const std::uint8_t b = static_cast<std::uint8_t>(val & 0xffu);
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }

    bool compare_mode_equal(std::uint32_t mode, std::uint32_t expected) {
        this->flags.minus(mode, expected, 4);
        return this->flags.zf;
    }

    void call_drain_channels() {
        this->push(0x6c852u, this->gp[edi]);
        this->call(0x6c853u, 0x6c858u, 0x6c1c0u, drain_channels);
    }

    StateKind classify_current_state(std::uint32_t cur_state, std::uint32_t active_val) {
        this->gp[eax] = this->flags.minus(cur_state, active_val, 4);
        if (this->flags.zf) return StateKind::active;
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        if (this->flags.zf) return StateKind::paused;
        return StateKind::other;
    }

    bool test_clock_flag(std::uint32_t val) {
        const std::uint8_t b = static_cast<std::uint8_t>(val & 0xffu);
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }

    bool test_clock_flag_and_save_esi(std::uint32_t val) {
        const std::uint8_t b = static_cast<std::uint8_t>(val & 0xffu);
        this->flags.logic(b & b, 1);
        this->push(0x6c8a4u, this->gp[esi]);
        return !this->flags.zf;
    }

    void call_system_clock_state4(std::uint32_t target) {
        this->call_routed(route, 0x6c880u, 0x6c885u, target);
    }

    void call_system_clock_state3(std::uint32_t target) {
        this->call_routed(route, 0x6c8b1u, 0x6c8b6u, target);
    }

    std::uint32_t accumulate_elapsed(std::uint32_t accum) {
        this->gp[eax] = this->flags.minus(this->gp[eax], this->gp[esi], 4);
        this->gp[ecx] = this->flags.plus(accum, this->gp[eax], 4);
        return this->gp[ecx];
    }

    void restore_esi() {
        this->gp[esi] = this->pop(0x6c8c0u);
    }

    bool compare_new_state_paused(std::uint32_t paused_val) {
        this->flags.minus(this->gp[ebp], paused_val, 4);
        return this->flags.zf;
    }

    bool test_mode_nonzero(std::uint32_t mode) {
        this->flags.logic(mode & mode, 4);
        return !this->flags.zf;
    }

    bool check_peer_index_valid(std::uint32_t peer_idx, std::uint32_t invalid_val) {
        this->flags.minus(peer_idx, invalid_val, 4);
        const std::uint8_t valid = this->flags.zf ? 0u : 1u;
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | valid;
        this->flags.logic(valid & valid, 1);
        return !this->flags.zf;
    }

    void call_release_transport() {
        this->call(0x6c8efu, 0x6c8f4u, 0x6c190u, release_transport);
    }

    std::uint32_t increment_transition_count(std::uint32_t count) {
        return this->flags.increment(count, 4, false);
    }

    void finish_state4_custom() {
        this->gp[edi] = this->pop(0x6c87bu);
        this->gp[ebp] = this->pop(0x6c87cu);
        this->ret(0x6c87du, 4u);
        this->publish(0x6c87du);
    }

    void finish_state4_system() {
        this->gp[edi] = this->pop(0x6c88bu);
        this->gp[ebp] = this->pop(0x6c88cu);
        this->ret(0x6c88du, 4u);
        this->publish(0x6c88du);
    }

    void finish_common() {
        this->gp[edi] = this->pop(0x6c8fau);
        this->gp[ebp] = this->pop(0x6c8fbu);
        this->ret(0x6c8fcu, 4u);
        this->publish(0x6c8fcu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_new_state_read) this->gp[ebp] = value;
        else if (a == channels_active_read || a == clock_flag_state4_read || a == clock_flag_state3_read) {
            this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (value & 0xffu);
        } else if (a == current_state_read || a == custom_clock_state4_read ||
                   a == session_mode_elapsed_read || a == custom_clock_state3_read ||
                   a == session_mode_teardown_read) {
            this->gp[eax] = value;
        } else if (a == active_start_ms_read) {
            this->gp[esi] = value;
        } else if (a == accumulated_ms_read) {
            this->gp[ecx] = value;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::session_lifecycle_state_set::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class DrainChannels, class ReleaseTransport>
bool bridge(State &s, Reference reference, Route route, DrainChannels drain_channels, ReleaseTransport release_transport) {
    return run_owner(s, 0x6c830u, 0x6c8fcu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, DrainChannels, ReleaseTransport>(v, c, t, route, drain_channels, release_transport);
        });
}
} // namespace halo2::native_session_lifecycle_state_set_detail

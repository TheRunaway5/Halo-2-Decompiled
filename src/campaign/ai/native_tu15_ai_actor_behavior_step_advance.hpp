#pragma once
// Boundary adapter for AI actor behavior step advance, 1FB3C0
// (native_tu15_ai_actor_behavior_step_advance_systems.hpp).
// ABI: AL = advanced_bool (EAX = actor_handle) -> RET 0.
// HALO2_REFERENCE_AI_ACTOR_BEHAVIOR_STEP_ADVANCE=1 restores the translated body.
// HALO2_VERIFY_AI_ACTOR_BEHAVIOR_STEP_ADVANCE=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_actor_behavior_step_advance_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_actor_behavior_step_advance_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_actor_behavior_step_advance;
using Access = logic::ai_actor_behavior_step_advance::Access;
using Outcome = logic::ai_actor_behavior_step_advance::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_ACTOR_BEHAVIOR_STEP_ADVANCE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_ACTOR_BEHAVIOR_STEP_ADVANCE"); return v; }
enum Branch : unsigned {
    inactive_state,
    gate_clear,
    advanced_step,
    completed_with_callback,
    completed_to_state_four,
    branch_count,
};
static_assert(unsigned(Outcome::completed_to_state_four) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI actor behavior step advance"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1fb3c0u, // actors_table_read
    0x1fb3c6u, // actors_data_read
    0x1fb3ddu, // behavior_state_read
    0x1fb3e7u, // step_gate_read
    0x1fb3efu, // current_step_read
    0x1fb3f5u, // step_count_read
    0x1fb408u, // current_step_write
    0x1fb418u, // completion_flag_read
    0x1fb427u, // pending_flag_callback_clear
    0x1fb432u, // behavior_state_finish_write
    0x1fb43bu, // pending_flag_finish_clear
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t actor_ptr() const { return this->gp[esi]; }
    std::uint8_t zero_bl() const { return static_cast<std::uint8_t>(this->gp[ebx] & 0xffu); }

    std::uint32_t resolve_actor_and_clear_bl(std::uint32_t data_base, std::uint32_t mask, std::uint32_t stride) {
        this->push(0x1fb3c9u, this->gp[ebx]);
        this->push(0x1fb3cau, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        this->gp[esi] = this->flags.product(this->gp[esi], stride);
        this->gp[esi] = this->flags.plus(this->gp[esi], data_base, 4);
        const std::uint8_t bl = static_cast<std::uint8_t>(this->gp[ebx] & 0xffu);
        const std::uint8_t zero = static_cast<std::uint8_t>(this->flags.logic(bl ^ bl, 1));
        this->gp[ebx] = (this->gp[ebx] & 0xffffff00u) | zero;
        return this->gp[esi];
    }

    bool compare_state_active(std::uint32_t state, std::uint32_t active) {
        this->flags.minus(state & 0xffffu, active, 2);
        return this->flags.zf;
    }

    bool compare_byte_zero(std::uint32_t val) {
        this->flags.minus(val & 0xffu, this->gp[ebx] & 0xffu, 1);
        return this->flags.zf;
    }

    bool has_next_step() {
        this->push(0x1fb3fcu, this->gp[edi]);
        const std::uint8_t cl = static_cast<std::uint8_t>(this->gp[ecx] & 0xffu);
        this->gp[edi] = static_cast<std::uint32_t>(static_cast<std::int32_t>(std::bit_cast<std::int8_t>(cl)));
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, true);
        this->flags.minus(this->gp[edi], this->gp[edx], 4);
        this->gp[edi] = this->pop(0x1fb403u);
        return this->flags.sf != this->flags.of;
    }

    std::uint8_t increment_step() {
        const std::uint8_t cl = static_cast<std::uint8_t>(this->gp[ecx] & 0xffu);
        const std::uint8_t next = static_cast<std::uint8_t>(this->flags.increment(cl, 1, false));
        this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | next;
        return next;
    }

    void call_step_start_and_finish_one(std::uint32_t target) {
        this->call_routed(route, 0x1fb40eu, 0x1fb413u, target);
        this->gp[esi] = this->pop(0x1fb413u);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | 1u;
        this->gp[ebx] = this->pop(0x1fb416u);
        this->ret(0x1fb417u, 0u);
        this->publish(0x1fb417u);
    }

    void call_sequence_complete(std::uint32_t target) {
        this->push(0x1fb420u, 1u);
        this->call_routed(route, 0x1fb422u, 0x1fb427u, target);
    }

    void finish_zero_callback() {
        this->gp[esi] = this->pop(0x1fb42du);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x1fb430u);
        this->ret(0x1fb431u, 0u);
        this->publish(0x1fb431u);
    }

    void finish_zero_common() {
        this->gp[esi] = this->pop(0x1fb441u);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x1fb444u);
        this->ret(0x1fb445u, 0u);
        this->publish(0x1fb445u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == actors_table_read) this->gp[ecx] = value;
        else if (a == actors_data_read) this->gp[edx] = value;
        else if (a == current_step_read) this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (value & 0xffu);
        else if (a == step_count_read) {
            this->gp[edx] = static_cast<std::uint32_t>(
                static_cast<std::int32_t>(std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(value))));
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_actor_behavior_step_advance::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1fb3c0u, 0x1fb445u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ai_actor_behavior_step_advance_detail

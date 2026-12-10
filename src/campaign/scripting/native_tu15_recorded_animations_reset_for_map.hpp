#pragma once
// Boundary adapter for recorded animations map-reset helper, 2035F0
// (native_tu15_recorded_animations_reset_for_map_systems.hpp).
// ABI: void -> void (RET 0).
// HALO2_REFERENCE_RECORDED_ANIMATIONS_RESET_FOR_MAP=1 restores the translated body.
// HALO2_VERIFY_RECORDED_ANIMATIONS_RESET_FOR_MAP=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "campaign/scripting/native_tu15_recorded_animations_reset_for_map_systems.hpp"

namespace halo2::native_recorded_animations_reset_for_map_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_recorded_animations_reset_for_map;
using Access = logic::recorded_animations_reset_for_map::Access;
using Outcome = logic::recorded_animations_reset_for_map::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RECORDED_ANIMATIONS_RESET_FOR_MAP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RECORDED_ANIMATIONS_RESET_FOR_MAP"); return v; }
enum Branch : unsigned { reset_complete, branch_count };
static_assert(unsigned(Outcome::reset_complete) == Branch::reset_complete);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Recorded animations reset for map"}; return v; }

template<class State, class ClearArray> struct Adapter : Port<State> {
    ClearArray clear_array;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ClearArray cl)
        : Port<State>(s, c, t, {}), clear_array(cl) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        return a == Access::header_ptr_read ? 0x2035f1u : 0x2035f7u;
    }

    void push_esi() { this->push(0x2035f0u, this->gp[esi]); }

    void call_clear() {
        this->call(0x2035fbu, 0x203600u, logic::data_array_clear_target, clear_array);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::header_ptr_read) {
            this->gp[esi] = value;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[esi] = this->pop(0x203600u);
        this->ret(0x203601u, 0u);
        this->publish(0x203601u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::recorded_animations_reset_for_map::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class ClearArray>
bool bridge(State &s, Reference reference, ClearArray clear_array) {
    return run_owner(s, 0x2035f0u, 0x203601u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, ClearArray>(v, c, t, clear_array);
        });
}
} // namespace halo2::native_recorded_animations_reset_for_map_detail

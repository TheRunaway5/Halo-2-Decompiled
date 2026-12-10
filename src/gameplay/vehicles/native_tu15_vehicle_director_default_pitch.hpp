#pragma once
// Boundary adapter for vehicle director default pitch initializer, 382380
// (native_tu15_vehicle_director_default_pitch_systems.hpp).
// ABI: void -> void (RET 0). Sets XMM0 = float([0x46A5F8]), [0x56D328] = XMM0.
// HALO2_REFERENCE_VEHICLE_DIRECTOR_DEFAULT_PITCH=1 restores the translated body.
// HALO2_VERIFY_VEHICLE_DIRECTOR_DEFAULT_PITCH=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/vehicles/native_tu15_vehicle_director_default_pitch_systems.hpp"

namespace halo2::native_vehicle_director_default_pitch_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_vehicle_director_default_pitch;
using Access = logic::vehicle_director_default_pitch::Access;
using Outcome = logic::vehicle_director_default_pitch::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VEHICLE_DIRECTOR_DEFAULT_PITCH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VEHICLE_DIRECTOR_DEFAULT_PITCH"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vehicle director default pitch"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        return a == Access::default_pitch_read ? 0x382380u : 0x382388u;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::default_pitch_read) {
            this->s.xmm[0] = _mm_set_ss(physics_step_detail::f(value));
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->ret(0x382390u, 0u);
        this->publish(0x382390u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::vehicle_director_default_pitch::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x382380u, 0x382390u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_vehicle_director_default_pitch_detail

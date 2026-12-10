#pragma once
// Boundary adapter for vehicle director default yaw initializer, 382360
// (native_tu15_vehicle_director_default_yaw_systems.hpp).
// ABI: void -> void (RET 0). Sets XMM0 = float([0x46A164]), [0x56D324] = XMM0.
// HALO2_REFERENCE_VEHICLE_DIRECTOR_DEFAULT_YAW=1 restores the translated body.
// HALO2_VERIFY_VEHICLE_DIRECTOR_DEFAULT_YAW=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/vehicles/native_tu15_vehicle_director_default_yaw_systems.hpp"

namespace halo2::native_vehicle_director_default_yaw_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_vehicle_director_default_yaw;
using Access = logic::vehicle_director_default_yaw::Access;
using Outcome = logic::vehicle_director_default_yaw::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VEHICLE_DIRECTOR_DEFAULT_YAW"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VEHICLE_DIRECTOR_DEFAULT_YAW"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vehicle director default yaw"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        return a == Access::default_yaw_read ? 0x382360u : 0x382368u;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::default_yaw_read) {
            this->s.xmm[0] = _mm_set_ss(physics_step_detail::f(value));
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->ret(0x382370u, 0u);
        this->publish(0x382370u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::vehicle_director_default_yaw::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x382360u, 0x382370u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_vehicle_director_default_yaw_detail

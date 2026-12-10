#pragma once
// Boundary adapter for vehicle seat alert sweep, 19B180
// (native_tu15_vehicle_seat_alert_sweep_systems.hpp).
// ABI: void -> void (RET 0).
// HALO2_REFERENCE_VEHICLE_SEAT_ALERT_SWEEP=1 restores the translated body.
// HALO2_VERIFY_VEHICLE_SEAT_ALERT_SWEEP=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_vehicle_seat_alert_sweep_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_vehicle_seat_alert_sweep_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_vehicle_seat_alert_sweep;
using Access = logic::vehicle_seat_alert_sweep::Access;
using Outcome = logic::vehicle_seat_alert_sweep::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VEHICLE_SEAT_ALERT_SWEEP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VEHICLE_SEAT_ALERT_SWEEP"); return v; }
enum Branch : unsigned {
    disabled_early,
    suppressed_early,
    query_false,
    already_latched,
    latched_alert,
    branch_count,
};
static_assert(unsigned(Outcome::latched_alert) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vehicle seat alert sweep"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x19b180u, // enabled_flag_read
    0x19b189u, // suppressed_flag_read
    0x19b1abu, // slot_flag_read
    0x19b1b0u, // slot_flag_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_flag_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t slot_ptr() const { return this->gp[esi]; }
    void note(Outcome o) { this->reached(unsigned(o)); }

    bool is_nonzero_byte(std::uint8_t b) {
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }

    void begin_loop(std::uint32_t slots_begin) {
        this->push(0x19b192u, this->gp[esi]);
        this->push(0x19b193u, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->gp[esi] = slots_begin;
    }

    std::uint8_t call_seat_query(std::uint32_t target) {
        this->gp[ecx] = this->gp[edi];
        this->call_routed(route, 0x19b1a2u, 0x19b1a7u, target);
        return std::uint8_t(this->gp[eax] & 0xffu);
    }

    bool is_zero_byte_cmp(std::uint8_t b) {
        this->flags.minus(b, 0u, 1);
        return this->flags.zf;
    }

    bool advance_and_continue(std::uint32_t stride, std::uint32_t slots_end) {
        this->gp[esi] = this->flags.plus(this->gp[esi], stride, 4);
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        this->flags.minus(this->gp[esi], slots_end, 4);
        return this->flags.sf != this->flags.of;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == enabled_flag_read || a == suppressed_flag_read)
            this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (value & 0xffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(bool pop_loop_regs) {
        if (pop_loop_regs) {
            this->gp[edi] = this->pop(0x19b1bfu);
            this->gp[esi] = this->pop(0x19b1c0u);
        }
        this->ret(0x19b1c1u, 0u);
        this->publish(0x19b1c1u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::vehicle_seat_alert_sweep::run(memory, *this);
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x19b180u, 0x19b1c1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_vehicle_seat_alert_sweep_detail

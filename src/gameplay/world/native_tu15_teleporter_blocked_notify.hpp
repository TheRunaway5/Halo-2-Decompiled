#pragma once
// Boundary adapter for teleporter blocked object notify, B2CD0
// (native_tu15_teleporter_blocked_notify_systems.hpp).
// ABI: ECX = unit_handle -> RET 0.
// HALO2_REFERENCE_TELEPORTER_BLOCKED_NOTIFY=1 restores the translated body.
// HALO2_VERIFY_TELEPORTER_BLOCKED_NOTIFY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/world/native_tu15_teleporter_blocked_notify_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_teleporter_blocked_notify_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_teleporter_blocked_notify;
using Access = logic::teleporter_blocked_notify::Access;
using Outcome = logic::teleporter_blocked_notify::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TELEPORTER_BLOCKED_NOTIFY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TELEPORTER_BLOCKED_NOTIFY"); return v; }
enum Branch : unsigned {
    invalid_unit_handle,
    no_player_handle,
    dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Teleporter blocked notify"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xb2cd8u, // object_table_read
    0xb2cdeu, // object_data_read
    0xb2cebu, // object_ptr_read
    0xb2cefu, // player_handle_read
    0xb2cfau, // channel_global_read
    0xb2d00u, // local_handle_write
    0xb2d05u, // local_zero0_write
    0xb2d0au, // local_zero1_write
    0xb2d1eu, // local_invalid_write
    0xb2d26u, // local_subtype_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_subtype_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }

    void alloc_frame(std::uint32_t bytes) { this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4); }
    bool is_handle_invalid(std::uint32_t invalid) {
        this->flags.minus(this->gp[ecx], invalid, 4);
        return this->flags.zf;
    }
    std::uint32_t compute_object_entry_offset(std::uint32_t mask) {
        std::uint32_t idx = this->flags.logic(this->gp[ecx] & mask, 4);
        this->gp[eax] = idx + idx * 2u;
        return this->gp[eax] * 4u;
    }
    bool is_value_invalid(std::uint32_t val, std::uint32_t invalid) {
        this->flags.minus(val, invalid, 4);
        return this->flags.zf;
    }
    void zero_ecx() { this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4); }
    void push_channel(std::uint32_t ch) { this->push(0xb2d09u, ch); }
    void push_notify_args(std::uint32_t sz, std::uint32_t flag_arg, std::uint32_t kind_arg) {
        this->gp[ecx] = this->gp[esp] + 8u;
        this->push(0xb2d12u, this->gp[ecx]);
        this->push(0xb2d13u, sz);
        this->gp[edx] = this->gp[esp] + 0xcu;
        this->push(0xb2d19u, this->gp[edx]);
        this->push(0xb2d1au, flag_arg);
        this->push(0xb2d1cu, kind_arg);
    }
    void call_notify(std::uint32_t target) { this->call_routed(route, 0xb2d2du, 0xb2d32u, target); }
    void finish(std::uint32_t bytes) {
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0xb2d35u, 0u);
        this->publish(0xb2d35u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == object_table_read || a == object_data_read || a == channel_global_read)
            this->gp[edx] = value;
        else if (a == object_ptr_read || a == player_handle_read)
            this->gp[eax] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::teleporter_blocked_notify::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xb2cd0u, 0xb2d35u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_teleporter_blocked_notify_detail

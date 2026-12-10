#pragma once
// Boundary adapter for unit seat exit network event emitter, B2DC0
// (native_tu15_unit_seat_exit_net_event_systems.hpp).
// ABI: EDX = unit_handle -> void (RET 0).
// HALO2_REFERENCE_UNIT_SEAT_EXIT_NET_EVENT=1 restores the translated body.
// HALO2_VERIFY_UNIT_SEAT_EXIT_NET_EVENT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_unit_seat_exit_net_event_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_unit_seat_exit_net_event_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_seat_exit_net_event;
using Access = logic::unit_seat_exit_net_event::Access;
using Outcome = logic::unit_seat_exit_net_event::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_SEAT_EXIT_NET_EVENT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_SEAT_EXIT_NET_EVENT"); return v; }
enum Branch : unsigned {
    mode_lt_4,
    mode_gt_5,
    mode_four_skipped,
    no_parent_vehicle,
    invalid_seat_index,
    sent_event,
    branch_count,
};
static_assert(unsigned(Outcome::sent_event) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit seat exit net event"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xb2dc0u, // game_options_ptr_read
    0xb2dc5u, // sim_mode_read
    0xb2deau, // obj_table_ptr_read
    0xb2defu, // obj_table_data_read
    0xb2df2u, // obj_header_ptr_read
    0xb2df6u, // unit_parent_read
    0xb2dfeu, // unit_seat_read
    0xb2e0bu, // payload_unit_write
    0xb2e0fu, // event_context_read
    0xb2e16u, // payload_parent_write
    0xb2e24u, // payload_seat_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::payload_seat_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t unit_handle() const { return this->gp[edx]; }

    std::uint32_t sext_mode_and_alloc(std::uint8_t mode_raw) {
        const std::uint32_t mode = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(mode_raw)));
        this->gp[eax] = mode;
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        return mode;
    }

    bool is_mode_lt_4(std::uint32_t mode) {
        this->flags.minus(mode, 4u, 4);
        return this->flags.sf != this->flags.of;
    }

    bool is_mode_gt_5(std::uint32_t mode) {
        this->flags.minus(mode, 5u, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    bool reduce_mode_is_four(std::uint32_t mode) {
        std::uint32_t v = this->flags.minus(mode, 2u, 4);
        this->gp[eax] = v;
        if (this->flags.zf) return true;
        v = this->flags.minus(v, 2u, 4);
        this->gp[eax] = v;
        return this->flags.zf;
    }

    std::uint32_t compute_unit_index_x3(std::uint32_t handle) {
        std::uint32_t idx = this->flags.logic(handle & logic::handle_index_mask, 4);
        this->gp[eax] = idx;
        const std::uint32_t idx_x3 = idx + idx * 2u;
        this->gp[ecx] = idx_x3;
        return idx_x3;
    }

    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, logic::invalid_handle, 4);
        return this->flags.zf;
    }

    bool is_invalid_seat(std::uint16_t seat) {
        this->flags.minus(seat, logic::invalid_seat, 2);
        return this->flags.zf;
    }

    void push_event_context(std::uint32_t ctx) {
        this->push(0xb2e15u, ctx);
    }

    std::uint32_t prepare_seat_and_push_mid(std::uint16_t seat_raw) {
        const std::uint32_t sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(seat_raw)));
        this->gp[ecx] = sext;
        this->gp[eax] = this->gp[esp] + 4u;
        this->push(0xb2e21u, this->gp[eax]);
        this->push(0xb2e22u, 4u);
        return sext;
    }

    void push_tail_and_emit(std::uint32_t target) {
        this->gp[ecx] = this->gp[esp] + 0x10u;
        this->push(0xb2e2cu, this->gp[ecx]);
        this->push(0xb2e2du, 2u);
        this->push(0xb2e2fu, 8u);
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_handle, 4);
        this->call_routed(route, 0xb2e34u, 0xb2e39u, target);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == game_options_ptr_read || a == obj_table_ptr_read || a == obj_table_data_read || a == unit_parent_read)
            this->gp[eax] = value;
        else if (a == sim_mode_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
        else if (a == obj_header_ptr_read)
            this->gp[ecx] = value;
        else if (a == unit_seat_read)
            this->gp[ecx] = (this->gp[ecx] & 0xffff0000u) | (value & 0xffffu);
        else if (a == event_context_read)
            this->gp[edx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0xb2e3cu, 0u);
        this->publish(0xb2e3cu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_seat_exit_net_event::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xb2dc0u, 0xb2e3cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_unit_seat_exit_net_event_detail

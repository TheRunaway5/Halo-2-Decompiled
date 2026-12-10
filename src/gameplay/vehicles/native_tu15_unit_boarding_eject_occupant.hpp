#pragma once
// Boundary adapter for unit boarding occupant eject, D3470
// (native_tu15_unit_boarding_eject_occupant_systems.hpp).
// ABI: stack [esp+4]=unit_handle, [esp+8]=flag_a, [esp+0xC]=flag_b -> AL=0 (RET 12).
// HALO2_REFERENCE_UNIT_BOARDING_EJECT_OCCUPANT=1 restores the translated body.
// HALO2_VERIFY_UNIT_BOARDING_EJECT_OCCUPANT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_unit_boarding_eject_occupant_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_unit_boarding_eject_occupant_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_boarding_eject_occupant;
using Access = logic::unit_boarding_eject_occupant::Access;
using Outcome = logic::unit_boarding_eject_occupant::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_BOARDING_EJECT_OCCUPANT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_BOARDING_EJECT_OCCUPANT"); return v; }
enum Branch : unsigned {
    no_parent_vehicle,
    parent_not_unit,
    invalid_seat,
    no_boarding_seat,
    boarding_seat_empty,
    occupant_is_self,
    action_rejected,
    ejected_occupant,
    branch_count,
};
static_assert(unsigned(Outcome::ejected_occupant) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit boarding eject occupant"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xd3470u, // obj_table_ptr_read
    0xd3475u, // obj_table_data_read
    0xd347cu, // arg_unit_handle_read
    0xd348au, // unit_header_ptr_read
    0xd348fu, // unit_parent_read
    0xd34a6u, // vehicle_header_ptr_read
    0xd34aau, // vehicle_type_read
    0xd34bbu, // unit_seat_read
    0xd34c8u, // vehicle_tag_datum_read
    0xd34cau, // tag_table_ptr_read
    0xd34d8u, // vehicle_tag_data_read
    0xd34dfu, // vehicle_seats_ptr_read
    0xd34edu, // boarding_seat_index_read
    0xd3508u, // arg_flag_a_read
    0xd350cu, // arg_flag_b_read
    0xd3514u, // action_type_write
    0xd351cu, // action_flag_a_write
    0xd3520u, // action_flag_b_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::action_flag_b_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void alloc_and_push_ebp() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0xd347bu, this->gp[ebp]);
    }

    std::uint32_t compute_unit_index_x3(std::uint32_t handle) {
        std::uint32_t idx = this->flags.logic(handle & logic::handle_index_mask, 4);
        this->gp[eax] = idx;
        this->gp[edx] = idx + idx * 2u;
        return this->gp[edx];
    }

    void push_esi() { this->push(0xd348eu, this->gp[esi]); }

    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, logic::invalid_handle, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_parent_index_x3(std::uint32_t handle) {
        std::uint32_t idx = this->flags.logic(handle & logic::handle_index_mask, 4);
        idx = idx + idx * 2u;
        this->gp[eax] = idx;
        return idx;
    }

    void push_edi() { this->push(0xd34a5u, this->gp[edi]); }

    bool is_unit_type(std::uint8_t obj_type) {
        const std::uint32_t bit = this->flags.shift(1u, obj_type, 4);
        this->gp[eax] = bit;
        this->flags.logic((bit & 0xffu) & logic::unit_type_bitmask, 1);
        return !this->flags.zf;
    }

    bool is_invalid_seat(std::uint16_t seat) {
        this->flags.minus(seat, logic::invalid_seat, 2);
        return this->flags.zf;
    }

    std::uint32_t compute_tag_offset(std::uint32_t tag_datum) {
        std::uint32_t off = this->flags.logic(tag_datum & logic::handle_index_mask, 4);
        off = this->flags.shift(off, 4u, 4);
        this->gp[ecx] = off;
        return off;
    }

    std::uint32_t sext_seat_index(std::uint16_t seat_raw) {
        const std::uint32_t sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(seat_raw)));
        this->gp[eax] = sext;
        return sext;
    }

    std::uint32_t compute_seat_def_ptr(std::uint32_t seat_sext, std::uint32_t seats_ptr) {
        std::uint32_t off = this->flags.product(seat_sext, logic::seat_def_stride);
        off = this->flags.plus(off, seats_ptr, 4);
        this->gp[eax] = off;
        return off;
    }

    std::uint32_t call_get_seat_occupant(std::uint32_t parent_handle, std::uint32_t target) {
        this->push(0xd34f7u, this->gp[eax]);
        this->gp[eax] = parent_handle;
        this->call_routed(route, 0xd34fau, 0xd34ffu, target);
        return this->gp[eax];
    }

    bool equals_self(std::uint32_t occupant, std::uint32_t self_handle) {
        this->flags.minus(occupant, self_handle, 4);
        return this->flags.zf;
    }

    void set_action_ptr_edi() {
        this->gp[edi] = this->gp[esp] + 0xcu;
    }

    std::uint8_t call_submit_action(std::uint32_t target) {
        this->call_routed(route, 0xd3524u, 0xd3529u, target);
        return std::uint8_t(this->gp[eax] & 0xffu);
    }

    bool is_nonzero_byte(std::uint8_t b) {
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }

    void call_notify_vehicle(std::uint32_t target) {
        this->push(0xd352du, this->gp[esi]);
        this->call_routed(route, 0xd352eu, 0xd3533u, target);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == obj_table_ptr_read || a == tag_table_ptr_read) this->gp[eax] = value;
        else if (a == obj_table_data_read || a == vehicle_tag_datum_read || a == vehicle_tag_data_read)
            this->gp[ecx] = value;
        else if (a == arg_unit_handle_read) this->gp[ebp] = value;
        else if (a == unit_header_ptr_read || a == vehicle_seats_ptr_read) this->gp[edx] = value;
        else if (a == unit_parent_read) this->gp[esi] = value;
        else if (a == vehicle_header_ptr_read) this->gp[edi] = value;
        else if (a == vehicle_type_read || a == arg_flag_b_read)
            this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (value & 0xffu);
        else if (a == unit_seat_read)
            this->gp[edx] = (this->gp[edx] & 0xffff0000u) | (value & 0xffffu);
        else if (a == boarding_seat_index_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == arg_flag_a_read)
            this->gp[edx] = (this->gp[edx] & 0xffffff00u) | (value & 0xffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(bool pop_edi_reg) {
        if (pop_edi_reg) this->gp[edi] = this->pop(0xd3533u);
        this->gp[esi] = this->pop(0xd3534u);
        const std::uint32_t al_zero = this->flags.logic((this->gp[eax] & 0xffu) ^ (this->gp[eax] & 0xffu), 1);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (al_zero & 0xffu);
        this->gp[ebp] = this->pop(0xd3537u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0xd353bu, logic::ret_pop_bytes);
        this->publish(0xd353bu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_boarding_eject_occupant::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xd3470u, 0xd353bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_unit_boarding_eject_occupant_detail

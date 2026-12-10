#pragma once
// Boundary adapter for vehicle seat entry eligibility check, ED500
// (native_tu15_vehicle_seat_entry_allowed_systems.hpp).
// ABI: EAX = candidate_unit, EDI = vehicle_handle, stack [esp+4] = int16 seat
// -> AL = 1 if entry allowed else 0 (RET 4).
// HALO2_REFERENCE_VEHICLE_SEAT_ENTRY_ALLOWED=1 restores the translated body.
// HALO2_VERIFY_VEHICLE_SEAT_ENTRY_ALLOWED=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_vehicle_seat_entry_allowed_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_vehicle_seat_entry_allowed_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_vehicle_seat_entry_allowed;
using Access = logic::vehicle_seat_entry_allowed::Access;
using Outcome = logic::vehicle_seat_entry_allowed::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VEHICLE_SEAT_ENTRY_ALLOWED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VEHICLE_SEAT_ENTRY_ALLOWED"); return v; }
enum Branch : unsigned {
    no_team_allowed,
    cand_null_team,
    cand_resolved_team,
    empty_vehicle_allowed,
    same_seat_occ_null,
    same_seat_occ_resolved,
    same_seat_friendly,
    same_seat_hostile_denied,
    other_seat_invalid,
    other_seat_not_boarding,
    other_seat_other_target,
    boarding_blocked_handle,
    boarding_blocked_action,
    boarding_allowed_continue,
    branch_count,
};
static_assert(unsigned(Outcome::boarding_allowed_continue) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vehicle seat entry allowed"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xed500u, // obj_table_ptr_read
    0xed506u, // obj_table_data_read
    0xed518u, // cand_header_ptr_read
    0xed51du, // cand_ref_read
    0xed539u, // veh_header_ptr_read
    0xed53du, // veh_tag_datum_read
    0xed53fu, // tag_table_ptr_read
    0xed54fu, // veh_tag_data_read
    0xed55cu, // local_cand_team_init_write
    0xed562u, // cand_team_read
    0xed569u, // local_cand_team_low16_write
    0xed56eu, // veh_first_child_read
    0xed575u, // iter_parent_write
    0xed579u, // iter_child_write
    0xed57du, // iter_seat_write
    0xed582u, // iter_next_write
    0xed593u, // iter_cur_seat_read
    0xed598u, // arg_req_seat_cmp_read
    0xed59fu, // iter_cur_child_same_read
    0xed5b2u, // occ_team_read
    0xed5b9u, // local_cand_team_read
    0xed5d6u, // veh_seats_ptr_read
    0xed5e7u, // seat_def_flags_read
    0xed5f1u, // arg_req_seat_board_read
    0xed5f6u, // seat_def_target_read
    0xed5fcu, // child_block_handle_read
    0xed604u, // iter_cur_child_board_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::iter_cur_child_board_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t vehicle_handle() const { return this->gp[edi]; }
    void note(Outcome o) { this->reached(unsigned(o)); }

    std::uint32_t prologue_and_cand_idx() {
        std::uint32_t idx = this->flags.logic(this->gp[eax] & logic::handle_index_mask, 4);
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0xed514u, this->gp[ebx]);
        idx = idx + idx * 2u;
        this->gp[ecx] = idx;
        return idx;
    }

    void push_esi() { this->push(0xed51cu, this->gp[esi]); }

    bool set_ebx_neg1_and_check_invalid(std::uint32_t ref) {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | logic::invalid_handle, 4);
        this->flags.minus(ref, this->gp[ebx], 4);
        return this->flags.zf;
    }

    std::uint32_t compute_veh_idx_x3() {
        std::uint32_t idx = this->flags.logic(this->gp[edi] & logic::handle_index_mask, 4);
        idx = idx + idx * 2u;
        this->gp[ecx] = idx;
        return idx;
    }

    std::uint32_t push_ebp_and_tag_off(std::uint32_t tag_datum) {
        this->push(0xed545u, this->gp[ebp]);
        std::uint32_t off = this->flags.logic(tag_datum & logic::handle_index_mask, 4);
        off = this->flags.shift(off, 4u, 4);
        this->gp[edx] = off;
        return off;
    }

    std::uint32_t call_verify_cand_unit(std::uint32_t target) {
        this->push(0xed553u, logic::unit_type_mask_arg);
        this->call_routed(route, 0xed555u, 0xed55au, target);
        return this->gp[eax];
    }

    bool test_nonzero_dword(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void set_iter_esi() {
        this->gp[esi] = this->gp[esp] + 0x10u;
    }

    std::uint32_t call_iter_first(std::uint32_t target) {
        this->call_routed(route, 0xed586u, 0xed58bu, target);
        return this->gp[eax];
    }

    std::uint32_t call_iter_next(std::uint32_t target) {
        this->call_routed(route, 0xed61au, 0xed61fu, target);
        return this->gp[eax];
    }

    bool seat_equals(std::uint16_t a, std::uint16_t b) {
        this->flags.minus(a, b, 2);
        return this->flags.zf;
    }

    std::uint32_t call_verify_occ_unit(std::uint32_t target) {
        this->push(0xed5a3u, logic::unit_type_mask_arg);
        this->call_routed(route, 0xed5a5u, 0xed5aau, target);
        return this->gp[eax];
    }

    bool test_nonzero_dword_set_esi_neg1(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        this->gp[esi] = this->gp[ebx];
        return !this->flags.zf;
    }

    void zero_esi() {
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
    }

    std::uint8_t call_teams_friendly(std::uint32_t target) {
        this->call_routed(route, 0xed5bdu, 0xed5c2u, target);
        return std::uint8_t(this->gp[eax] & 0xffu);
    }

    bool test_nonzero_byte(std::uint8_t b) {
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }

    std::uint32_t compute_seat_def_ptr(std::uint16_t seat_raw, std::uint32_t seats_ptr) {
        std::uint32_t idx = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(seat_raw)));
        idx = this->flags.product(idx, logic::seat_def_stride);
        idx = this->flags.plus(idx, seats_ptr, 4);
        this->gp[ecx] = idx;
        return idx;
    }

    bool is_boarding_seat(std::uint32_t flags_val) {
        const std::uint32_t shifted = this->flags.right(flags_val, logic::boarding_seat_flag_bit, 4, false);
        this->gp[edx] = shifted;
        this->flags.logic((shifted & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, this->gp[ebx], 4);
        return this->flags.zf;
    }

    std::uint8_t call_unit_has_action(std::uint32_t target) {
        this->gp[ecx] = logic::boarding_action_kind;
        this->call_routed(route, 0xed60du, 0xed612u, target);
        return std::uint8_t(this->gp[eax] & 0xffu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == obj_table_ptr_read || a == cand_header_ptr_read || a == tag_table_ptr_read ||
            a == local_cand_team_read)
            this->gp[ecx] = value;
        else if (a == obj_table_data_read || a == veh_tag_datum_read || a == veh_seats_ptr_read ||
                 a == seat_def_flags_read)
            this->gp[edx] = value;
        else if (a == cand_ref_read || a == veh_header_ptr_read)
            this->gp[esi] = value;
        else if (a == veh_tag_data_read)
            this->gp[ebp] = value;
        else if (a == cand_team_read || a == arg_req_seat_board_read)
            this->gp[edx] = (this->gp[edx] & 0xffff0000u) | (value & 0xffffu);
        else if (a == veh_first_child_read || a == iter_cur_child_same_read || a == iter_cur_child_board_read)
            this->gp[eax] = value;
        else if (a == iter_cur_seat_read)
            this->gp[ecx] = (this->gp[ecx] & 0xffff0000u) | (value & 0xffffu);
        else if (a == occ_team_read)
            this->gp[esi] = (this->gp[esi] & 0xffff0000u) | (value & 0xffffu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish_denied() {
        this->gp[ebp] = this->pop(0xed5c6u);
        this->gp[esi] = this->pop(0xed5c7u);
        const std::uint32_t al_zero = this->flags.logic((this->gp[eax] & 0xffu) ^ (this->gp[eax] & 0xffu), 1);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | (al_zero & 0xffu);
        this->gp[ebx] = this->pop(0xed5cau);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0xed5ceu, logic::ret_pop_bytes);
        this->publish(0xed5ceu);
    }

    void finish_allowed_loop() {
        this->gp[ebp] = this->pop(0xed627u);
        this->gp[esi] = this->pop(0xed628u);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | 1u;
        this->gp[ebx] = this->pop(0xed62bu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0xed62fu, logic::ret_pop_bytes);
        this->publish(0xed62fu);
    }

    void finish_allowed_early() {
        this->gp[esi] = this->pop(0xed632u);
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | 1u;
        this->gp[ebx] = this->pop(0xed635u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0xed639u, logic::ret_pop_bytes);
        this->publish(0xed639u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::vehicle_seat_entry_allowed::run(memory, *this);
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xed500u, 0xed639u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_vehicle_seat_entry_allowed_detail

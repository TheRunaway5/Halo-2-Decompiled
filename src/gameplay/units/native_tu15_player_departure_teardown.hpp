#pragma once
// Boundary adapter for full player departure teardown, 155920
// (native_tu15_player_departure_teardown_systems.hpp).
// ABI: stdcall [esp+4] = player_handle -> tears down player state and calls 15A860, RET 4.
// HALO2_REFERENCE_PLAYER_DEPARTURE_TEARDOWN=1 restores the translated body.
// HALO2_VERIFY_PLAYER_DEPARTURE_TEARDOWN=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_player_departure_teardown_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_player_departure_teardown_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_player_departure_teardown;
using Access = logic::player_departure_teardown::Access;
using Outcome = logic::player_departure_teardown::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PLAYER_DEPARTURE_TEARDOWN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PLAYER_DEPARTURE_TEARDOWN"); return v; }
enum Branch : unsigned {
    minimal_teardown,
    teardown_with_unit_and_sp_actors,
    teardown_with_net_and_local_bindings,
    teardown_full_all_paths,
    branch_count,
};
static_assert(unsigned(Outcome::teardown_full_all_paths) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Player departure teardown"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x155920u, 0x15592au, 0x15593eu, 0x155941u,
    0x15594eu, 0x155954u, 0x155962u,
    0x155978u, 0x15597du,
    0x155988u, 0x155990u, 0x155998u, 0x15599du, 0x1559a4u, 0x1559afu,
    0x1559b5u, 0x1559bdu, 0x1559cfu,
    0x1559dbu, 0x1559deu, 0x1559e7u, 0x1559f0u,
    0x1559fdu, 0x155a03u, 0x155a0cu, 0x155a0eu, 0x155a12u, 0x155a16u,
    0x155a19u, 0x155a1cu, 0x155a32u, 0x155a3fu, 0x155a43u, 0x155a48u, 0x155a50u, 0x155a56u,
    0x155a5bu, 0x155a61u, 0x155a64u, 0x155a6eu, 0x155a76u,
    0x155a7du, 0x155a83u, 0x155a86u, 0x155a8cu, 0x155a90u, 0x155a99u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::player_flags_word_write) + 1u);

template<class State, class Route, class ClearSessionChild, class LeftNotifyChild>
struct Adapter : Port<State> {
    Route &route;
    ClearSessionChild &clear_session_child;
    LeftNotifyChild &left_notify_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r,
            ClearSessionChild &cs, LeftNotifyChild &ln)
        : Port<State>(s, c, t, {}), route(r), clear_session_child(cs), left_notify_child(ln) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void prologue_alloc(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x155928u, this->gp[ebx]);
        this->push(0x155929u, this->gp[ebp]);
    }
    std::uint32_t compute_player_offset(std::uint32_t handle, std::uint32_t mask, std::uint32_t stride) {
        this->push(0x15592eu, this->gp[esi]);
        this->gp[esi] = handle;
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        this->gp[esi] = this->flags.product(this->gp[esi], stride);
        this->push(0x15593du, this->gp[edi]);
        return this->gp[esi];
    }
    std::uint32_t finish_player_ptr(std::uint32_t pdata, std::uint32_t poff) {
        this->gp[edi] = this->flags.plus(pdata, poff, 4);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | 0xffffffffu, 4);
        return this->gp[edi];
    }
    bool is_invalid32(std::uint32_t v) {
        this->flags.minus(v, this->gp[ebx], 4);
        return this->flags.zf;
    }
    bool is_invalid16(std::uint16_t v) {
        this->flags.minus(v, std::uint16_t(this->gp[ebx] & 0xffffu), 2);
        return this->flags.zf;
    }
    bool is_equal8(std::uint8_t a, std::uint8_t b) {
        this->flags.minus(a, b, 1);
        return this->flags.zf;
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    bool is_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool is_nonzero8(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    std::uint32_t compute_object_slot_mul3(std::uint32_t unit_h, std::uint32_t mask) {
        this->gp[ecx] = unit_h;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & mask, 4);
        this->gp[ecx] = this->gp[ecx] + this->gp[ecx] * 2u;
        return this->gp[ecx];
    }
    void set_unit_departing_rmw(std::uint32_t addr, std::uint8_t bit) {
        this->at(0x155966u);
        const std::uint32_t oldv = this->read(0x155966u, addr, 1);
        const std::uint32_t newv = this->flags.logic((oldv & 0xffu) | bit, 1);
        this->store(0x155966u, addr, 1, newv);
    }
    void detach_unit(std::uint32_t unit_ptr, std::uint32_t ctrl_off, std::uint32_t target) {
        this->gp[ecx] = this->flags.plus(unit_ptr, ctrl_off, 4);
        this->call_routed(route, 0x155973u, 0x155978u, target);
    }
    void push_iter_ptr_initial(std::uint32_t off) {
        this->gp[ecx] = this->gp[esp] + off;
        this->push(0x155987u, this->gp[ecx]);
    }
    std::uint32_t call_next_actor_initial(std::uint32_t target) {
        this->call_routed(route, 0x1559a8u, 0x1559adu, target);
        return this->gp[eax];
    }
    std::uint32_t call_next_actor_loop(std::uint32_t off, std::uint32_t target) {
        this->gp[edx] = this->gp[esp] + off;
        this->push(0x1559c7u, this->gp[edx]);
        this->call_routed(route, 0x1559c8u, 0x1559cdu, target);
        return this->gp[eax];
    }
    void call_player_pre_leave(std::uint32_t handle, std::uint32_t target) {
        this->push(0x1559d5u, handle);
        this->call_routed(route, 0x1559d6u, 0x1559dbu, target);
    }
    void call_clear_session_mask(std::uint32_t handle, std::uint32_t ctx, std::uint32_t target) {
        this->gp[ecx] = ctx;
        this->gp[eax] = handle;
        this->call(0x1559f8u, 0x1559fdu, target, clear_session_child);
    }
    std::uint32_t zero_eax_and_machine_id_addr(std::uint32_t player, std::uint32_t mid_off) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = player + mid_off;
        return this->gp[ecx];
    }
    std::uint32_t add_player_user_ptr(std::uint32_t pdata, std::uint32_t poff) {
        this->gp[ebp] = this->flags.plus(pdata, poff, 4);
        return this->gp[ebp];
    }
    void unbind_user_input(std::uint16_t user_idx16, std::uint32_t target) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(user_idx16)));
        this->gp[ecx] = this->gp[ebx];
        this->call_routed(route, 0x155a2du, 0x155a32u, target);
    }
    void unbind_user_profile(std::uint16_t u2, std::uint32_t target) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(u2)));
        this->push(0x155a36u, this->gp[ebx]);
        this->push(0x155a37u, this->gp[eax]);
        this->gp[eax] = this->gp[ebx];
        this->call_routed(route, 0x155a3au, 0x155a3fu, target);
    }
    std::uint32_t sext_user_slot(std::uint16_t u3) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(u3)));
        return this->gp[ecx];
    }
    void dec_local_user_count_rmw(std::uint32_t addr) {
        this->at(0x155a4cu);
        const std::uint32_t oldv = this->read(0x155a4cu, addr, 2);
        const std::uint32_t newv = this->flags.increment(oldv, 2, true);
        this->store(0x155a4cu, addr, 2, newv);
    }
    std::uint32_t add_player_ctrl_ptr(std::uint32_t pdata, std::uint32_t poff) {
        this->gp[ecx] = this->flags.plus(pdata, poff, 4);
        return this->gp[ecx];
    }
    void dec_controller_count_rmw(std::uint32_t addr) {
        this->at(0x155a72u);
        const std::uint32_t oldv = this->read(0x155a72u, addr, 2);
        const std::uint32_t newv = this->flags.increment(oldv, 2, true);
        this->store(0x155a72u, addr, 2, newv);
    }
    void mark_player_departed_rmw(std::uint32_t addr, std::uint8_t bit) {
        this->at(0x155a79u);
        const std::uint32_t oldv = this->read(0x155a79u, addr, 1);
        const std::uint32_t newv = this->flags.logic((oldv & 0xffu) | bit, 1);
        this->store(0x155a79u, addr, 1, newv);
    }
    void zero_ecx() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }
    std::uint16_t clear_active_bit(std::uint16_t fl, std::uint32_t mask) {
        this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | fl;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & mask, 4);
        return std::uint16_t(this->gp[ecx] & 0xffffu);
    }
    void dec_active_player_count_rmw(std::uint32_t addr) {
        this->at(0x155a9du);
        const std::uint32_t oldv = this->read(0x155a9du, addr, 4);
        const std::uint32_t newv = this->flags.increment(oldv, 4, true);
        this->store(0x155a9du, addr, 4, newv);
    }
    void notify_game_engine_left_and_finish(std::uint32_t target, std::uint32_t frame, std::uint32_t pop_bytes) {
        this->call(0x155a9fu, 0x155aa4u, target, left_notify_child);
        this->gp[edi] = this->pop(0x155aa4u);
        this->gp[esi] = this->pop(0x155aa5u);
        this->gp[ebp] = this->pop(0x155aa6u);
        this->gp[ebx] = this->pop(0x155aa7u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x155aabu, pop_bytes);
        this->publish(0x155aabu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case players_table_init_read:
        case unit_handle_read:
        case game_mode_ptr_read:
        case player_mapping_user_read:
        case player_mapping_no_user_read: this->gp[eax] = v; break;
        case arg_handle_init_read:
        case players_data_user_read: this->gp[ebp] = v; break;
        case players_data_init_read: this->gp[edi] = v; break;
        case objects_table_read:
        case objects_data_read:
        case players_table_unbind_read:
        case players_table_ctrl_read:
        case controller_idx_read:
        case game_time_ptr_read:
        case game_time_tick_read: this->gp[edx] = v; break;
        case unit_ptr_read:
        case net_context_read:
        case players_data_ctrl_read: this->gp[ecx] = v; break;
        case net_active_read:
        case net_suppressed_read: this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case local_user_init_read: this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        case arg_handle_final_read: this->gp[esi] = v; break;
        case player_flags_word_read: this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::player_departure_teardown::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class ClearSessionChild, class LeftNotifyChild>
bool bridge(State &s, Reference reference, Route route, ClearSessionChild clear_session_child,
            LeftNotifyChild left_notify_child) {
    return run_owner(s, 0x155920u, 0x155aabu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, ClearSessionChild, LeftNotifyChild>(
                v, c, t, route, clear_session_child, left_notify_child);
        });
}
} // namespace halo2::native_player_departure_teardown_detail

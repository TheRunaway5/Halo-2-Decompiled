#pragma once
// Boundary adapter for player vehicle exit cooldown and MP notification, 154C70
// (native_tu15_player_vehicle_exit_timer_systems.hpp).
// ABI: ECX = player_datum -> void (RET 0).
// HALO2_REFERENCE_PLAYER_VEHICLE_EXIT_TIMER=1 restores the translated body.
// HALO2_VERIFY_PLAYER_VEHICLE_EXIT_TIMER=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_player_vehicle_exit_timer_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_player_vehicle_exit_timer_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_player_vehicle_exit_timer;
using Access = logic::player_vehicle_exit_timer::Access;
using Outcome = logic::player_vehicle_exit_timer::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PLAYER_VEHICLE_EXIT_TIMER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PLAYER_VEHICLE_EXIT_TIMER"); return v; }
enum Branch : unsigned { skipped_mode_four, no_mp_handler, no_slot_handle, notified_mp_handler, branch_count };
static_assert(unsigned(Outcome::notified_mp_handler) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Player vehicle exit timer"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x154c70u, // game_options_ptr_read
    0x154c75u, // sim_mode_read
    0x154c80u, // players_table_ptr_read
    0x154c94u, // players_data_ptr_read
    0x154c97u, // game_time_ptr_read
    0x154c9du, // player_flags_read
    0x154c9du, // player_flags_write
    0x154ca2u, // tick_rate_read
    0x154cacu, // timer_scale_read
    0x154cb4u, // local_float_spill_write
    0x154cbau, // local_float_spill_read
    0x154cbeu, // local_int_spill_write
    0x154cc2u, // local_int_spill_read
    0x154cc7u, // player_timer_write
    0x154cceu, // mp_globals_ptr_read
    0x154cd3u, // mp_engine_index_read
    0x154cd9u, // mp_engine_handler_read
    0x154ce8u, // mp_slot_handle_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::mp_slot_handle_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    bool alloc_and_is_mode_four(std::uint8_t sim_mode) {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->flags.minus(sim_mode, logic::skipped_sim_mode, 1);
        return this->flags.zf;
    }

    std::uint32_t compute_player_offset() {
        std::uint32_t off = this->flags.logic(this->gp[ecx] & logic::handle_index_mask, 4);
        off = this->flags.product(off, logic::player_stride);
        this->gp[eax] = off;
        return off;
    }

    void push_esi() { this->push(0x154c93u, this->gp[esi]); }

    std::uint8_t or_exit_flag(std::uint8_t cur) {
        return std::uint8_t(this->flags.logic(cur | logic::player_exit_flag_mask, 1));
    }

    std::uint32_t add_player_base_and_cvtsi(std::uint32_t player_off, std::uint32_t players_base, std::uint16_t raw_tick_rate) {
        this->gp[eax] = this->flags.plus(player_off, players_base, 4);
        const std::int32_t rate = std::int32_t(std::bit_cast<std::int16_t>(raw_tick_rate));
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], rate);
        return this->gp[eax];
    }

    std::uint32_t mul_tick_rate(std::uint32_t scale_bits) {
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(scale_bits));
        return scalar_bits(this->s.xmm[0]);
    }

    std::uint32_t x87_round_to_int(std::uint32_t float_bits) {
        // Matches body line 589: push without clearing C1 (0x200).
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(float_bits)));
        return physics_contact_runtime_detail::integer_spill(this->s.fp.st(0), this->s.fp.status);
    }

    bool test_handler_and_pop_esi(std::uint32_t handler) {
        this->flags.logic(handler & handler, 4);
        this->gp[esi] = this->pop(0x154ce2u);
        return !this->flags.zf;
    }

    std::uint32_t sext_player_slot_index() {
        const std::uint32_t idx = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[ecx]))));
        this->gp[ecx] = idx;
        return idx;
    }

    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, logic::invalid_handle, 4);
        return this->flags.zf;
    }

    void call_mp_notify(std::uint32_t slot_handle, std::uint32_t target) {
        this->push(0x154cf1u, logic::mp_notify_flag);
        this->push(0x154cf6u, slot_handle);
        this->call_routed(route, 0x154cf7u, 0x154cfcu, target);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == game_options_ptr_read || a == mp_globals_ptr_read || a == mp_slot_handle_read)
            this->gp[eax] = value;
        else if (a == sim_mode_read)
            this->gp[edx] = (this->gp[edx] & 0xffffff00u) | (value & 0xffu);
        else if (a == players_table_ptr_read || a == game_time_ptr_read || a == mp_engine_index_read)
            this->gp[edx] = value;
        else if (a == players_data_ptr_read || a == mp_engine_handler_read)
            this->gp[esi] = value;
        else if (a == tick_rate_read)
            this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == local_int_spill_read)
            this->gp[edx] = (this->gp[edx] & 0xffff0000u) | (value & 0xffffu);
    }

    void stored(Access a, std::uint32_t, std::uint32_t) {
        if (a == Access::local_int_spill_write) this->s.fp.pop();
    }

    void finish() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x154cffu, 0u);
        this->publish(0x154cffu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::player_vehicle_exit_timer::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x154c70u, 0x154cffu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_player_vehicle_exit_timer_detail

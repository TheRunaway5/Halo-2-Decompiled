#pragma once
// Boundary adapter for observer view state reset, 246CF0
// (native_tu15_observer_view_reset_systems.hpp).
// ABI: EAX = ObserverResetLayout*, EDX = user_index, stdcall (uint32_t arg_flag) -> void (RET 4).
// Direct call: run_247090.
// HALO2_REFERENCE_OBSERVER_VIEW_RESET=1 restores the translated body.
// HALO2_VERIFY_OBSERVER_VIEW_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_x87_primitives.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_observer_view_reset_systems.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_observer_view_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_observer_view_reset;
namespace x87 = halo2::native_sound_x87_detail;
using Access = logic::observer_view_reset::Access;
using Outcome = logic::observer_view_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBSERVER_VIEW_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBSERVER_VIEW_RESET"); return v; }
enum Branch : unsigned {
    no_player_assigned,
    live_unit_assigned,
    dead_unit_assigned,
    cycled_observer_target,
    branch_count,
};
static_assert(unsigned(Outcome::cycled_observer_target) == Branch::cycled_observer_target);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Observer view reset"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x246cfcu, 0x246d13u, 0x246d15u, 0x246d1fu, 0x246d21u, 0x246d24u, 0x246d27u, 0x246d2au,
    0x246d2du, 0x246d32u, 0x246d37u, 0x246d46u, 0x246d4eu, 0x246d52u, 0x246d58u, 0x246d5eu,
    0x246d64u, 0x246d6au, 0x246d70u, 0x246d73u, 0x246d82u, 0x246d8au, 0x246d8eu, 0x246d94u,
    0x246d9au, 0x246da0u, 0x246da6u, 0x246da9u, 0x246db8u, 0x246dc0u, 0x246dc4u, 0x246dcau,
    0x246dd0u, 0x246dd6u, 0x246dddu, 0x246de5u, 0x246debu, 0x246df0u, 0x246df8u, 0x246dfdu,
    0x246e07u, 0x246e0du, 0x246e13u, 0x246e21u, 0x246e28u, 0x246e2du, 0x246e34u, 0x246e37u,
    0x246e3au, 0x246e41u, 0x246e45u, 0x246e4au, 0x246e50u, 0x246e5eu, 0x246e69u, 0x246e72u,
    0x246e7au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::obs_dead_unit_write) + 1u);

template<class State, class CycleChild> struct Adapter : Port<State> {
    CycleChild &cycle_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CycleChild &cc)
        : Port<State>(s, c, t, {}), cycle_child(cc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t xmm0_bits() const { return bits(this->s.xmm[0]); }

    void prologue_save_and_zero_eax(std::uint32_t obs) {
        auto &gp = this->gp;
        this->push(0x246cf0u, gp[ecx]);
        this->push(0x246cf1u, gp[ebx]);
        this->push(0x246cf2u, gp[esi]);
        gp[esi] = obs;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
    }

    bool is_valid_datum(std::uint32_t d) {
        this->flags.minus(d, logic::invalid_datum, 4);
        return !this->flags.zf;
    }

    bool is_valid_flag16(std::uint32_t v) {
        this->flags.minus(v & 0xffffu, 0xffffu, 2);
        return !this->flags.zf;
    }

    std::uint32_t compute_camera_ptr(std::uint32_t user_idx) {
        auto &gp = this->gp;
        gp[eax] = user_idx;
        gp[eax] = this->flags.product(gp[eax], logic::camera_slot_stride);
        gp[eax] = this->flags.plus(gp[eax], logic::camera_array_base, 4);
        return gp[eax];
    }

    void set_ecx_obs(std::uint32_t obs) { this->gp[ecx] = obs; }

    std::uint32_t step_lcg(std::uint32_t seed) {
        this->gp[ecx] = this->flags.product(seed, logic::lcg_multiplier);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], logic::lcg_increment, 4);
        return this->gp[ecx];
    }

    std::uint32_t extract_lcg_hi16(std::uint32_t next_seed) {
        this->gp[ecx] = this->flags.right(next_seed, 0x10u, 4, false);
        this->flags.logic(this->gp[ecx] & this->gp[ecx], 4);
        return this->gp[ecx];
    }

    bool x87_fild_and_needs_fixup(std::uint32_t val) {
        this->s.fp.push(static_cast<long double>(static_cast<std::int32_t>(val)));
        this->s.fp.status &= ~0x200u;
        return this->flags.sf != this->flags.of;
    }

    void x87_add_float(std::uint32_t b) {
        this->s.fp.st(0) = physics_step_detail::add(
            this->s.fp.st(0), physics_step_detail::ext(physics_step_detail::f(b)));
    }

    void x87_mul_float(std::uint32_t b) {
        this->s.fp.st(0) = physics_step_detail::mul(
            this->s.fp.st(0), physics_step_detail::ext(physics_step_detail::f(b)));
    }

    std::uint32_t x87_spill_pop() {
        const std::uint32_t out = x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }

    std::uint32_t x87_neg_spill_pop() {
        this->s.fp.st(0) = -this->s.fp.st(0);
        this->s.fp.status &= ~0x200u;
        const std::uint32_t out = x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }

    bool is_mp_mode(std::uint32_t gmode) {
        this->flags.minus(gmode, logic::game_mode_multiplayer, 4);
        return this->flags.zf;
    }

    bool set_eax_neg1_and_check_user(std::uint32_t user_idx) {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_datum, 4);
        this->flags.minus(user_idx, logic::invalid_datum, 4);
        return !this->flags.zf;
    }

    std::uint32_t scale_player_datum(std::uint32_t p_datum) {
        this->gp[eax] = this->flags.logic(p_datum & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], logic::player_record_stride);
        return this->gp[eax];
    }

    std::uint32_t add_player_rec(std::uint32_t poff, std::uint32_t pdata) {
        this->gp[eax] = this->flags.plus(poff, pdata, 4);
        return this->gp[eax];
    }

    void call_cycle_target() {
        this->call(0x246e83u, 0x246e88u, logic::cycle_target_fn, cycle_child);
    }

    void finish_live() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x246e6cu);
        gp[ebx] = this->pop(0x246e6du);
        gp[ecx] = this->pop(0x246e6eu);
        this->ret(0x246e6fu, logic::stack_cleanup_bytes);
        this->publish(0x246e6fu);
    }

    void finish_dead() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x246e7du);
        gp[ebx] = this->pop(0x246e7eu);
        gp[ecx] = this->pop(0x246e7fu);
        this->ret(0x246e80u, logic::stack_cleanup_bytes);
        this->publish(0x246e80u);
    }

    void finish_tail() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x246e88u);
        gp[ebx] = this->pop(0x246e89u);
        gp[ecx] = this->pop(0x246e8au);
        this->ret(0x246e8bu, logic::stack_cleanup_bytes);
        this->publish(0x246e8bu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == cam_pos_x_read || a == cam_pos_y_read || a == players_data_read) this->gp[ebx] = v;
        else if (a == default_fov_read || a == sp_timer_read || a == far_timer_read || a == mp_timer_read) this->s.xmm[0] = scalar(v);
        else if (a == cam_pos_z_read || a == rng_globals_read || a == arg_flag_read ||
                 a == players_globals_read || a == local_player_datum_read || a == player_dead_unit_read) this->gp[eax] = v;
        else if (a == lcg1_seed_read || a == lcg2_seed_read || a == lcg3_seed_read ||
                 a == game_options_read || a == players_array_read || a == player_live_unit_read) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::observer_view_reset::run(memory, *this, this->gp[eax], this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CycleChild>
bool bridge(State &s, Reference reference, CycleChild cycle_child) {
    return run_owner(s, 0x246cf0u, 0x246e8bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CycleChild>(v, c, t, cycle_child);
        });
}
} // namespace halo2::native_observer_view_reset_detail

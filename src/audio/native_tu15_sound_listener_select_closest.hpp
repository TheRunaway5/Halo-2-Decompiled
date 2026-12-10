#pragma once
// Boundary adapter for closest sound listener selector, 12A810
// (native_tu15_sound_listener_select_closest_systems.hpp).
// ABI: stdcall (SoundHeaderLayout* sound, float max_dist, float* out_dist) -> EAX = listener idx/-1 (RET 12).
// Direct calls: 12A930, 2287B0.
// HALO2_REFERENCE_SOUND_LISTENER_SELECT_CLOSEST=1 restores the translated body.
// HALO2_VERIFY_SOUND_LISTENER_SELECT_CLOSEST=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_listener_select_closest_systems.hpp"
#include "audio/native_tu15_sound_x87_primitives.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_sound_listener_select_closest_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_sound_listener_select_closest;
namespace x87 = halo2::native_sound_x87_detail;
using Access = logic::sound_listener_select_closest::Access;
using Outcome = logic::sound_listener_select_closest::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_LISTENER_SELECT_CLOSEST"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_LISTENER_SELECT_CLOSEST"); return v; }
enum Branch : unsigned {
    non_spatial_found,
    non_spatial_none,
    spatial_within_range,
    spatial_out_of_range,
    spatial_occluded_fallback,
    spatial_always_audible_kept,
    branch_count,
};
static_assert(unsigned(Outcome::spatial_always_audible_kept) == Branch::spatial_always_audible_kept);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound listener select closest"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x12a812u, 0x12a816u, 0x12a822u, 0x12a830u, 0x12a850u, 0x12a85au, 0x12a865u,
    0x12a871u, 0x12a892u, 0x12a898u, 0x12a8a3u, 0x12a8a7u, 0x12a8abu, 0x12a8beu,
    0x12a8ceu, 0x12a8edu, 0x12a900u, 0x12a912u, 0x12a918u, 0x12a920u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_dist_write) + 1u);

template<class State, class CallDist, class CallAudible> struct Adapter : Port<State> {
    CallDist call_dist;
    CallAudible call_audible;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CallDist cd, CallAudible ca)
        : Port<State>(s, c, t, {}), call_dist(cd), call_audible(ca) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t xmm0_bits() const { return bits(this->s.xmm[0]); }
    std::uint32_t xmm4_bits() const { return bits(this->s.xmm[4]); }

    void prologue_push_ebx_ebp() {
        this->push(0x12a810u, this->gp[ebx]);
        this->push(0x12a811u, this->gp[ebp]);
    }

    bool is_spatial_sound(std::uint32_t raw) {
        const std::uint32_t al = this->flags.logic((raw & 0xffu) & 0x0fu, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (al & 0xffu);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | logic::invalid_listener, 4);
        this->flags.minus(al, 1u, 1);
        return this->flags.zf;
    }

    std::uint32_t init_nonspatial_scan(std::uint32_t players) {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | logic::invalid_listener, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->flags.plus(players, logic::local_players_offset, 4);
        return this->gp[ecx];
    }

    bool is_valid_player_slot(std::uint32_t slot) {
        this->flags.minus(slot, logic::invalid_listener, 4);
        return !this->flags.zf;
    }

    void select_nonspatial_slot(std::uint32_t) {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->gp[ebx] = this->gp[eax];
    }

    std::uint32_t advance_player_scan(std::uint32_t slot_ptr) {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->gp[ecx] = this->flags.plus(slot_ptr, 4u, 4);
        this->flags.minus(this->gp[eax], logic::max_local_players, 4);
        return this->gp[ecx];
    }

    void zero_xmm0_nonspatial_none() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
    }

    void push_esi_edi() {
        this->push(0x12a858u, this->gp[esi]);
        this->push(0x12a859u, this->gp[edi]);
    }

    void init_best_dist_and_zero_esi() {
        this->s.xmm[4] = this->s.xmm[5];
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
    }

    std::uint32_t init_listener_active_ptr(std::uint32_t globals) {
        this->gp[edi] = this->flags.plus(globals, logic::listener_active_offset, 4);
        return this->gp[edi];
    }

    bool is_listener_active(std::uint32_t active) {
        this->flags.minus(active & 0xffu, 0u, 1);
        return !this->flags.zf;
    }

    void call_squared_distance(std::uint32_t sound, std::uint32_t idx) {
        this->gp[ecx] = sound;
        this->gp[edx] = idx;
        this->push(0x12a87au, 0x12a87fu);
        this->enter(0x12a930u, [&](State &st) { call_dist(st); });
    }

    void update_best_if_closer(std::uint32_t idx) {
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->gp[ebx] = idx;
            this->s.xmm[4] = this->s.xmm[0];
        }
    }

    std::uint32_t advance_listener_scan(std::uint32_t active_ptr) {
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        this->gp[edi] = this->flags.plus(active_ptr, logic::listener_stride, 4);
        this->flags.minus(this->gp[esi], logic::max_local_players, 4);
        return this->gp[edi];
    }

    std::uint32_t x87_sqrt_and_push_arg_slot(std::uint32_t best_sq, std::uint32_t sound) {
        auto &fp = this->s.fp;
        fp.push(physics_step_detail::ext(physics_step_detail::f(best_sq)));
        fp.status &= ~0x200u;
        this->push(0x12a89cu, this->gp[ecx]);
        fp.st(0) = physics_solver_detail::root(fp.st(0));
        this->gp[edx] = sound;
        this->gp[ecx] = this->gp[ebx];
        return x87::single_spill(fp.st(0), fp.status);
    }

    std::uint32_t x87_div_spill_pop(std::uint32_t max_dist_bits) {
        auto &fp = this->s.fp;
        fp.st(0) = physics_solver_detail::divide(fp.st(0), physics_step_detail::ext(physics_step_detail::f(max_dist_bits)));
        const std::uint32_t out = x87::single_spill(fp.st(0), fp.status);
        fp.pop();
        return out;
    }

    bool call_audible_check_and_pop_esi_edi() {
        this->push(0x12a8aeu, 0x12a8b3u);
        this->enter(0x2287b0u, [&](State &st) { call_audible(st); });
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        this->gp[edi] = this->pop(0x12a8b5u);
        this->gp[esi] = this->pop(0x12a8b6u);
        if (!this->flags.zf) {
            this->gp[ebx] = this->flags.logic(this->gp[ebx] | logic::invalid_listener, 4);
            return true;
        }
        return false;
    }

    void zero_eax_before_flags() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    bool requires_range_cutoff(std::uint32_t) {
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 1u, 1);
        if (!this->flags.zf) return false;
        this->gp[eax] = this->flags.right(this->gp[eax], 0x0bu, 4, false);
        this->flags.logic((this->gp[eax] & 0xffu) & 1u, 1);
        return this->flags.zf;
    }

    bool is_beyond_max_dist_sq() {
        auto &x = this->s.xmm;
        x[1] = x[0];
        x[1] = ordered_mul_ss(x[1], x[0]);
        this->flags.scalar_compare(x[4], x[1], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void reject_beyond_range() {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | logic::invalid_listener, 4);
        this->s.xmm[0] = this->s.xmm[5];
    }

    bool is_best_invalid() {
        this->flags.minus(this->gp[ebx], logic::invalid_listener, 4);
        return this->flags.zf;
    }

    std::uint32_t init_fallback_scan(std::uint32_t players) {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | this->gp[ebx], 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->flags.plus(players, logic::local_players_offset, 4);
        return this->gp[ecx];
    }

    void select_fallback_slot(std::uint32_t) { this->gp[ebx] = this->gp[eax]; }

    bool test_nonnull_out_ptr(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    void finish() {
        this->gp[ebp] = this->pop(0x12a924u);
        this->gp[eax] = this->gp[ebx];
        this->gp[ebx] = this->pop(0x12a927u);
        this->ret(0x12a928u, logic::stack_cleanup_bytes);
        this->publish(0x12a928u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == arg_sound_read) this->gp[ebp] = v;
        else if (a == spatial_byte_read) this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
        else if (a == nonspatial_players_read) this->gp[ecx] = v;
        else if (a == far_dist_read) this->s.xmm[5] = scalar(v);
        else if (a == sound_globals_read) this->gp[edi] = v;
        else if (a == sound_flags_read) this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu);
        else if (a == max_dist_cutoff_read) this->s.xmm[0] = scalar(v);
        else if (a == fallback_players_read) this->gp[ecx] = v;
        else if (a == best_dist_reload) this->s.xmm[0] = scalar(v);
        else if (a == out_dist_ptr_read) this->gp[eax] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_listener_select_closest::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CallDist, class CallAudible>
bool bridge(State &s, Reference reference, CallDist call_dist, CallAudible call_audible) {
    return run_owner(s, 0x12a810u, 0x12a928u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CallDist, CallAudible>(v, c, t, call_dist, call_audible);
        });
}
} // namespace halo2::native_sound_listener_select_closest_detail
